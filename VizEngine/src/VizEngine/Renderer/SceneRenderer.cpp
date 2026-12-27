// VizEngine/src/VizEngine/Renderer/SceneRenderer.cpp

#include "SceneRenderer.h"
#include "RenderPath.h"
#include "RenderView.h"
#include "ForwardRenderPath.h"
#include "ForwardPlusRenderPath.h"
#include "DeferredRenderPath.h"
#include "ShadowPass.h"
#include "DebugDraw.h"
#include "DebugLinePass.h"
#include "DepthNormalPrepass.h"
#include "SSAOEffect.h"
#include "SSREffect.h"
#include "PostProcessPipeline.h"
#include "PBRMaterial.h"
#include "LightManager.h"
#include "Sky.h"
#include "Skybox.h"
#include "SkyAtmosphere.h"
#include "VizEngine/OpenGL/CubemapUtils.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/GPUTimer.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Core/Bounds.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/CPUTimer.h"
#include "VizEngine/Core/Light.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Settings.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <algorithm>
#include <exception>
#include <iterator>

namespace VizEngine
{
	// Without one of its shaders, the renderer leaves something out, but the program goes on (Chapter 65b)
	static std::shared_ptr<Shader> LoadShader(const char* path)
	{
		try
		{
			return std::make_shared<Shader>(path);
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("SceneRenderer: {}", e.what());
			return nullptr;
		}
	}

	SceneRenderer::SceneRenderer()
	{
		// Create shared fullscreen quad
		m_FullscreenQuad = std::make_shared<FullscreenQuad>();

		// Create shadow pass
		m_ShadowPass = std::make_unique<ShadowPass>(2048);

		// Create depth/normal prepass (Chapter 45)
		m_DepthPrepass = std::make_unique<DepthNormalPrepass>();

		// Create ambient occlusion (Chapter 48)
		m_SSAO = std::make_unique<SSAOEffect>();

		// Create screen-space reflections (Chapter 49)
		m_SSR = std::make_unique<SSREffect>();

		// Create post-processing pipeline
		m_PostProcess = std::make_unique<PostProcessPipeline>();

		// Create the pass for debug lines (Chapter 61)
		m_DebugLines = std::make_unique<DebugLinePass>();

		// Create light manager (Chapter 44)
		m_LightManager = std::make_unique<LightManager>();

		// Create GPU timer (Chapter 50)
		m_Timer = std::make_unique<GPUTimer>();

		// Create the skybox and the table for IBL (Chapter 58b)
		m_BRDFLut = CubemapUtils::GenerateBRDFLUT(512);
		try
		{
			m_Skybox = std::make_unique<Skybox>();
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("SceneRenderer: The sky stays invisible: {}", e.what());
		}

		// Create the computed sky (Chapter 58c)
		m_SkyAtmosphere = std::make_unique<SkyAtmosphere>();

		// Load the shaders for objects (Chapter 65b)
		if (auto shader = LoadShader("resources/shaders/defaultlit.shader"))
			m_PBRMaterial = std::make_shared<PBRMaterial>(shader, "Scene PBR Material");
		m_InstancedShader = LoadShader("resources/shaders/instanced.shader");
		m_OutlineShader = LoadShader("resources/shaders/outline.shader");

		// Create the default render path
		const RenderPath& path = GetPath(m_CurrentPathType);

		VP_CORE_INFO("SceneRenderer created: path={}", path.GetName());
	}

	SceneRenderer::~SceneRenderer()
	{
		for (auto& path : m_Paths)
		{
			if (path)
				path->OnDetach();
		}
	}

	// Not in the header, which does not know the classes behind the pointers (Chapter 66e)
	SceneRenderer::SceneRenderer(SceneRenderer&&) noexcept = default;
	SceneRenderer& SceneRenderer::operator=(SceneRenderer&&) noexcept = default;

	void SceneRenderer::Render(Scene& scene, const std::vector<RenderView*>& views, Renderer& renderer)
	{
		// Without a camera or an area there is no picture in this frame. The last one is too old then (Chapter 67)
		std::vector<RenderView*> pictures;
		for (RenderView* view : views)
		{
			if (m_PBRMaterial && view->ActiveCamera && view->Prepare())
				pictures.push_back(view);
			else
				view->ForgetLastFrame();
		}
		if (pictures.empty()) return;

		// =====================================================================
		// 0. Collect the lights of the scene (Chapter 52), upload them before any pass (Chapter 44)
		// =====================================================================
		m_LightManager->Collect(scene);
		m_LightManager->Upload();
		m_LightManager->Bind(0);

		// Without an environment: black, no light from a sky, and the default values (Chapter 58b)
		Environment environment;
		environment.Background = glm::vec3(0.0f);
		PostProcessing look;
		const auto& registry = scene.GetRegistry();
		if (const entt::entity entity = FindEnvironment(scene); entity != entt::null)
		{
			environment = registry.get<Environment>(entity);
			if (const auto* found = registry.try_get<PostProcessing>(entity))
				look = *found;
			if (const auto* atmosphere = registry.try_get<Atmosphere>(entity); atmosphere && m_SkyAtmosphere->IsValid())
				ApplyAtmosphere(*atmosphere, environment, renderer);
		}
		const Sky* sky = environment.SkyPtr.get();
		m_IsUsingIBL = m_UseIBL && m_BRDFLut && sky && sky->GetIrradianceMap() && sky->GetPrefilteredMap();

		// =====================================================================
		// Find the objects that the cameras and the sun can see (Chapter 62). This comes before the first
		// picture, because the debug lines are the same for all of them (Chapter 67)
		// =====================================================================
		const bool drawShadows = m_ShadowPass && m_ShadowPass->IsValid() && m_LightManager->HasDirectionalLight();
		{
			CPUTimer::Scope scope(m_CPUTimer, "Object culling");

			for (RenderView* view : pictures)
			{
				if (!view->FreezeCulling)
					view->CullingView = view->ActiveCamera->GetProjectionMatrix() * view->ActiveCamera->GetViewMatrix();
				const Frustum cameraView(view->CullingView);
				view->VisibleObjects = CollectVisible(scene, cameraView);
				DrawCullingShapes(*view, scene, cameraView);
			}

			// An object between the sun and the box still throws a shadow into it (Chapter 35), so no near plane
			m_ShadowCasters.clear();
			if (drawShadows)
				m_ShadowCasters = CollectVisible(scene, Frustum(m_ShadowPass->ComputeLightSpaceMatrix(m_LightManager->GetDirectionalLight()), false));
		}

		// =====================================================================
		// 1. Shadow Pass (shared across all render paths and views)
		// =====================================================================
		// Without an instanced shader the main pass skips instanced objects, so no other pass may draw them
		const bool drawInstanced = m_InstancedShader != nullptr;

		ShadowData shadowData;
		if (drawShadows)
		{
			GPUTimer::Scope scope(m_Timer.get(), "Shadow");
			shadowData = m_ShadowPass->Process(scene, m_ShadowCasters, m_LightManager->GetDirectionalLight(), renderer, drawInstanced);
		}

		// =====================================================================
		// The rest of the frame, once per view (Chapter 67)
		// =====================================================================
		m_DebugLines->Upload();
		for (RenderView* view : pictures)
		{
			// Around all passes of the view, so that a tool shows which picture they belong to
			renderer.PushDebugGroup(view->Name);
			RenderPicture(*view, scene, renderer, shadowData, environment, look);
			renderer.PopDebugGroup();

			view->Timer.EndFrame();
			view->ActiveCamera.reset();
		}
		m_Timer->EndFrame();
	}

	std::vector<entt::entity> SceneRenderer::CollectVisible(const Scene& scene, const Frustum& frustum)
	{
		std::vector<entt::entity> visible;
		m_ObjectCount = 0;
		for (auto [entity, world, object] :
			scene.GetRegistry().view<const WorldTransform, const MeshRenderer>(entt::exclude<Instances, Inactive>).each())
		{
			if (!object.MeshPtr) continue;
			m_ObjectCount++;
			if (!m_EnableCulling || frustum.Intersects(object.MeshPtr->GetBounds(), world.Matrix))
				visible.push_back(entity);
		}
		return visible;
	}

	void SceneRenderer::DrawCullingShapes(const RenderView& view, const Scene& scene, const Frustum& frustum) const
	{
		if (view.FreezeCulling)
			DebugDraw::Frustum(view.CullingView, glm::vec4(1.0f, 1.0f, 0.0f, 1.0f));
		if (!view.ShowObjectBoxes) return;

		const glm::vec4 green(0.1f, 1.0f, 0.1f, 1.0f);
		const glm::vec4 red(1.0f, 0.1f, 0.1f, 1.0f);
		for (auto [entity, world, object] :
			scene.GetRegistry().view<const WorldTransform, const MeshRenderer>(entt::exclude<Instances, Inactive>).each())
		{
			if (!object.MeshPtr) continue;
			const Bounds& bounds = object.MeshPtr->GetBounds();
			const bool isVisible = !m_EnableCulling || frustum.Intersects(bounds, world.Matrix);
			DebugDraw::Box(bounds.GetMatrix(world.Matrix), isVisible ? green : red);
		}
	}

	void SceneRenderer::ApplyAtmosphere(const Atmosphere& atmosphere, Environment& environment, Renderer& renderer)
	{
		// Without a sun it is night, as if the sun were straight below us
		glm::vec3 toSun(0.0f, -1.0f, 0.0f);
		glm::vec3 color(0.0f);
		DirectionalLight light;  // A copy. The light in the scene keeps its values
		if (m_LightManager->HasDirectionalLight())
		{
			light = m_LightManager->GetDirectionalLight();
			if (atmosphere.UseTime)  // Chapter 58d
				light.Direction = -SkyAtmosphere::GetSunDirection(atmosphere);
			if (glm::length(light.Direction) > 0.0f)
			{
				toSun = -light.GetDirection();
				color = glm::max(light.Diffuse, 0.0f);
			}
		}

		// The scene gets what arrives at the ground. After the last sunlight, the moon takes over (Chapter 58d).
		// It is opposite the sun, so its light travels towards the sun
		light.Diffuse = color * SkyAtmosphere::GetSunlight(atmosphere, toSun);
		if (light.Diffuse == glm::vec3(0.0f))
		{
			light.Direction = toSun;
			light.Diffuse = SkyAtmosphere::GetMoonlight(atmosphere, toSun);
		}

		// No light needs no shadows either
		if (light.Diffuse == glm::vec3(0.0f))
			m_LightManager->ClearDirectionalLight();
		else
			m_LightManager->SetDirectionalLight(light);

		{
			GPUTimer::Scope scope(m_Timer.get(), "Atmosphere");
			m_SkyAtmosphere->Update(atmosphere, toSun, color, renderer, *m_FullscreenQuad);
		}
		environment.SkyPtr = m_SkyAtmosphere->GetSky();
		environment.GroundIntensity = 0.0f;  // The computed sky has a ground of its own
	}

	entt::entity SceneRenderer::FindEnvironment(const Scene& scene)
	{
		// EnTT visits the newest first, so a copy replaces its original
		const auto environments = scene.GetRegistry().view<const Environment>(entt::exclude<Inactive>);
		const auto count = static_cast<size_t>(std::distance(environments.begin(), environments.end()));
		const entt::entity entity = count > 0 ? *environments.begin() : entt::null;

		if (count > 1 && count != m_EnvironmentCount)
		{
			const auto* name = scene.GetRegistry().try_get<Name>(entity);
			VP_CORE_WARN("{} environments are active, the picture uses only \"{}\"", count, name ? name->Value : "");
		}
		m_EnvironmentCount = count;
		return entity;
	}

	void SceneRenderer::RenderPicture(RenderView& view, Scene& scene, Renderer& renderer, const ShadowData& shadowData,
		const Environment& environment, const PostProcessing& look)
	{
		Camera& camera = *view.ActiveCamera;
		RenderPath& path = GetPath(view);
		if (!path.ProvidesGBufferDepth())
			view.Geometry = {};  // From another path. It is large, so do not keep it
		const bool drawInstanced = m_InstancedShader != nullptr;

		// =====================================================================
		// 2. Depth/Normal Prepass (Chapter 45)
		// =====================================================================
		const bool pathReady = path.IsValid();
		PrepassOutput prepassOutput;
		// A path with a G-buffer writes its own depth and normals (Chapter 47)
		// SSAO and SSR need depth and normals from one of the two (Chapters 48, 49)
		const bool useSSAO = m_EnableSSAO && m_SSAO && m_SSAO->IsValid();
		const bool useSSR = m_EnableSSR && m_IsUsingIBL && m_SSR && m_SSR->IsValid();
		const bool wantsPrepass = pathReady && (path.NeedsDepthPrepass()
			|| ((m_EnableDepthPrepass || useSSAO || useSSR) && !path.ProvidesGBufferDepth()));
		if (wantsPrepass
			&& m_DepthPrepass && m_DepthPrepass->IsValid())
		{
			GPUTimer::Scope scope(&view.Timer, "Prepass");
			prepassOutput = m_DepthPrepass->Process(view.Prepass, view.HDRDepth, scene, view.VisibleObjects, camera, renderer, drawInstanced, m_EnableNormalMaps);
		}

		// =====================================================================
		// 3. Main Render Path: opaque objects (polymorphic dispatch)
		// =====================================================================
		RenderPassData passData;
		if (pathReady)
		{
			passData.ScenePtr = &scene;
			passData.CameraPtr = &camera;
			passData.RendererPtr = &renderer;
			passData.View = &view;
			passData.VisibleObjects = &view.VisibleObjects;
			passData.Shadow = shadowData;
			passData.Prepass = prepassOutput.Valid ? &prepassOutput : nullptr;
			passData.TargetFramebuffer = view.HDRTarget;
			passData.TargetColor = view.HDRColor;
			passData.TargetDepthStencil = view.HDRDepth;
			passData.Material = m_PBRMaterial;
			passData.InstancedShader = m_InstancedShader;
			passData.Quad = m_FullscreenQuad;
			if (environment.SkyPtr)  // Chapter 58b
			{
				passData.IrradianceMap = environment.SkyPtr->GetIrradianceMap();
				passData.PrefilteredMap = environment.SkyPtr->GetPrefilteredMap();
			}
			passData.BRDFLut = m_BRDFLut;
			passData.UseIBL = m_IsUsingIBL;
			passData.IBLIntensity = environment.IBLIntensity;
			passData.Lights = m_LightManager.get();
			passData.SSAO = useSSAO ? m_SSAO.get() : nullptr;
			passData.SSR = useSSR ? m_SSR.get() : nullptr;
			passData.UseNormalMaps = m_EnableNormalMaps;
			passData.Timer = &view.Timer;
			passData.LowerHemisphereColor = environment.GroundColor;
			passData.LowerHemisphereIntensity = environment.GroundIntensity;
			for (int i = 0; i < 3; i++)
				passData.ClearColor[i] = environment.Background[i];

			path.Execute(passData);
		}

		// Re-bind HDR framebuffer to ensure skybox, transparents and outlines render to correct target
		// (in case Execute() unbound it or the main pass was skipped)
		view.HDRTarget->Bind();

		// =====================================================================
		// 4. Skybox (after opaque so hidden sky is skipped, before transparent so glass blends over it)
		// =====================================================================
		if (m_ShowSkybox && environment.SkyPtr)
		{
			GPUTimer::Scope scope(&view.Timer, "Sky");
			if (environment.SkyPtr == m_SkyAtmosphere->GetSky())  // Chapter 58c
				m_SkyAtmosphere->Render(camera, renderer, *m_FullscreenQuad, m_Time);
			else if (m_Skybox)
				m_Skybox->Render(camera, *environment.SkyPtr->GetCubemap());
		}

		// Keep this picture for the reflections of the next frame (Chapter 49). Glass and outlines are not
		// in the depth buffer, so their color would stick to the surfaces behind them
		if (useSSR && pathReady)
		{
			GPUTimer::Scope scope(&view.Timer, "SSR");
			m_SSR->StoreFrame(view.LastFrame, *view.HDRColor, camera);
		}
		else
		{
			view.ForgetLastFrame();
		}

		// =====================================================================
		// 5. Transparent objects (same render path, blended over opaque + skybox)
		// =====================================================================
		if (pathReady)
		{
			GPUTimer::Scope scope(&view.Timer, "Transparent");
			path.ExecuteTransparent(passData);
		}

		// =====================================================================
		// 6. Stencil Outlines (rendered into HDR framebuffer)
		// =====================================================================
		{
			GPUTimer::Scope scope(&view.Timer, "Outline");
			RenderStencilOutline(view, scene, renderer);
		}

		// Unbind HDR framebuffer
		view.HDRTarget->Unbind();

		// =====================================================================
		// 7. Post-Processing (Bloom -> Tone Mapping -> to the window or a texture)
		// =====================================================================
		if (m_PostProcess && m_PostProcess->IsValid())
		{
			m_PostProcess->Process(view.HDRColor, look, renderer, view.Glow, view.PictureTarget.get(), &view.Timer);
		}

		// Re-enable depth test (post-processing disables it)
		renderer.EnableDepthTest();

		// =====================================================================
		// 8. Debug lines, into the same target (Chapter 61)
		// =====================================================================
		{
			GPUTimer::Scope scope(&view.Timer, "Debug lines");
			m_DebugLines->Render(camera, renderer, *view.HDRDepth);
		}
		if (view.PictureTarget)
			view.PictureTarget->Unbind();
	}

	void SceneRenderer::SetRenderPath(RenderPathType type)
	{
		if (m_CurrentPathType == type)
			return;

		// Somebody may have repaired a shader since the last try (Chapter 67)
		auto& wanted = m_Paths[static_cast<size_t>(type)];
		if (wanted && !wanted->IsValid())
			wanted.reset();

		const RenderPath& path = GetPath(type);
		m_CurrentPathType = type;
		VP_CORE_INFO("Render path switched to: {}", path.GetName());
	}

	void SceneRenderer::ApplyGraphics(const GraphicsSettings& settings)
	{
		SetRenderPath(settings.Path);
		m_EnableSSAO = settings.SSAO;
		m_SSAO->SetSampleCount(settings.SSAOSamples);
		m_EnableSSR = settings.SSR;
		m_SSR->SetStepCount(settings.SSRSteps);
		m_PostProcess->SetEnableBloom(settings.Bloom);
		m_ShadowPass->SetResolution(settings.ShadowMapSize);
	}

	bool SceneRenderer::UsesGraphics(const GraphicsSettings& settings) const
	{
		return m_CurrentPathType == settings.Path
			&& m_EnableSSAO == settings.SSAO
			&& m_SSAO->GetSampleCount() == settings.SSAOSamples
			&& m_EnableSSR == settings.SSR
			&& m_SSR->GetStepCount() == settings.SSRSteps
			&& m_PostProcess->GetEnableBloom() == settings.Bloom
			&& m_ShadowPass->GetResolution() == settings.ShadowMapSize;
	}

	RenderPath& SceneRenderer::GetPath(RenderPathType& type)
	{
		auto& path = m_Paths[static_cast<size_t>(type)];
		if (!path)
		{
			switch (type)
			{
			case RenderPathType::Forward:
				path = std::make_unique<ForwardRenderPath>();
				break;
			case RenderPathType::ForwardPlus:
				path = std::make_unique<ForwardPlusRenderPath>();
				break;
			case RenderPathType::Deferred:
				path = std::make_unique<DeferredRenderPath>();
				break;
			}
			path->OnAttach();
			if (!path->IsValid())
				VP_CORE_WARN("{} is not available, falling back to Forward", path->GetName());
		}
		if (path->IsValid() || type == RenderPathType::Forward)
			return *path;

		// A path whose shaders failed to load would draw nothing (Chapter 46)
		type = RenderPathType::Forward;
		return GetPath(type);
	}

	RenderPath& SceneRenderer::GetPath(const RenderView& view)
	{
		RenderPathType type = view.Path.value_or(m_CurrentPathType);
		return GetPath(type);
	}

	const char* SceneRenderer::GetRenderPathName(const RenderView& view)
	{
		return GetPath(view).GetName();
	}

	void SceneRenderer::OnImGuiDebug(const RenderView& view)
	{
		GetPath(view).OnImGuiDebug(view);
	}

	void SceneRenderer::RenderStencilOutline(const RenderView& view, Scene& scene, Renderer& renderer)
	{
		if (!m_EnableOutlines || !m_OutlineShader) return;

		// The object may be gone since it was selected (Chapter 51)
		auto& registry = scene.GetRegistry();
		if (!registry.valid(view.SelectedObject)) return;

		// Lights and cameras have no mesh to outline (Chapter 52).
		// Instanced objects get no outline: both passes place the mesh with u_Model, but an instanced
		// object's transforms live in its instance buffer, so we would outline a mesh that is not there
		if (!registry.all_of<WorldTransform, MeshRenderer>(view.SelectedObject)) return;
		if (registry.any_of<Instances, Inactive>(view.SelectedObject)) return;

		const glm::mat4 model = registry.get<WorldTransform>(view.SelectedObject).Matrix;
		const auto& mesh = registry.get<MeshRenderer>(view.SelectedObject).MeshPtr;
		const Material& surface = registry.get<MeshRenderer>(view.SelectedObject).GetSurface();
		if (!mesh) return;

		const Camera& camera = *view.ActiveCamera;

		// The same faces and fragments as in the main pass (Chapter 42c)
		surface.DoubleSided ? renderer.DisableFaceCulling() : renderer.EnableFaceCulling();

		// Pass 1: Fill stencil buffer only. The object is already on screen, so color and depth stay untouched
		renderer.ClearStencil();
		renderer.EnableStencilTest();
		renderer.SetStencilFunc(GL_ALWAYS, 1, 0xFF);
		renderer.SetStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
		renderer.SetStencilMask(0xFF);
		renderer.SetDepthFunc(GL_LEQUAL);
		renderer.SetColorMask(false);
		renderer.SetDepthMask(false);

		// Same shader as the main pass, so the depth values match exactly and GL_LEQUAL passes.
		// Only the matrices and the alpha matter: the color it computes is masked out
		if (m_PBRMaterial)
		{
			auto shader = m_PBRMaterial->GetShader();
			shader->Bind();
			shader->SetMatrix4fv("u_View", camera.GetViewMatrix());
			shader->SetMatrix4fv("u_Projection", camera.GetProjectionMatrix());
			shader->SetMatrix4fv("u_Model", model);
			surface.BindAlpha(*shader);

			mesh->Bind();
			renderer.Draw(mesh->GetVertexArray(), mesh->GetIndexBuffer(), *shader);
		}

		renderer.SetColorMask(true);
		renderer.SetDepthFunc(GL_LESS);

		// Pass 2: Render scaled-up outline where stencil != 1 (blended, the outline color has an alpha)
		renderer.SetStencilFunc(GL_NOTEQUAL, 1, 0xFF);
		renderer.SetStencilMask(0x00);
		renderer.EnableBlending();
		renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		m_OutlineShader->Bind();
		m_OutlineShader->SetMatrix4fv("u_View", camera.GetViewMatrix());
		m_OutlineShader->SetMatrix4fv("u_Projection", camera.GetProjectionMatrix());
		m_OutlineShader->SetVec4("u_OutlineColor", m_OutlineColor);
		surface.BindAlpha(*m_OutlineShader);

		glm::mat4 scaledModel = glm::scale(model, glm::vec3(m_OutlineScale));
		m_OutlineShader->SetMatrix4fv("u_Model", scaledModel);

		mesh->Bind();
		renderer.Draw(mesh->GetVertexArray(), mesh->GetIndexBuffer(), *m_OutlineShader);

		// Restore state
		renderer.DisableFaceCulling();
		renderer.DisableBlending();
		renderer.SetDepthMask(true);
		renderer.SetStencilMask(0xFF);
		renderer.DisableStencilTest();
	}
}

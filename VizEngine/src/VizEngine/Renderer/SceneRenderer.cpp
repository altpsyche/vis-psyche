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
#include "GridPass.h"
#include "IconPass.h"
#include "SSAOEffect.h"
#include "SSREffect.h"
#include "SelectionPass.h"
#include "PostProcessPipeline.h"
#include "PBRMaterial.h"
#include "LightManager.h"
#include "SceneState.h"
#include "Sky.h"
#include "Skybox.h"
#include "VizEngine/OpenGL/CubemapUtils.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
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

		// Create the helpers of a viewport (Chapter 71b)
		m_Grid = std::make_unique<GridPass>();
		m_Icons = std::make_unique<IconPass>();

		// Create the outline of the selected entities (Chapter 71)
		m_Selection = std::make_unique<SelectionPass>();

		// Create what belongs to the active scene, such as its lights (Chapter 72b)
		m_ActiveState = std::make_unique<SceneState>();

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

		// Load the shaders for objects (Chapter 65b)
		if (auto shader = LoadShader("resources/shaders/defaultlit.shader"))
			m_PBRMaterial = std::make_shared<PBRMaterial>(shader, "Scene PBR Material");
		m_InstancedShader = LoadShader("resources/shaders/instanced.shader");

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

	// These answer for the active scene (Chapter 72b)
	bool SceneRenderer::IsUsingIBL() const { return m_ActiveState->IsUsingIBL; }
	LightManager* SceneRenderer::GetLightManager() { return &m_ActiveState->Lights; }
	const LightManager* SceneRenderer::GetLightManager() const { return &m_ActiveState->Lights; }
	const ShadowData& SceneRenderer::GetShadow() const { return m_ActiveState->Shadow.Last; }
	size_t SceneRenderer::GetObjectCount() const { return m_ActiveState->ObjectCount; }
	size_t SceneRenderer::GetShadowCasterCount() const { return m_ActiveState->ShadowCasters.size(); }
	const DrawCount& SceneRenderer::GetShadowDrawn() const { return m_ActiveState->ShadowDrawn; }
	const GPUTimer* SceneRenderer::GetTimer() const { return &m_ActiveState->Timer; }

	void SceneRenderer::Render(Scene& scene, const std::vector<RenderView*>& views, Renderer& renderer, SceneState* other)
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
		SceneState& state = other ? *other : *m_ActiveState;  // Chapter 72b

		// =====================================================================
		// 0. Collect the lights of the scene (Chapter 52), upload them before any pass (Chapter 44)
		// =====================================================================
		state.Lights.Collect(scene);
		state.Lights.Upload();
		state.Lights.Bind(0);

		// Without an environment: black, no light from a sky, and the default values (Chapter 58b)
		Environment environment;
		environment.Background = glm::vec3(0.0f);
		PostProcessing look;
		const auto& registry = scene.GetRegistry();
		if (const entt::entity entity = FindEnvironment(scene, state); entity != entt::null)
		{
			environment = registry.get<Environment>(entity);
			if (const auto* found = registry.try_get<PostProcessing>(entity))
				look = *found;
			if (const auto* atmosphere = registry.try_get<Atmosphere>(entity))
				ApplyAtmosphere(*atmosphere, environment, state, renderer);
		}
		const Sky* sky = environment.SkyPtr.get();
		state.IsUsingIBL = m_UseIBL && m_BRDFLut && sky && sky->GetIrradianceMap() && sky->GetPrefilteredMap();

		// =====================================================================
		// Find the objects that the cameras and the sun can see (Chapter 62). This comes before the first
		// picture, because the debug lines are the same for all of them (Chapter 67)
		// =====================================================================
		const bool drawShadows = m_ShadowPass && m_ShadowPass->IsValid() && state.Lights.HasDirectionalLight();
		{
			CPUTimer::Scope scope(m_CPUTimer, "Object culling");

			for (RenderView* view : pictures)
			{
				if (!view->FreezeCulling)
					view->CullingView = view->ActiveCamera->GetProjectionMatrix() * view->ActiveCamera->GetViewMatrix();
				const Frustum cameraView(view->CullingView);
				CollectObjects(*view, scene, state, cameraView);
				DrawCullingShapes(*view, scene, cameraView);
			}

			// An object between the sun and the box still throws a shadow into it (Chapter 35), so no near plane
			state.ShadowCasters.clear();
			if (drawShadows)
				state.ShadowCasters = CollectVisible(scene, state, Frustum(m_ShadowPass->ComputeLightSpaceMatrix(state.Lights.GetDirectionalLight()), false));
		}

		// =====================================================================
		// 1. Shadow Pass (shared across all render paths and views)
		// =====================================================================
		// Without an instanced shader the main pass skips instanced objects, so they throw no shadow either
		const bool drawInstanced = m_InstancedShader != nullptr;

		ShadowData shadowData;
		const DrawCount before = renderer.GetDrawn();
		if (drawShadows)
		{
			GPUTimer::Scope scope(&state.Timer, "Shadow");
			shadowData = m_ShadowPass->Process(state.Shadow, scene, state.ShadowCasters, state.Lights.GetDirectionalLight(), renderer, drawInstanced);
		}
		state.ShadowDrawn = renderer.GetDrawn() - before;

		// =====================================================================
		// The rest of the frame, once per view (Chapter 67)
		// =====================================================================
		m_DebugLines->Upload(pictures, other == nullptr);
		m_Icons->Upload(pictures);
		for (RenderView* view : pictures)
		{
			// Around all passes of the view, so that a tool shows which picture they belong to
			renderer.PushDebugGroup(view->Name);
			const DrawCount start = renderer.GetDrawn();
			RenderPicture(*view, scene, state, renderer, shadowData, environment, look);
			view->Drawn = renderer.GetDrawn() - start;
			renderer.PopDebugGroup();

			view->Timer.EndFrame();
			view->ActiveCamera.reset();
		}
		state.Timer.EndFrame();
	}

	std::vector<entt::entity> SceneRenderer::CollectVisible(const Scene& scene, SceneState& state, const Frustum& frustum)
	{
		std::vector<entt::entity> visible;
		state.ObjectCount = 0;
		for (auto [entity, world, object] :
			scene.GetRegistry().view<const WorldTransform, const MeshRenderer>(entt::exclude<Instances, Inactive>).each())
		{
			if (!object.MeshPtr) continue;
			state.ObjectCount++;
			if (!m_EnableCulling || frustum.Intersects(object.MeshPtr->GetBounds(), world.Matrix))
				visible.push_back(entity);
		}
		return visible;
	}

	void SceneRenderer::CollectObjects(RenderView& view, const Scene& scene, SceneState& state, const Frustum& frustum)
	{
		view.VisibleObjects = CollectVisible(scene, state, frustum);
		std::erase_if(view.VisibleObjects, [&view](entt::entity entity) { return view.Hidden.contains(entity); });

		// Without a shader for them, no pass may draw them, or they would leave depth without a color
		view.VisibleInstances.clear();
		if (!m_InstancedShader) return;
		for (auto [entity, object, instances] :
			scene.GetRegistry().view<const MeshRenderer, const Instances>(entt::exclude<Inactive>).each())
		{
			if (object.MeshPtr && !view.Hidden.contains(entity))
				view.VisibleInstances.push_back(entity);
		}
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

	void SceneRenderer::ApplyAtmosphere(const Atmosphere& atmosphere, Environment& environment, SceneState& state, Renderer& renderer)
	{
		// Most scenes that are not the active one never need it (Chapter 72b)
		if (!state.Atmosphere)
			state.Atmosphere = std::make_unique<SkyAtmosphere>();
		if (!state.Atmosphere->IsValid()) return;

		// Without a sun it is night, as if the sun were straight below us
		glm::vec3 toSun(0.0f, -1.0f, 0.0f);
		glm::vec3 color(0.0f);
		DirectionalLight light;  // A copy. The light in the scene keeps its values
		if (state.Lights.HasDirectionalLight())
		{
			light = state.Lights.GetDirectionalLight();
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
			state.Lights.ClearDirectionalLight();
		else
			state.Lights.SetDirectionalLight(light);

		{
			GPUTimer::Scope scope(&state.Timer, "Atmosphere");
			state.Atmosphere->Update(atmosphere, toSun, color, renderer, *m_FullscreenQuad);
		}
		environment.SkyPtr = state.Atmosphere->GetSky();
		environment.GroundIntensity = 0.0f;  // The computed sky has a ground of its own
	}

	entt::entity SceneRenderer::FindEnvironment(const Scene& scene, SceneState& state)
	{
		// EnTT visits the newest first, so a copy replaces its original
		const auto environments = scene.GetRegistry().view<const Environment>(entt::exclude<Inactive>);
		const auto count = static_cast<size_t>(std::distance(environments.begin(), environments.end()));
		const entt::entity entity = count > 0 ? *environments.begin() : entt::null;

		if (count > 1 && count != state.EnvironmentCount)
		{
			const auto* name = scene.GetRegistry().try_get<Name>(entity);
			VP_CORE_WARN("{} environments are active, the picture uses only \"{}\"", count, name ? name->Value : "");
		}
		state.EnvironmentCount = count;
		return entity;
	}

	void SceneRenderer::RenderPicture(RenderView& view, Scene& scene, SceneState& state, Renderer& renderer, const ShadowData& shadowData,
		const Environment& environment, const PostProcessing& look)
	{
		Camera& camera = *view.ActiveCamera;
		RenderPath& path = GetPath(view);
		if (!path.ProvidesGBufferDepth())
			view.Geometry = {};  // From another path. It is large, so do not keep it

		// =====================================================================
		// 2. Depth/Normal Prepass (Chapter 45)
		// =====================================================================
		const bool pathReady = path.IsValid();
		PrepassOutput prepassOutput;
		// A path with a G-buffer writes its own depth and normals (Chapter 47)
		// SSAO and SSR need depth and normals from one of the two (Chapters 48, 49)
		const bool useSSAO = m_EnableSSAO && m_SSAO && m_SSAO->IsValid();
		const bool useSSR = m_EnableSSR && state.IsUsingIBL && m_SSR && m_SSR->IsValid();
		const bool wantsPrepass = pathReady && (path.NeedsDepthPrepass()
			|| ((m_EnableDepthPrepass || useSSAO || useSSR) && !path.ProvidesGBufferDepth()));
		if (wantsPrepass
			&& m_DepthPrepass && m_DepthPrepass->IsValid())
		{
			GPUTimer::Scope scope(&view.Timer, "Prepass");
			prepassOutput = m_DepthPrepass->Process(view.Prepass, view.HDRDepth, scene, view.VisibleObjects, view.VisibleInstances, camera, renderer, m_EnableNormalMaps);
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
			passData.UseIBL = state.IsUsingIBL;
			passData.IBLIntensity = environment.IBLIntensity;
			passData.Lights = &state.Lights;
			passData.SSAO = useSSAO ? m_SSAO.get() : nullptr;
			passData.SSR = useSSR ? m_SSR.get() : nullptr;
			passData.UseNormalMaps = m_EnableNormalMaps;
			passData.Timer = &view.Timer;
			passData.LowerHemisphereColor = environment.GroundColor;
			passData.LowerHemisphereIntensity = environment.GroundIntensity;
			const glm::vec3 background = view.Backdrop.value_or(environment.Background);  // Chapter 72b
			for (int i = 0; i < 3; i++)
				passData.ClearColor[i] = background[i];

			path.Execute(passData);
		}

		// Re-bind HDR framebuffer to ensure skybox and transparents render to correct target
		// (in case Execute() unbound it or the main pass was skipped)
		view.HDRTarget->Bind();

		// =====================================================================
		// 4. Skybox (after opaque so hidden sky is skipped, before transparent so glass blends over it)
		// =====================================================================
		if (m_ShowSkybox && environment.SkyPtr && !view.Backdrop)
		{
			GPUTimer::Scope scope(&view.Timer, "Sky");
			if (state.Atmosphere && environment.SkyPtr == state.Atmosphere->GetSky())  // Chapter 58c
				state.Atmosphere->Render(camera, renderer, *m_FullscreenQuad, m_Time);
			else if (m_Skybox)
				m_Skybox->Render(camera, *environment.SkyPtr->GetCubemap());
		}

		// Keep this picture for the reflections of the next frame (Chapter 49). Glass is not
		// in the depth buffer, so its color would stick to the surfaces behind it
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

		// Unbind HDR framebuffer
		view.HDRTarget->Unbind();

		// =====================================================================
		// 6. Post-Processing (Bloom -> Tone Mapping -> to the window or a texture)
		// =====================================================================
		if (m_PostProcess && m_PostProcess->IsValid())
		{
			m_PostProcess->Process(view.HDRColor, look, renderer, view.Glow, view.PictureTarget.get(), &view.Timer);
		}

		// Re-enable depth test (post-processing disables it)
		renderer.EnableDepthTest();

		// Below the outline, the lines and the icons (Chapter 71b)
		if (view.Grid)
		{
			GPUTimer::Scope scope(&view.Timer, "Grid");
			if (view.PictureTarget)
				view.PictureTarget->Bind();
			m_Grid->Render(view, camera, renderer, *m_FullscreenQuad);
		}

		// =====================================================================
		// 7. What is at a pixel, and the outline of the selected entities (Chapter 71).
		//    After the tone mapping, so its color arrives as it is
		// =====================================================================
		{
			GPUTimer::Scope scope(&view.Timer, "Outline");
			m_Selection->Pick(view, scene, camera, renderer, *m_Icons);
			if (m_EnableOutlines && m_Selection->Mark(view, scene, camera, renderer, *m_Icons))
			{
				if (view.PictureTarget)
					view.PictureTarget->Bind();
				m_Selection->DrawOutline(view, renderer, *m_FullscreenQuad);
			}
			else if (view.PictureTarget)
				view.PictureTarget->Bind();
		}

		// =====================================================================
		// 8. Debug lines, into the same target (Chapter 61)
		// =====================================================================
		{
			GPUTimer::Scope scope(&view.Timer, "Debug lines");
			m_DebugLines->Render(view, camera, renderer);
		}
		if (!view.Icons.empty())  // Chapter 71b
		{
			GPUTimer::Scope scope(&view.Timer, "Icons");
			m_Icons->Render(view, camera, renderer);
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
}

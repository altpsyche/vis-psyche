// VizEngine/src/VizEngine/Renderer/SceneRenderer.cpp

#include "SceneRenderer.h"
#include "RenderPath.h"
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

#include "imgui.h"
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

	SceneRenderer::SceneRenderer(int width, int height)
		: m_Width(width), m_Height(height)
	{
		// Create HDR framebuffer
		CreateHDRFramebuffer(width, height);

		// Create shared fullscreen quad
		m_FullscreenQuad = std::make_shared<FullscreenQuad>();

		// Create shadow pass
		m_ShadowPass = std::make_unique<ShadowPass>(2048);

		// Create depth/normal prepass (Chapter 45), it shares the depth texture of the HDR framebuffer
		m_DepthPrepass = std::make_unique<DepthNormalPrepass>(width, height, m_HDRDepthTexture);

		// Create ambient occlusion (Chapter 48)
		m_SSAO = std::make_unique<SSAOEffect>(width, height);

		// Create screen-space reflections (Chapter 49)
		m_SSR = std::make_unique<SSREffect>(width, height);

		// Create post-processing pipeline
		m_PostProcess = std::make_unique<PostProcessPipeline>(width, height);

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
		m_ActivePath = CreatePath(m_CurrentPathType);

		VP_CORE_INFO("SceneRenderer created: {}x{}, path={}", width, height, m_ActivePath->GetName());
	}

	SceneRenderer::~SceneRenderer()
	{
		if (m_ActivePath)
			m_ActivePath->OnDetach();
		if (m_ComparePath)
			m_ComparePath->OnDetach();
	}

	// Not in the header, which does not know the classes behind the pointers (Chapter 66e)
	SceneRenderer::SceneRenderer(SceneRenderer&&) noexcept = default;
	SceneRenderer& SceneRenderer::operator=(SceneRenderer&&) noexcept = default;

	void SceneRenderer::ForgetLastFrame()
	{
		m_SSR->ForgetFrame();
		if (m_CompareSSR) m_CompareSSR->ForgetFrame();
	}

	void SceneRenderer::Render(Scene& scene, Camera& camera, Renderer& renderer)
	{
		if (!m_HDREnabled || !m_HDRFramebuffer || !m_PBRMaterial)
			return;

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
		// Find the objects that the camera and the sun can see (Chapter 62)
		// =====================================================================
		const bool drawShadows = m_ShadowPass && m_ShadowPass->IsValid() && m_LightManager->HasDirectionalLight();
		{
			CPUTimer::Scope scope(m_CPUTimer, "Object culling");

			if (!m_FreezeCulling)
				m_CullingView = camera.GetProjectionMatrix() * camera.GetViewMatrix();
			const Frustum cameraView(m_CullingView);
			m_VisibleObjects = CollectVisible(scene, cameraView);
			DrawCullingShapes(scene, cameraView);

			// An object between the sun and the box still throws a shadow into it (Chapter 35), so no near plane
			m_ShadowCasters.clear();
			if (drawShadows)
				m_ShadowCasters = CollectVisible(scene, Frustum(m_ShadowPass->ComputeLightSpaceMatrix(m_LightManager->GetDirectionalLight()), false));
		}

		// =====================================================================
		// 1. Shadow Pass (shared across all render paths)
		// =====================================================================
		// Without an instanced shader the main pass skips instanced objects, so no other pass may draw them
		const bool drawInstanced = m_InstancedShader != nullptr;

		ShadowData shadowData;
		if (drawShadows)
		{
			// Both sides use this shadow map, so it counts for both (Chapter 50)
			GPUTimer::Scope scope(m_Timer.get(), "Shadow");
			GPUTimer::Scope compareScope(m_CompareTimer.get(), "Shadow");
			shadowData = m_ShadowPass->Process(scene, m_ShadowCasters, m_LightManager->GetDirectionalLight(), renderer, drawInstanced);
		}

		// =====================================================================
		// The rest of the frame, once per side (Chapter 50)
		// =====================================================================
		Side side;
		side.Path = m_ActivePath.get();
		side.SSR = m_SSR.get();
		side.EnableSSAO = m_EnableSSAO;
		side.EnableSSR = m_EnableSSR;
		side.Timer = m_Timer.get();

		ScreenRegion left, right;
		if (m_ComparePath)
		{
			// The sides leave two pixels between them. What we clear here shows as a black line
			const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			m_HDRFramebuffer->Unbind();
			renderer.ClearColor(black);

			const int seam = static_cast<int>(m_Seam * m_Width);
			left = { 0, std::max(seam - 1, 0) };
			right = { seam + 1, std::max(m_Width - seam - 1, 0) };
			side.Region = &left;

			m_CompareSSR->SetStepCount(m_SSR->GetStepCount());
			m_CompareSSR->SetMaxDistance(m_SSR->GetMaxDistance());
			m_CompareSSR->SetThickness(m_SSR->GetThickness());

			Side compareSide;
			compareSide.Path = m_ComparePath.get();
			compareSide.SSR = m_CompareSSR.get();
			compareSide.EnableSSAO = m_CompareEnableSSAO;
			compareSide.EnableSSR = m_CompareEnableSSR;
			compareSide.Timer = m_CompareTimer.get();
			compareSide.Region = &right;

			// Side B first: the sides share their framebuffers, and debug views should show side A
			RenderSide(compareSide, scene, camera, renderer, shadowData, environment, look);
		}

		RenderSide(side, scene, camera, renderer, shadowData, environment, look);

		// =====================================================================
		// 8. Debug lines, once for both sides: each side fills the whole depth texture (Chapter 61)
		// =====================================================================
		{
			GPUTimer::Scope scope(m_Timer.get(), "Debug lines");
			GPUTimer::Scope compareScope(m_CompareTimer.get(), "Debug lines");
			m_DebugLines->Render(camera, renderer, *m_HDRDepthTexture);
		}

		m_Timer->EndFrame();
		if (m_CompareTimer)
			m_CompareTimer->EndFrame();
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

	void SceneRenderer::DrawCullingShapes(const Scene& scene, const Frustum& frustum) const
	{
		if (m_FreezeCulling)
			DebugDraw::Frustum(m_CullingView, glm::vec4(1.0f, 1.0f, 0.0f, 1.0f));
		if (!m_ShowObjectBoxes) return;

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
			// Both sides use this sky, so it counts for both (Chapter 50)
			GPUTimer::Scope scope(m_Timer.get(), "Atmosphere");
			GPUTimer::Scope compareScope(m_CompareTimer.get(), "Atmosphere");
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

	void SceneRenderer::RenderSide(const Side& side, Scene& scene, Camera& camera, Renderer& renderer, const ShadowData& shadowData,
		const Environment& environment, const PostProcessing& look)
	{
		const bool drawInstanced = m_InstancedShader != nullptr;

		// =====================================================================
		// 2. Depth/Normal Prepass (Chapter 45)
		// =====================================================================
		const bool pathReady = side.Path && side.Path->IsValid();
		PrepassOutput prepassOutput;
		// A path with a G-buffer writes its own depth and normals (Chapter 47)
		// SSAO and SSR need depth and normals from one of the two (Chapters 48, 49)
		const bool useSSAO = side.EnableSSAO && m_SSAO && m_SSAO->IsValid();
		const bool useSSR = side.EnableSSR && m_IsUsingIBL && side.SSR && side.SSR->IsValid();
		const bool wantsPrepass = pathReady && (side.Path->NeedsDepthPrepass()
			|| ((m_EnableDepthPrepass || useSSAO || useSSR) && !side.Path->ProvidesGBufferDepth()));
		if (wantsPrepass
			&& m_DepthPrepass && m_DepthPrepass->IsValid())
		{
			GPUTimer::Scope scope(side.Timer, "Prepass");
			prepassOutput = m_DepthPrepass->Process(scene, m_VisibleObjects, camera, renderer, drawInstanced, m_EnableNormalMaps);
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
			passData.VisibleObjects = &m_VisibleObjects;
			passData.Shadow = shadowData;
			passData.Prepass = prepassOutput.Valid ? &prepassOutput : nullptr;
			passData.TargetFramebuffer = m_HDRFramebuffer;
			passData.TargetColor = m_HDRColorTexture;
			passData.TargetDepthStencil = m_HDRDepthTexture;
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
			passData.SSR = useSSR ? side.SSR : nullptr;
			passData.UseNormalMaps = m_EnableNormalMaps;
			passData.Timer = side.Timer;
			passData.LowerHemisphereColor = environment.GroundColor;
			passData.LowerHemisphereIntensity = environment.GroundIntensity;
			for (int i = 0; i < 3; i++)
				passData.ClearColor[i] = environment.Background[i];

			side.Path->Execute(passData);
		}

		// Re-bind HDR framebuffer to ensure skybox, transparents and outlines render to correct target
		// (in case Execute() unbound it or the main pass was skipped)
		m_HDRFramebuffer->Bind();

		// =====================================================================
		// 4. Skybox (after opaque so hidden sky is skipped, before transparent so glass blends over it)
		// =====================================================================
		if (m_ShowSkybox && environment.SkyPtr)
		{
			GPUTimer::Scope scope(side.Timer, "Sky");
			if (environment.SkyPtr == m_SkyAtmosphere->GetSky())  // Chapter 58c
				m_SkyAtmosphere->Render(camera, renderer, *m_FullscreenQuad, m_Time);
			else if (m_Skybox)
				m_Skybox->Render(camera, *environment.SkyPtr->GetCubemap());
		}

		// Keep this picture for the reflections of the next frame (Chapter 49). Glass and outlines are not
		// in the depth buffer, so their color would stick to the surfaces behind them
		if (useSSR && pathReady)
		{
			GPUTimer::Scope scope(side.Timer, "SSR");
			side.SSR->StoreFrame(*m_HDRColorTexture, camera);
		}
		else if (side.SSR)
		{
			side.SSR->ForgetFrame();
		}

		// =====================================================================
		// 5. Transparent objects (same render path, blended over opaque + skybox)
		// =====================================================================
		if (pathReady)
		{
			GPUTimer::Scope scope(side.Timer, "Transparent");
			side.Path->ExecuteTransparent(passData);
		}

		// =====================================================================
		// 6. Stencil Outlines (rendered into HDR framebuffer)
		// =====================================================================
		{
			GPUTimer::Scope scope(side.Timer, "Outline");
			RenderStencilOutline(scene, camera, renderer);
		}

		// Unbind HDR framebuffer
		m_HDRFramebuffer->Unbind();

		// =====================================================================
		// 7. Post-Processing (Bloom -> Tone Mapping -> to screen)
		// =====================================================================
		if (m_PostProcess && m_PostProcess->IsValid() && m_HDRColorTexture)
		{
			m_PostProcess->Process(m_HDRColorTexture, look, renderer, m_Width, m_Height, side.Region, side.Timer);
		}

		// Re-enable depth test (post-processing disables it)
		renderer.EnableDepthTest();
	}

	void SceneRenderer::SetRenderPath(RenderPathType type)
	{
		if (m_CurrentPathType == type && m_ActivePath)
			return;

		if (m_ActivePath)
			m_ActivePath->OnDetach();

		m_ActivePath = CreatePath(type);
		m_CurrentPathType = type;
		VP_CORE_INFO("Render path switched to: {}", m_ActivePath->GetName());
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

	std::unique_ptr<RenderPath> SceneRenderer::CreatePath(RenderPathType& type) const
	{
		std::unique_ptr<RenderPath> path;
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

		path->OnAttach(m_Width, m_Height);

		// A path whose shaders failed to load would draw nothing (Chapter 46)
		if (!path->IsValid() && type != RenderPathType::Forward)
		{
			VP_CORE_WARN("{} is not available, falling back to Forward", path->GetName());
			path = std::make_unique<ForwardRenderPath>();
			path->OnAttach(m_Width, m_Height);
			type = RenderPathType::Forward;
		}
		return path;
	}

	void SceneRenderer::SetEnableComparison(bool enable)
	{
		if (enable == GetEnableComparison()) return;

		if (enable)
		{
			m_ComparePath = CreatePath(m_ComparePathType);
			m_CompareSSR = std::make_unique<SSREffect>(m_Width, m_Height);
			m_CompareTimer = std::make_unique<GPUTimer>();
		}
		else
		{
			m_ComparePath->OnDetach();
			m_ComparePath.reset();
			m_CompareSSR.reset();
			m_CompareTimer.reset();
		}
	}

	void SceneRenderer::SetComparePath(RenderPathType type)
	{
		if (m_ComparePathType == type) return;

		m_ComparePathType = type;
		if (m_ComparePath)
		{
			m_ComparePath->OnDetach();
			m_ComparePath = CreatePath(m_ComparePathType);
		}
	}

	const char* SceneRenderer::GetComparePathName() const
	{
		return m_ComparePath ? m_ComparePath->GetName() : "None";
	}

	const char* SceneRenderer::GetRenderPathName() const
	{
		return m_ActivePath ? m_ActivePath->GetName() : "None";
	}

	void SceneRenderer::OnResize(int width, int height)
	{
		if (width <= 0 || height <= 0) return;

		int oldWidth = m_Width;
		int oldHeight = m_Height;

		m_Width = width;
		m_Height = height;

		// Recreate HDR framebuffer
		auto oldFB = m_HDRFramebuffer;
		auto oldColor = m_HDRColorTexture;
		auto oldDepth = m_HDRDepthTexture;

		CreateHDRFramebuffer(width, height);

		if (!m_HDREnabled)
		{
			// Restore old resources and dimensions on failure
			m_HDRFramebuffer = oldFB;
			m_HDRColorTexture = oldColor;
			m_HDRDepthTexture = oldDepth;
			m_HDREnabled = (m_HDRFramebuffer != nullptr);
			m_Width = oldWidth;
			m_Height = oldHeight;
			return;
		}

		// Resize prepass: it must follow the new HDR depth texture (Chapter 45)
		if (m_DepthPrepass)
			m_DepthPrepass->OnResize(width, height, m_HDRDepthTexture);

		// Resize ambient occlusion (Chapter 48)
		if (m_SSAO)
			m_SSAO->OnResize(width, height);

		// Resize screen-space reflections (Chapter 49)
		if (m_SSR)
			m_SSR->OnResize(width, height);

		// Resize render path
		if (m_ActivePath)
			m_ActivePath->OnResize(width, height);

		// Resize side B of the comparison (Chapter 50)
		if (m_ComparePath)
		{
			m_ComparePath->OnResize(width, height);
			m_CompareSSR->OnResize(width, height);
		}

		// Resize post-processing
		if (m_PostProcess)
			m_PostProcess->OnResize(width, height);
	}

	void SceneRenderer::OnImGuiDebug()
	{
		// Both sides can show the same widgets, so each side gets IDs of its own (Chapter 50)
		auto show = [](const char* name, RenderPath* path)
		{
			if (!path) return;
			ImGui::PushID(name);
			ImGui::SeparatorText(name);
			path->OnImGuiDebug();
			ImGui::PopID();
		};
		show("Side A", m_ActivePath.get());
		show("Side B", m_ComparePath.get());
	}

	void SceneRenderer::CreateHDRFramebuffer(int width, int height)
	{
		m_HDRColorTexture = std::make_shared<Texture>(
			width, height, GL_RGB16F, GL_RGB, GL_FLOAT
		);

		m_HDRDepthTexture = std::make_shared<Texture>(
			width, height, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8
		);

		m_HDRFramebuffer = std::make_shared<Framebuffer>(width, height);
		m_HDRFramebuffer->AttachColorTexture(m_HDRColorTexture, 0);
		m_HDRFramebuffer->AttachDepthStencilTexture(m_HDRDepthTexture);
		m_HDRColorTexture->SetName("HDR color");
		m_HDRDepthTexture->SetName("HDR depth");
		m_HDRFramebuffer->SetName("HDR");

		if (!m_HDRFramebuffer->IsComplete())
		{
			VP_CORE_ERROR("SceneRenderer: HDR Framebuffer not complete!");
			m_HDREnabled = false;
			return;
		}

		m_HDREnabled = true;
	}

	void SceneRenderer::RenderStencilOutline(Scene& scene, Camera& camera, Renderer& renderer)
	{
		if (!m_EnableOutlines || !m_OutlineShader) return;

		// The object may be gone since it was selected (Chapter 51)
		auto& registry = scene.GetRegistry();
		if (!registry.valid(m_SelectedObject)) return;

		// Lights and cameras have no mesh to outline (Chapter 52).
		// Instanced objects get no outline: both passes place the mesh with u_Model, but an instanced
		// object's transforms live in its instance buffer, so we would outline a mesh that is not there
		if (!registry.all_of<WorldTransform, MeshRenderer>(m_SelectedObject)) return;
		if (registry.any_of<Instances, Inactive>(m_SelectedObject)) return;

		const glm::mat4 model = registry.get<WorldTransform>(m_SelectedObject).Matrix;
		const auto& mesh = registry.get<MeshRenderer>(m_SelectedObject).MeshPtr;
		const Material& surface = registry.get<MeshRenderer>(m_SelectedObject).GetSurface();
		if (!mesh) return;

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

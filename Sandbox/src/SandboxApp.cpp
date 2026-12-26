// Sandbox/src/SandboxApp.cpp

#include <VizEngine.h>
#include <VizEngine/OpenGL/Commons.h>
#include <VizEngine/OpenGL/Texture3D.h>
#include <VizEngine/OpenGL/GPUTimer.h>
#include <VizEngine/Renderer/SceneRenderer.h>
#include <VizEngine/Renderer/PostProcessPipeline.h>
#include <VizEngine/Renderer/LightManager.h>
#include <VizEngine/Renderer/ShadowPass.h>
#include <VizEngine/Renderer/DepthNormalPrepass.h>
#include <VizEngine/Renderer/SSAOEffect.h>
#include <VizEngine/Renderer/SSREffect.h>
#include <VizEngine/Renderer/RenderPath.h>

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

// Components of the Sandbox (Chapter 51). The engine does not know them, and does not need to

// Turns an object around its vertical axis
struct Spin
{
	float Speed = 0.5f;  // Radians per second
};

// Moves an object up and down
struct Hover
{
	float Height = 0.5f;
	float Speed = 2.0f;  // Radians per second, one up and down is 2 * pi

	float Time = 0.0f;    // Starts when the component is added, so the object does not jump
	float Offset = 0.0f;  // What Hover has added to the height of the object so far
};

// Groups for the panel Lighting (Chapter 52). They have no data
struct MainLight {};
struct SmallLight {};

// Switches an object off and on again (Chapter 58)
struct Blink
{
	float Interval = 1.0f;  // Seconds
	float Time = 0.0f;      // Since the last change
};

static const char* const DuckFile = "assets/gltf-samples/Models/Duck/glTF-Binary/Duck.glb";

class Sandbox : public VizEngine::Application
{
public:
	void OnCreate() override
	{
		// =========================================================================
		// Build Scene
		// =========================================================================
		RegisterComponents();
		auto& registry = m_Scene.GetRegistry();
		registry.on_destroy<Hover>().connect<&Sandbox::OnHoverRemoved>();

		// Add a ground plane
		const entt::entity groundEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/plane/20/5"), "Ground");
		registry.get<VizEngine::Transform>(groundEntity).Position = glm::vec3(0.0f, -1.0f, 0.0f);
		registry.get<VizEngine::MeshRenderer>(groundEntity).Surface = GetMaterial("marble");

		m_SelectedObject = groundEntity;

		// Add a pyramid
		const entt::entity pyramidEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/pyramid"), "Pyramid");
		auto& pyramid = registry.get<VizEngine::Transform>(pyramidEntity);
		registry.emplace<Spin>(pyramidEntity);
		pyramid.Position = glm::vec3(-3.0f, -1.0f, 0.0f);
		pyramid.Scale = glm::vec3(2.0f, 4.0f, 2.0f);
		registry.get<VizEngine::MeshRenderer>(pyramidEntity).Surface = GetMaterial("damask");

		// Add a cube
		const entt::entity cubeEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/cube"), "Cube");
		auto& cube = registry.get<VizEngine::Transform>(cubeEntity);
		registry.emplace<Spin>(cubeEntity);
		cube.Position = glm::vec3(3.0f, 0.0f, 0.0f);
		cube.Scale = glm::vec3(2.0f);
		registry.get<VizEngine::MeshRenderer>(cubeEntity).Surface = GetMaterial("wicker");

		// =========================================================================
		// Load glTF Model
		// =========================================================================
		auto duckModel = VizEngine::Assets::GetModel(DuckFile);
		if (duckModel)
		{
			VP_INFO("Duck model loaded: {} meshes", duckModel->GetMeshCount());

			// Add initial duck to scene
			for (size_t i = 0; i < duckModel->GetMeshCount(); i++)
			{
				const entt::entity duckEntity = m_Scene.Add(duckModel->GetMeshes()[i], "Duck");
				auto& duckTransform = registry.get<VizEngine::Transform>(duckEntity);
				registry.emplace<Spin>(duckEntity);
				duckTransform.Position = glm::vec3(0.0f, -1.2f, 3.0f);  // Its lowest point is 0.2 above its origin
				duckTransform.Scale = glm::vec3(0.02f);

				// The material of the file, for all ducks together (Chapter 56b)
				registry.get<VizEngine::MeshRenderer>(duckEntity).Surface = duckModel->GetMaterialForMesh(i);
			}
		}
		else
		{
			VP_ERROR("Failed to load Duck model!");
		}

		// Add a water bottle, which uses every glTF material map
		auto bottleModel = VizEngine::Assets::GetModel("assets/gltf-samples/Models/WaterBottle/glTF-Binary/WaterBottle.glb");
		if (bottleModel && bottleModel->GetMeshCount() > 0)
		{
			const entt::entity bottleEntity = m_Scene.Add(bottleModel->GetMeshes()[0], "Water Bottle");
			auto& bottle = registry.get<VizEngine::Transform>(bottleEntity);
			registry.emplace<Spin>(bottleEntity);
			bottle.Position = glm::vec3(1.5f, 0.042f, -5.0f);
			bottle.Scale = glm::vec3(8.0f);
			bottle.Rotation.y = glm::radians(-80.0f);  // Logo and display towards the camera
			registry.get<VizEngine::MeshRenderer>(bottleEntity).Surface = bottleModel->GetMaterialForMesh(0);
		}
		else
		{
			VP_ERROR("Failed to load Water Bottle model!");
		}

		// Add a sphere
		const entt::entity sphereEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/sphere"), "Sphere");
		auto& sphere = registry.get<VizEngine::Transform>(sphereEntity);
		registry.emplace<Spin>(sphereEntity);
		sphere.Position = glm::vec3(-1.5f, 0.0f, -4.0f);
		registry.get<VizEngine::MeshRenderer>(sphereEntity).Surface = GetMaterial("gold");

		// Add a transparent glass pane
		const entt::entity glassEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/cube"), "Glass Pane");
		auto& glassTransform = registry.get<VizEngine::Transform>(glassEntity);
		glassTransform.Position = glm::vec3(0.0f, 3.0f, -2.0f);
		glassTransform.Scale = glm::vec3(4.0f, 4.0f, 0.1f);
		registry.get<VizEngine::MeshRenderer>(glassEntity).Surface = GetMaterial("glass");

		// =========================================================================
		// Lighting
		// =========================================================================
		// The sun is far away: it has a direction, but no Transform
		auto& sun = registry.emplace<VizEngine::DirectionalLight>(m_Scene.Create("Sun"));
		sun.Direction = glm::vec3(-0.5f, -1.0f, 0.3f);
		sun.Diffuse = m_SunColor * m_SunIntensity;

		const glm::vec3 lightPositions[] = {
			glm::vec3(-10.0f,  10.0f, 10.0f),
			glm::vec3( 10.0f,  10.0f, 10.0f),
			glm::vec3(-10.0f, -10.0f, 10.0f),
			glm::vec3( 10.0f, -10.0f, 10.0f)
		};
		for (const glm::vec3& position : lightPositions)
		{
			const entt::entity lightEntity = m_Scene.Create("Light " + std::to_string(registry.view<MainLight>().size() + 1));
			registry.emplace<MainLight>(lightEntity);
			registry.emplace<VizEngine::Transform>(lightEntity, position);
			registry.emplace<VizEngine::PointLight>(lightEntity).Diffuse = m_PBRLightColor * m_PBRLightIntensity;
		}

		// =========================================================================
		// Camera
		// =========================================================================
		m_CameraEntity = m_Scene.Create("Camera");
		registry.emplace<VizEngine::CameraLens>(m_CameraEntity);
		auto& cameraTransform = registry.emplace<VizEngine::Transform>(m_CameraEntity);
		cameraTransform.Position = glm::vec3(0.0f, 6.0f, -15.0f);
		cameraTransform.Rotation.x = 0.3f;  // Look slightly down, in radians

		// =========================================================================
		// Load Assets
		// =========================================================================
		m_DefaultLitShader = std::make_shared<VizEngine::Shader>("resources/shaders/defaultlit.shader");
		m_InstancedShader = std::make_shared<VizEngine::Shader>("resources/shaders/instanced.shader");

		// =========================================================================
		// Create Skybox from HDRI
		// =========================================================================
		VP_INFO("Loading environment HDRI...");

		// Load HDR equirectangular map
		auto environmentHDRI = VizEngine::Texture::LoadHDR(
			"resources/textures/environments/qwantani_dusk_2_puresky_2k.hdr"
		);

		// Convert to cubemap (one-time operation)
		int cubemapResolution = 512;  // 512x512 per face
		m_SkyboxCubemap = VizEngine::CubemapUtils::EquirectangularToCubemap(
			environmentHDRI,
			cubemapResolution
		);

		// Release the original HDRI (12.6 MB of GPU memory for a 2K image)
		// The cubemap now contains all the data we need
		environmentHDRI.reset();

		if (!m_SkyboxCubemap)
		{
			VP_ERROR("Failed to create skybox cubemap - disabling skybox/IBL");
			m_ShowSkybox = false;
			m_UseIBL = false;
		}
		else
		{
			m_Skybox = std::make_unique<VizEngine::Skybox>(m_SkyboxCubemap);
			VP_INFO("Skybox ready!");
		}

		// =========================================================================
		// Generate IBL Maps (one-time cost at startup)
		// =========================================================================
		if (m_UseIBL)
		{
			auto iblStart = std::chrono::high_resolution_clock::now();

			m_IrradianceMap = VizEngine::CubemapUtils::GenerateIrradianceMap(m_SkyboxCubemap, 32);
			m_PrefilteredMap = VizEngine::CubemapUtils::GeneratePrefilteredMap(m_SkyboxCubemap, 512);
			m_BRDFLut = VizEngine::CubemapUtils::GenerateBRDFLUT(512);

			auto iblEnd = std::chrono::high_resolution_clock::now();
			auto iblDuration = std::chrono::duration_cast<std::chrono::milliseconds>(iblEnd - iblStart);

			if (m_IrradianceMap && m_PrefilteredMap && m_BRDFLut)
			{
				VP_INFO("IBL maps generated in {}ms", iblDuration.count());
			}
			else
			{
				VP_ERROR("Failed to generate IBL maps - IBL disabled");
				m_UseIBL = false;
			}
		}

		// =========================================================================
		// Material System Setup (Chapter 42)
		// =========================================================================
		m_PBRMaterial = std::make_shared<VizEngine::PBRMaterial>(m_DefaultLitShader, "Scene PBR Material");

		// Textures that are the same for every object
		m_PBRMaterial->SetIrradianceMap(m_IrradianceMap);
		m_PBRMaterial->SetPrefilteredMap(m_PrefilteredMap);
		m_PBRMaterial->SetBRDFLUT(m_BRDFLut);

		// =========================================================================
		// Create Scene Renderer (Chapter 43)
		// =========================================================================
		m_SceneRenderer = std::make_unique<VizEngine::SceneRenderer>(m_WindowWidth, m_WindowHeight);

		// Wire up external resources
		m_SceneRenderer->SetPBRMaterial(m_PBRMaterial);
		m_SceneRenderer->SetIBLMaps(m_IrradianceMap, m_PrefilteredMap, m_BRDFLut);
		m_SceneRenderer->SetUseIBL(m_UseIBL);
		m_SceneRenderer->SetIBLIntensity(m_IBLIntensity);
		m_SceneRenderer->SetSkybox(m_Skybox.get());
		m_SceneRenderer->SetShowSkybox(m_ShowSkybox);
		m_SceneRenderer->SetClearColor(m_ClearColor);

		// Outline settings
		auto outlineShader = std::make_shared<VizEngine::Shader>("resources/shaders/outline.shader");
		m_SceneRenderer->SetOutlineShader(outlineShader);
		m_SceneRenderer->SetEnableOutlines(m_EnableOutlines);
		m_SceneRenderer->SetOutlineColor(m_OutlineColor);
		m_SceneRenderer->SetOutlineScale(m_OutlineScale);
		m_SceneRenderer->SetSelectedObject(m_SelectedObject);
		m_SceneRenderer->SetInstancedShader(m_InstancedShader);

		// Color grading LUT (Chapter 41)
		if (auto* postProcess = m_SceneRenderer->GetPostProcess())
			postProcess->SetColorGradingLUT(CreateTealOrangeLUT());

		// Render path and quality level, as the user left them (Chapter 55b)
		m_SceneRenderer->ApplyGraphics(VizEngine::Engine::Get().GetGraphicsSettings());

		VP_INFO("Scene Renderer initialized: {}", m_SceneRenderer->GetRenderPathName());

		// =========================================================================
		// Chapter 35: Instancing Demo Setup
		// =========================================================================
		SetupInstancingDemo();

		// =========================================================================
		// Chapter 42c: Cut-out leaves in a glass vase
		// =========================================================================
		CreateVase();

		// =========================================================================
		// Chapter 52: An object that is also a light
		// =========================================================================
		CreateLamp();
	}

	void OnUpdate(float deltaTime) override
	{
		// =========================================================================
		// Engine Stats
		// =========================================================================
		m_FpsFrameCount++;
		m_FpsUpdateTimer += deltaTime;
		if (m_FpsUpdateTimer >= 0.5f)  // Average of 0.5 seconds
		{
			m_CurrentFPS = m_FpsFrameCount / m_FpsUpdateTimer;
			m_FpsFrameCount = 0;
			m_FpsUpdateTimer = 0.0f;
		}

		// =========================================================================
		// Systems (Chapters 51, 53)
		// =========================================================================
		// The order matters: who changes a Transform comes before who reads the result
		UpdateCamera(deltaTime);                       // Input
		UpdateSpin(deltaTime * m_AnimationSpeed);      // Animation
		UpdateHover(deltaTime * m_AnimationSpeed);
		UpdateBlink(deltaTime * m_AnimationSpeed);
		m_Scene.UpdateWorldTransforms();               // Results, for the camera, the lights and all passes

		// =========================================================================
		// Sync settings to SceneRenderer (in case ImGui changed them)
		// =========================================================================
		if (m_SceneRenderer)
		{
			m_SceneRenderer->SetUseIBL(m_UseIBL);
			m_SceneRenderer->SetIBLIntensity(m_IBLIntensity);
			m_SceneRenderer->SetShowSkybox(m_ShowSkybox);
			m_SceneRenderer->SetClearColor(m_ClearColor);
			m_SceneRenderer->SetLowerHemisphereColor(m_LowerHemisphereColor);
			m_SceneRenderer->SetLowerHemisphereIntensity(m_LowerHemisphereIntensity);
			m_SceneRenderer->SetEnableOutlines(m_EnableOutlines);
			m_SceneRenderer->SetOutlineColor(m_OutlineColor);
			m_SceneRenderer->SetOutlineScale(m_OutlineScale);
			m_SceneRenderer->SetSelectedObject(m_SelectedObject);
		}
	}

	void OnRender() override
	{
		auto& engine = VizEngine::Engine::Get();
		auto& renderer = engine.GetRenderer();

		// A minimized window has no area, so there is nothing to draw
		if (m_WindowWidth <= 0 || m_WindowHeight <= 0) return;

		// =========================================================================
		// Main Rendering Pipeline (Chapter 43: SceneRenderer)
		// =========================================================================
		if (m_SceneRenderer)
		{
			VizEngine::Camera camera = m_Scene.GetCamera(m_CameraEntity, GetAspectRatio());
			m_SceneRenderer->Render(m_Scene, camera, renderer);
		}
	}

	void OnImGuiRender() override
	{
		if (!m_SceneRenderer) return;
		auto& uiManager = VizEngine::Engine::Get().GetUIManager();

		// One window with a section for each topic (Chapter 50)
		auto section = [&](const char* label, void (Sandbox::*draw)(VizEngine::UIManager&), bool openAtFirst = false)
		{
			if (uiManager.StartSection(label, openAtFirst))
			{
				(this->*draw)(uiManager);
				uiManager.EndSection();
			}
		};

		uiManager.SetNextWindowPlace(10.0f, 10.0f, 380.0f, 700.0f);
		uiManager.StartWindow("Settings");
		uiManager.Text("F1 stats, F2 compare, F3 debug views");
		// The picture does not show these errors, because the old version stays (Chapter 57)
		for (const auto& files : { VizEngine::Shader::GetBrokenFiles(), VizEngine::Assets::GetBrokenFiles() })
		{
			for (const std::string& file : files)
				uiManager.ErrorText("Error in %s", Shorten(file).c_str());
		}
		section("Quality", &Sandbox::DrawQuality, true);
		section("Comparison", &Sandbox::DrawComparison);
		section("Scene Objects", &Sandbox::DrawSceneObjects);
		section("Assets", &Sandbox::DrawAssets);
		section("Lighting", &Sandbox::DrawLighting);
		section("Scene Controls", &Sandbox::DrawSceneControls);
		section("Skybox", &Sandbox::DrawSkybox);
		section("IBL", &Sandbox::DrawIBL);
		section("HDR & Tone Mapping", &Sandbox::DrawToneMapping);
		section("Post-Processing", &Sandbox::DrawPostProcessing);
		section("Depth Prepass", &Sandbox::DrawDepthPrepass);
		section("SSAO", &Sandbox::DrawSSAO);
		section("SSR", &Sandbox::DrawSSR);
		uiManager.EndWindow();

		if (m_ShowDebugViews)
		{
			uiManager.SetNextWindowPlace(400.0f, 10.0f, 370.0f, 700.0f);
			uiManager.StartWindow("Debug Views");
			DrawDebugViews(uiManager);
			uiManager.EndWindow();
		}

		if (m_ShowEngineStats)
		{
			uiManager.StartOverlay("Stats");
			DrawStats(uiManager);
			uiManager.EndWindow();
		}
	}

	// Frame rate, and the GPU time of each pass (Chapter 50)
	void DrawStats(VizEngine::UIManager& uiManager)
	{
		uiManager.Text("%.0f FPS, %d x %d", m_CurrentFPS, m_WindowWidth, m_WindowHeight);

		// Times of a debug build say little about the finished program (Chapter 54)
#ifdef VP_DEBUG_BUILD
		const char* build = "Debug";
#else
		const char* build = "Release";
#endif
		uiManager.Text("%s build, debug context: %s", build,
			VizEngine::Engine::Get().HasDebugContext() ? "yes" : "no");
		uiManager.Separator();

		const auto* timer = m_SceneRenderer->GetTimer();
		const auto* compareTimer = m_SceneRenderer->GetCompareTimer();  // Null without a comparison

		auto row = [&](const char* name, float time, float compareTime)
		{
			if (compareTimer)
				uiManager.Text("%-13s %8.3f %8.3f", name, time, compareTime);
			else
				uiManager.Text("%-13s %8.3f", name, time);
		};

		if (compareTimer)
			uiManager.Text("%-13s %8s %8s", "GPU ms", m_SceneRenderer->GetRenderPathName(), m_SceneRenderer->GetComparePathName());
		else
			uiManager.Text("%-13s %8s", "GPU ms", m_SceneRenderer->GetRenderPathName());

		// The names that the engine gives to its passes, in the order of a frame
		for (const char* name : { "Shadow", "Prepass", "G-buffer", "Light culling", "SSAO", "SSR", "Lighting",
			"Sky", "Transparent", "Outline", "Bloom", "Tone mapping" })
		{
			row(name, timer->GetMilliseconds(name), compareTimer ? compareTimer->GetMilliseconds(name) : 0.0f);
		}
		uiManager.Separator();
		row("Total", timer->GetTotalMilliseconds(), compareTimer ? compareTimer->GetTotalMilliseconds() : 0.0f);
	}

	// The textures between the passes (Chapter 50). With a comparison they belong to side A
	void DrawDebugViews(VizEngine::UIManager& uiManager)
	{
		auto show = [&](const char* label, const std::shared_ptr<VizEngine::Texture>& texture)
		{
			if (!texture || !uiManager.StartSection(label)) return;

			const float width = 320.0f;
			uiManager.Image(reinterpret_cast<void*>(static_cast<uintptr_t>(texture->GetID())),
				width, width * texture->GetHeight() / texture->GetWidth());
			uiManager.Text("%d x %d", texture->GetWidth(), texture->GetHeight());
			uiManager.EndSection();
		};

		// Without a sun, the shadow map is the one of an earlier frame
		if (m_SceneRenderer->GetLightManager()->HasDirectionalLight())
			show("Shadow map", m_SceneRenderer->GetShadowPass()->GetShadowMap());
		// Negative components show black. Deferred has its own normals, see below
		if (m_SceneRenderer->GetRenderPathType() != VizEngine::RenderPathType::Deferred)
			show("World normals", m_SceneRenderer->GetDepthPrepass()->GetNormalTexture());
		if (m_SceneRenderer->GetEnableSSAO())
			show("SSAO (red: open, black: occluded)", m_SceneRenderer->GetSSAO()->GetTexture());
		if (m_SceneRenderer->GetEnableSSR() && m_UseIBL)
			show("SSR (what a mirror would show)", m_SceneRenderer->GetSSR()->GetTexture());

		// Tiles, heatmap and G-buffer
		m_SceneRenderer->OnImGuiDebug();
	}

	void DrawSceneObjects(VizEngine::UIManager& uiManager)
	{
		auto& registry = m_Scene.GetRegistry();

		// Everything with a Name, also lights and the camera (Chapter 52)
		auto objects = registry.view<VizEngine::Name>();
		uiManager.Text("Entities (%zu)", objects.size());
		uiManager.Separator();

		// A view starts with the newest entity, so go backwards to see the oldest first.
		// Children follow their parent (Chapter 53)
		for (auto it = objects.rbegin(); it != objects.rend(); ++it)
		{
			if (m_Scene.GetParent(*it) == entt::null)
				DrawBranch(uiManager, *it, 0);
		}

		uiManager.Separator();

		// Edit selected object
		if (registry.valid(m_SelectedObject))
		{
			DrawSelectedObject(uiManager, m_SelectedObject);
		}

		uiManager.Separator();

		// Add new objects
		if (uiManager.Button("Add Pyramid"))
		{
			const entt::entity newEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/pyramid"), "Pyramid " + std::to_string(m_NextObjectID++));
			registry.emplace<Spin>(newEntity);
			registry.get<VizEngine::Transform>(newEntity).Scale = glm::vec3(2.0f, 4.0f, 2.0f);
			registry.get<VizEngine::MeshRenderer>(newEntity).Surface = GetMaterial("damask");
		}
		uiManager.SameLine();
		if (uiManager.Button("Add Cube"))
		{
			const entt::entity newEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/cube"), "Cube " + std::to_string(m_NextObjectID++));
			registry.emplace<Spin>(newEntity);
			registry.get<VizEngine::Transform>(newEntity).Scale = glm::vec3(2.0f);
			registry.get<VizEngine::MeshRenderer>(newEntity).Surface = GetMaterial("wicker");
		}
		uiManager.SameLine();
		if (uiManager.Button("Add Duck"))
		{
			// Reads the file only if nobody has loaded the duck before (Chapter 56)
			if (auto duck = VizEngine::Assets::GetModel(DuckFile); duck && duck->IsValid())
			{
				const entt::entity newEntity = m_Scene.Add(duck->GetMeshes()[0], "Duck " + std::to_string(m_NextObjectID++));
				registry.emplace<Spin>(newEntity);
				registry.get<VizEngine::Transform>(newEntity).Scale = glm::vec3(0.02f);
				registry.get<VizEngine::MeshRenderer>(newEntity).Surface = duck->GetMaterialForMesh(0);
			}
		}
		uiManager.SameLine();
		if (uiManager.Button("Add Sphere"))
		{
			const entt::entity newEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/sphere"), "Sphere " + std::to_string(m_NextObjectID++));
			registry.emplace<Spin>(newEntity);
			auto& surface = *registry.get<VizEngine::MeshRenderer>(newEntity).Surface;  // One of its own
			surface.BaseColor = glm::vec4(0.8f, 0.2f, 0.2f, 1.0f);
			surface.Metallic = 0.5f;
			surface.Roughness = 0.3f;
		}
		uiManager.Separator();

		uiManager.Text("Outline of the selected object (F5)");
		uiManager.Checkbox("Enable Outlines", &m_EnableOutlines);
		uiManager.ColorEdit4("Outline Color", &m_OutlineColor.x);
		uiManager.SliderFloat("Outline Scale", &m_OutlineScale, 1.01f, 1.3f);
	}

	// What is loaded, and how many pointers to it exist (Chapter 56)
	void DrawAssets(VizEngine::UIManager& uiManager)
	{
		uiManager.Text("Users  ID");
		for (const auto& asset : VizEngine::Assets::GetList())
			uiManager.Text("%5ld  %s", asset.Users, Shorten(asset.ID).c_str());

		if (uiManager.Button("Remove Unused"))
			VizEngine::Assets::RemoveUnused();
	}

	// The end of a long ID, with the name of the file, says more than its beginning
	static std::string Shorten(const std::string& id, size_t length = 40)
	{
		return id.size() <= length ? id : "..." + id.substr(id.size() - (length - 3));
	}

	// One line for the entity, and one for everything below it (Chapter 53)
	void DrawBranch(VizEngine::UIManager& uiManager, entt::entity entity, int depth)
	{
		const auto* name = m_Scene.GetRegistry().try_get<VizEngine::Name>(entity);
		// ImGui does not show what follows ##. It makes the labels of two entities with the same name different (Chapter 58)
		const std::string label = std::string(depth * 4, ' ') + (name ? name->Value : "(no name)")
			+ "##" + std::to_string(entt::to_integral(entity));
		if (uiManager.Selectable(label.c_str(), entity == m_SelectedObject))
			m_SelectedObject = entity;

		for (entt::entity child : m_Scene.GetChildren(entity))
			DrawBranch(uiManager, child, depth + 1);
	}

	// Choose the parent of an entity (Chapter 53)
	void DrawParent(VizEngine::UIManager& uiManager, entt::entity entity)
	{
		std::vector<entt::entity> parents = { entt::null };
		std::vector<const char*> names = { "None" };
		int current = 0;

		// Everything with a place in the world, but not the entity itself and nothing below it
		auto candidates = m_Scene.GetRegistry().view<VizEngine::Name, VizEngine::Transform>();
		for (auto [candidate, name, transform] : candidates.each())
		{
			if (candidate == entity || m_Scene.IsBelow(candidate, entity)) continue;
			if (candidate == m_Scene.GetParent(entity))
				current = static_cast<int>(parents.size());
			parents.push_back(candidate);
			names.push_back(name.Value.c_str());
		}

		if (uiManager.Combo("Parent", &current, names.data(), static_cast<int>(names.size())))
			m_Scene.SetParent(entity, parents[current]);
	}

	// The inspector of the engine shows the components. What only the Sandbox knows is around it (Chapter 58)
	void DrawSelectedObject(VizEngine::UIManager& uiManager, entt::entity entity)
	{
		auto& registry = m_Scene.GetRegistry();
		const bool isCamera = entity == m_CameraEntity;

		uiManager.Text("Selected: %s", registry.get<VizEngine::Name>(entity).Value.c_str());

		// We always need a camera, so it cannot be switched off or deleted
		bool active = m_Scene.IsEnabled(entity);
		if (!isCamera && uiManager.Checkbox("Active", &active))
			m_Scene.SetEnabled(entity, active);

		if (registry.all_of<VizEngine::Transform>(entity))
			DrawParent(uiManager, entity);

		// Everything that is registered (Chapter 58)
		VizEngine::DrawInspector(uiManager, registry, entity);

		// The values of the material belong to an asset, not to a component
		if (auto* object = registry.try_get<VizEngine::MeshRenderer>(entity))
		{
			uiManager.Separator();
			uiManager.Text("Values of the material");
			DrawMaterialOwner(uiManager, entity, object->Surface);
			DrawPresets(uiManager, object->Surface);
			uiManager.ColorEdit4("Color", &object->Surface->BaseColor.x);
			uiManager.SliderFloat("Roughness", &object->Surface->Roughness, 0.05f, 1.0f);
			uiManager.SliderFloat("Metallic", &object->Surface->Metallic, 0.0f, 1.0f);
			uiManager.SliderFloat("AO", &object->Surface->AO, 0.0f, 1.0f);
			uiManager.DragFloat3("Emissive", &object->Surface->EmissiveFactor.x, 0.05f, 0.0f, 100.0f);

			// How the alpha is used, and the back of the surface (Chapter 42c)
			using AlphaMode = VizEngine::Material::AlphaMode;
			const char* const alphaModes[] = { "Opaque", "Mask", "Blend" };
			int alphaMode = static_cast<int>(object->Surface->Alpha);
			if (uiManager.Combo("Alpha Mode", &alphaMode, alphaModes, 3))
				object->Surface->Alpha = static_cast<AlphaMode>(alphaMode);
			if (object->Surface->Alpha == AlphaMode::Mask)
				uiManager.SliderFloat("Alpha Cutoff", &object->Surface->AlphaCutoff, 0.0f, 1.0f);
			uiManager.Checkbox("Double-Sided", &object->Surface->DoubleSided);
		}

		if (isCamera) return;

		uiManager.Separator();
		if (uiManager.Button("Duplicate"))
			DuplicateSelected();
		uiManager.SameLine();
		if (uiManager.Button("Delete Object"))
		{
			// Everything below the entity goes too, but we always need the camera (Chapter 53)
			if (m_Scene.IsBelow(m_CameraEntity, entity))
				m_Scene.SetParent(m_CameraEntity, entt::null);
			m_Scene.Remove(entity);
			m_SelectedObject = entt::null;
		}
	}

	// Copy the selected object, put the copy next to it and select it (Chapter 58)
	void DuplicateSelected()
	{
		auto& registry = m_Scene.GetRegistry();
		m_SelectedObject = m_Scene.Duplicate(m_SelectedObject);

		// "Cube 2" becomes "Cube 5", not "Cube 2 5"
		std::string& name = registry.get<VizEngine::Name>(m_SelectedObject).Value;
		name = name.substr(0, name.find_last_not_of("0123456789 ") + 1) + " " + std::to_string(m_NextObjectID++);

		if (auto* transform = registry.try_get<VizEngine::Transform>(m_SelectedObject))
			transform->Position.x += 2.5f;
	}

	void DrawLighting(VizEngine::UIManager& uiManager)
	{
		auto& registry = m_Scene.GetRegistry();

		// The renderer reads the lights from the scene every frame, so it is enough to change them here
		for (auto [entity, sun] : registry.view<VizEngine::DirectionalLight>().each())
		{
			uiManager.Text("Directional Light");
			uiManager.DragFloat3("Direction", &sun.Direction.x, 0.01f, -1.0f, 1.0f);
			bool sunChanged = uiManager.SliderFloat("Sun Intensity", &m_SunIntensity, 0.0f, 20.0f);
			sunChanged |= uiManager.ColorEdit3("Dir Color", &m_SunColor.x);
			if (sunChanged)
				sun.Diffuse = m_SunColor * m_SunIntensity;
			uiManager.Separator();
		}

		uiManager.Text("All main lights (%zu)", registry.view<MainLight>().size());
		bool lightsChanged = uiManager.SliderFloat("Intensity", &m_PBRLightIntensity, 0.0f, 100.0f);
		lightsChanged |= uiManager.ColorEdit3("Point Color", &m_PBRLightColor.x);
		if (lightsChanged)
		{
			for (auto [entity, light] : registry.view<VizEngine::PointLight, MainLight>().each())
				light.Diffuse = m_PBRLightColor * m_PBRLightIntensity;
		}
		uiManager.Separator();

		bool smallLightsChanged = uiManager.SliderInt("Small Lights", &m_SmallLightCount, 0, 1024);
		smallLightsChanged |= uiManager.SliderFloat("Small Light Range", &m_SmallLightRange, 0.5f, 10.0f);
		if (smallLightsChanged)
			UpdateSmallLights();
	}

	void DrawSceneControls(VizEngine::UIManager& uiManager)
	{
		auto& registry = m_Scene.GetRegistry();

		uiManager.Text("Background");
		uiManager.ColorEdit4("Clear Color", m_ClearColor);
		uiManager.Separator();

		uiManager.Text("Animation");
		uiManager.SliderFloat("Animation Speed", &m_AnimationSpeed, 0.0f, 5.0f);
		uiManager.Separator();

		uiManager.Text("Camera");
		if (auto* transform = registry.try_get<VizEngine::Transform>(m_CameraEntity))  // The camera is never deleted
			uiManager.DragFloat3("Camera Pos", &transform->Position.x, 0.1f);
		uiManager.Separator();

		uiManager.Text("Normal Mapping");
		if (uiManager.Checkbox("Enable Normal Maps", &m_EnableNormalMaps))
		{
			// The renderer draws what the materials say, so take their maps away and keep them here (Chapter 56b)
			for (auto [entity, object] : registry.view<VizEngine::MeshRenderer>().each())
			{
				if (!m_EnableNormalMaps && object.Surface->NormalTexture)
					m_HiddenNormalMaps[object.Surface] = std::move(object.Surface->NormalTexture);
			}
			if (m_EnableNormalMaps)
			{
				for (auto& [material, map] : m_HiddenNormalMaps)
				{
					// A reload can have brought a map already (Chapter 57)
					if (!material->NormalTexture)
						material->NormalTexture = map;
				}
				m_HiddenNormalMaps.clear();
			}
		}

		// No controls after the instanced object was deleted
		for (auto [entity, object, instances] : registry.view<VizEngine::MeshRenderer, VizEngine::Instances>().each())
		{
			uiManager.Separator();
			uiManager.Text("Instancing");
			bool show = m_Scene.IsEnabled(entity);
			if (uiManager.Checkbox("Show Instancing Demo", &show))
				m_Scene.SetEnabled(entity, show);
			uiManager.ColorEdit3("Instance Color", &object.Surface->BaseColor.x);
			if (show)
				uiManager.Text("%d cubes, drawn in 1 draw call", instances.Count);
		}
	}

	void DrawSkybox(VizEngine::UIManager& uiManager)
	{
		uiManager.Checkbox("Show Skybox", &m_ShowSkybox);

		if (m_SkyboxCubemap)
		{
			uiManager.Text("Cubemap: %dx%d per face", m_SkyboxCubemap->GetWidth(), m_SkyboxCubemap->GetHeight());
		}
		else
		{
			uiManager.Text("Cubemap: Not loaded");
		}
	}

	void DrawIBL(VizEngine::UIManager& uiManager)
	{
		uiManager.Checkbox("Use IBL", &m_UseIBL);
		uiManager.SliderFloat("IBL Intensity", &m_IBLIntensity, 0.0f, 2.0f);

		if (m_IrradianceMap && m_PrefilteredMap && m_BRDFLut)
		{
			uiManager.Text("Irradiance: 32x32 cubemap");
			uiManager.Text("Prefiltered: 512x512 cubemap (5 mips)");
			uiManager.Text("BRDF LUT: 512x512 RG texture");
		}
		else
		{
			uiManager.Text("IBL maps not generated!");
		}

		uiManager.Separator();
		uiManager.Text("Lower Hemisphere");
		uiManager.ColorEdit3("Ground Color", &m_LowerHemisphereColor.x);
		uiManager.SliderFloat("Ground Intensity", &m_LowerHemisphereIntensity, 0.0f, 1.0f);
	}

	void DrawToneMapping(VizEngine::UIManager& uiManager)
	{
		auto* postProcess = m_SceneRenderer->GetPostProcess();
		if (postProcess)
		{
			int toneMode = postProcess->GetToneMappingMode();
			float exposure = postProcess->GetExposure();
			float gamma = postProcess->GetGamma();
			float whitePoint = postProcess->GetWhitePoint();

			const char* toneMappingModes[] = {
				"Reinhard", "Reinhard Extended", "Exposure", "ACES Filmic", "Uncharted 2"
			};
			if (uiManager.Combo("Tone Mapping", &toneMode, toneMappingModes, 5))
				postProcess->SetToneMappingMode(toneMode);

			if (toneMode != 0)
			{
				if (uiManager.SliderFloat("Exposure", &exposure, 0.1f, 5.0f))
					postProcess->SetExposure(exposure);
				uiManager.Text("(%.2f f-stops)", std::log2(exposure));
			}

			if (toneMode == 1)
			{
				if (uiManager.SliderFloat("White Point", &whitePoint, 1.0f, 20.0f))
					postProcess->SetWhitePoint(whitePoint);
			}

			if (uiManager.SliderFloat("Gamma", &gamma, 1.8f, 2.6f))
				postProcess->SetGamma(gamma);
		}

		uiManager.Separator();

		if (m_SceneRenderer)
		{
			auto hdrFB = m_SceneRenderer->GetHDRFramebuffer();
			if (hdrFB)
			{
				uiManager.Text("HDR Buffer: %dx%d RGB16F", hdrFB->GetWidth(), hdrFB->GetHeight());
				uiManager.Text("Memory: ~%.2f MB",
					(hdrFB->GetWidth() * hdrFB->GetHeight() * 6) / (1024.0f * 1024.0f));
			}
		}
	}

	void DrawPostProcessing(VizEngine::UIManager& uiManager)
	{
		auto* postProcess = m_SceneRenderer->GetPostProcess();
		if (postProcess)
		{
			if (uiManager.CollapsingHeader("Bloom"))
			{
				bool enableBloom = postProcess->GetEnableBloom();
				float threshold = postProcess->GetBloomThreshold();
				float knee = postProcess->GetBloomKnee();
				float intensity = postProcess->GetBloomIntensity();
				int blurPasses = postProcess->GetBloomBlurPasses();

				if (uiManager.Checkbox("Enable Bloom", &enableBloom))
					postProcess->SetEnableBloom(enableBloom);
				if (uiManager.SliderFloat("Threshold", &threshold, 0.0f, 5.0f))
					postProcess->SetBloomThreshold(threshold);
				if (uiManager.SliderFloat("Knee", &knee, 0.0f, 1.0f))
					postProcess->SetBloomKnee(knee);
				if (uiManager.SliderFloat("Intensity", &intensity, 0.0f, 0.2f))
					postProcess->SetBloomIntensity(intensity);
				if (uiManager.SliderInt("Blur Passes", &blurPasses, 1, 10))
					postProcess->SetBloomBlurPasses(blurPasses);
			}

			if (uiManager.CollapsingHeader("Color Grading"))
			{
				bool enableCG = postProcess->GetEnableColorGrading();
				float lutContrib = postProcess->GetLUTContribution();
				float saturation = postProcess->GetSaturation();
				float contrast = postProcess->GetContrast();
				float brightness = postProcess->GetBrightness();

				if (uiManager.Checkbox("Enable Color Grading", &enableCG))
					postProcess->SetEnableColorGrading(enableCG);
				if (uiManager.SliderFloat("LUT Contribution", &lutContrib, 0.0f, 1.0f))
					postProcess->SetLUTContribution(lutContrib);
				uiManager.Separator();
				uiManager.Text("Parametric Controls");
				if (uiManager.SliderFloat("Saturation", &saturation, 0.0f, 2.0f))
					postProcess->SetSaturation(saturation);
				if (uiManager.SliderFloat("Contrast", &contrast, 0.5f, 2.0f))
					postProcess->SetContrast(contrast);
				if (uiManager.SliderFloat("Brightness", &brightness, -0.5f, 0.5f))
					postProcess->SetBrightness(brightness);
			}
		}
	}

	void DrawDepthPrepass(VizEngine::UIManager& uiManager)
	{
		bool enablePrepass = m_SceneRenderer->GetEnableDepthPrepass();
		if (uiManager.Checkbox("Enable Depth Prepass", &enablePrepass))
			m_SceneRenderer->SetEnableDepthPrepass(enablePrepass);

		const auto path = m_SceneRenderer->GetRenderPathType();
		if (path == VizEngine::RenderPathType::ForwardPlus)
			uiManager.Text("Always on: Forward+ needs it");
		else if (path == VizEngine::RenderPathType::Deferred)
			uiManager.Text("Not used: Deferred has a G-buffer");
		else if (m_SceneRenderer->GetEnableSSAO() || (m_SceneRenderer->GetEnableSSR() && m_UseIBL))
			uiManager.Text("On: SSAO or SSR needs it");
	}

	void DrawSSAO(VizEngine::UIManager& uiManager)
	{
		auto* ssao = m_SceneRenderer->GetSSAO();

		bool enableSSAO = m_SceneRenderer->GetEnableSSAO();
		if (uiManager.Checkbox("Enable SSAO", &enableSSAO))
			m_SceneRenderer->SetEnableSSAO(enableSSAO);

		float radius = ssao->GetRadius();
		float bias = ssao->GetBias();
		float power = ssao->GetPower();
		int samples = ssao->GetSampleCount();
		bool blur = ssao->GetEnableBlur();

		if (uiManager.SliderFloat("Radius", &radius, 0.1f, 5.0f))
			ssao->SetRadius(radius);
		if (uiManager.SliderFloat("Bias", &bias, 0.0f, 0.2f))
			ssao->SetBias(bias);
		if (uiManager.SliderFloat("Power", &power, 0.5f, 4.0f))
			ssao->SetPower(power);
		if (uiManager.SliderInt("Samples", &samples, 1, VizEngine::SSAOEffect::MaxSamples))
			ssao->SetSampleCount(samples);
		if (uiManager.Checkbox("Blur", &blur))
			ssao->SetEnableBlur(blur);
	}

	void DrawSSR(VizEngine::UIManager& uiManager)
	{
		auto* ssr = m_SceneRenderer->GetSSR();

		bool enableSSR = m_SceneRenderer->GetEnableSSR();
		if (uiManager.Checkbox("Enable SSR", &enableSSR))
			m_SceneRenderer->SetEnableSSR(enableSSR);
		if (!m_UseIBL)
			uiManager.Text("Off: SSR replaces a part of the IBL");

		int steps = ssr->GetStepCount();
		float maxDistance = ssr->GetMaxDistance();
		float thickness = ssr->GetThickness();

		if (uiManager.SliderInt("Steps", &steps, 8, 256))
			ssr->SetStepCount(steps);
		if (uiManager.SliderFloat("Max Distance", &maxDistance, 1.0f, 50.0f))
			ssr->SetMaxDistance(maxDistance);
		if (uiManager.SliderFloat("Thickness", &thickness, 0.01f, 2.0f))
			ssr->SetThickness(thickness);
	}

	// The settings that the engine saves (Chapter 55b). The other sections are for experiments
	void DrawQuality(VizEngine::UIManager& uiManager)
	{
		auto& engine = VizEngine::Engine::Get();
		VizEngine::GraphicsSettings& graphics = engine.GetGraphicsSettings();
		bool changed = false;

		const char* const paths[] = { "Forward", "Forward+", "Deferred" };
		int path = static_cast<int>(graphics.Path);
		if (uiManager.Combo("Path", &path, paths, 3))
		{
			graphics.Path = static_cast<VizEngine::RenderPathType>(path);
			changed = true;
		}

		const char* const levels[] = { "Low", "Medium", "High", "Custom" };
		int level = static_cast<int>(graphics.Level);
		if (uiManager.Combo("Level", &level, levels, 4))
		{
			graphics.SetLevel(static_cast<VizEngine::QualityLevel>(level));
			changed = true;
		}

		// Whoever changes a single value leaves the level
		bool custom = uiManager.Checkbox("SSAO", &graphics.SSAO);
		custom |= uiManager.SliderInt("SSAO Samples", &graphics.SSAOSamples, 1, VizEngine::SSAOEffect::MaxSamples);
		custom |= uiManager.Checkbox("SSR", &graphics.SSR);
		custom |= uiManager.SliderInt("SSR Steps", &graphics.SSRSteps, 8, 256);
		custom |= uiManager.Checkbox("Bloom", &graphics.Bloom);

		const char* const sizes[] = { "1024", "2048", "4096" };
		int size = graphics.ShadowMapSize <= 1024 ? 0 : graphics.ShadowMapSize <= 2048 ? 1 : 2;
		if (uiManager.Combo("Shadow Map", &size, sizes, 3))
		{
			graphics.ShadowMapSize = 1024 << size;
			custom = true;
		}
		if (custom)
			graphics.Level = VizEngine::QualityLevel::Custom;

		bool vsync = engine.GetSettings().Window.VSync;
		if (uiManager.Checkbox("VSync", &vsync))
			engine.SetVSync(vsync);

		if (uiManager.Button("Reset"))
		{
			engine.ResetSettings();
			changed = true;
		}

		if (changed || custom)
			m_SceneRenderer->ApplyGraphics(graphics);
		else if (!m_SceneRenderer->UsesGraphics(graphics))
			uiManager.Text("Another section has changed the picture");
	}

	// Two render paths in one picture (Chapter 50)
	void DrawComparison(VizEngine::UIManager& uiManager)
	{
		bool compare = m_SceneRenderer->GetEnableComparison();
		if (uiManager.Checkbox("Compare", &compare))
			m_SceneRenderer->SetEnableComparison(compare);
		if (!compare) return;

		float seam = m_SceneRenderer->GetSeam();
		if (uiManager.SliderFloat("Seam", &seam, 0.0f, 1.0f))
			m_SceneRenderer->SetSeam(seam);

		uiManager.Text("Side B, right of the seam:");
		const char* const paths[] = { "Forward", "Forward+", "Deferred" };
		int comparePath = static_cast<int>(m_SceneRenderer->GetComparePathType());
		if (uiManager.Combo("Path B", &comparePath, paths, 3))
			m_SceneRenderer->SetComparePath(static_cast<VizEngine::RenderPathType>(comparePath));

		bool compareSSAO = m_SceneRenderer->GetCompareSSAO();
		if (uiManager.Checkbox("SSAO B", &compareSSAO))
			m_SceneRenderer->SetCompareSSAO(compareSSAO);

		bool compareSSR = m_SceneRenderer->GetCompareSSR();
		if (uiManager.Checkbox("SSR B", &compareSSR))
			m_SceneRenderer->SetCompareSSR(compareSSR);
	}

	// Where a material comes from, and who shares it (Chapter 56b)
	void DrawMaterialOwner(VizEngine::UIManager& uiManager, entt::entity entity, std::shared_ptr<VizEngine::Material>& surface)
	{
		int users = 0;
		for (auto [other, object] : m_Scene.GetRegistry().view<VizEngine::MeshRenderer>().each())
			users += object.Surface == surface;

		std::string id = VizEngine::Assets::FindID(surface);
		uiManager.Text("Objects with this material: %d", users);

		// A copy or a file would lose its normal map now
		if (!m_EnableNormalMaps) return;

		if (uiManager.Button("Make Unique"))
			surface = std::make_shared<VizEngine::Material>(*surface);

		// We do not write into glTF files
		if (id.find('#') != std::string::npos) return;
		uiManager.SameLine();
		if (uiManager.Button("Save"))
			VizEngine::Assets::SaveMaterial(surface, id.empty() ? FindFreeName(entity) : id);
	}

	// "assets/materials/Cube_1.material" for "Cube 1", with another number if the file exists (Chapter 56b)
	std::string FindFreeName(entt::entity entity)
	{
		std::string name = m_Scene.GetRegistry().get<VizEngine::Name>(entity).Value;
		for (char& c : name)
		{
			if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';  // Not every character can be in a file name
		}

		std::string path = "assets/materials/" + name + ".material";
		for (int i = 2; std::filesystem::exists(VizEngine::Paths::Resolve(path)); i++)
			path = "assets/materials/" + name + "_" + std::to_string(i) + ".material";
		return path;
	}

	// Gives an object a new material with the values of a preset (Chapter 42)
	void DrawPresets(VizEngine::UIManager& uiManager, std::shared_ptr<VizEngine::Material>& surface)
	{
		const char* const presets[] = { "Choose...", "Gold", "Chrome", "Copper", "Plastic" };
		int choice = 0;
		if (!uiManager.Combo("Preset", &choice, presets, 5) || choice == 0) return;

		std::shared_ptr<VizEngine::PBRMaterial> preset;
		if (choice == 1) preset = VizEngine::MaterialFactory::CreateGold();
		if (choice == 2) preset = VizEngine::MaterialFactory::CreateChrome();
		if (choice == 3) preset = VizEngine::MaterialFactory::CreateCopper();
		if (choice == 4) preset = VizEngine::MaterialFactory::CreatePlastic();
		if (!preset) return;

		// A new material: the old one has maps, and other objects may use it (Chapter 56b)
		surface = std::make_shared<VizEngine::Material>(glm::vec4(preset->GetAlbedo(), 1.0f), preset->GetMetallic(), preset->GetRoughness());
	}

	void OnEvent(VizEngine::Event& e) override
	{
		VizEngine::EventDispatcher dispatcher(e);

		// Handle window resize. The camera asks for the size every frame
		dispatcher.Dispatch<VizEngine::WindowResizeEvent>(
			[this](VizEngine::WindowResizeEvent& event) {
				m_WindowWidth = event.GetWidth();
				m_WindowHeight = event.GetHeight();

				if (m_WindowWidth > 0 && m_WindowHeight > 0)
				{
					// Delegate resize to SceneRenderer
					if (m_SceneRenderer)
						m_SceneRenderer->OnResize(m_WindowWidth, m_WindowHeight);
				}
				return false;  // Don't consume, allow propagation
			}
		);

		// Hotkeys
		dispatcher.Dispatch<VizEngine::KeyPressedEvent>(
			[this](VizEngine::KeyPressedEvent& event) {
				if (event.GetKeyCode() == VizEngine::KeyCode::F1 && !event.IsRepeat())
				{
					m_ShowEngineStats = !m_ShowEngineStats;
					VP_INFO("Engine Stats: {}", m_ShowEngineStats ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F2 toggles the comparison of two render paths
				if (event.GetKeyCode() == VizEngine::KeyCode::F2 && !event.IsRepeat() && m_SceneRenderer)
				{
					m_SceneRenderer->SetEnableComparison(!m_SceneRenderer->GetEnableComparison());
					VP_INFO("Comparison: {}", m_SceneRenderer->GetEnableComparison() ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F3 toggles the debug views
				if (event.GetKeyCode() == VizEngine::KeyCode::F3 && !event.IsRepeat())
				{
					m_ShowDebugViews = !m_ShowDebugViews;
					VP_INFO("Debug Views: {}", m_ShowDebugViews ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F4 toggles Skybox
				if (event.GetKeyCode() == VizEngine::KeyCode::F4 && !event.IsRepeat())
				{
					m_ShowSkybox = !m_ShowSkybox;
					VP_INFO("Skybox: {}", m_ShowSkybox ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F5 toggles Stencil Outlines
				if (event.GetKeyCode() == VizEngine::KeyCode::F5 && !event.IsRepeat())
				{
					m_EnableOutlines = !m_EnableOutlines;
					VP_INFO("Stencil Outlines: {}", m_EnableOutlines ? "ON" : "OFF");
					return true;  // Consumed
				}
				return false;
			}
		);
	}

	void OnDestroy() override
	{
		// RAII handles cleanup
	}

private:
	// What the components of the Sandbox are called and what is in them (Chapter 58).
	// The engine shows, copies and saves them with this
	static void RegisterComponents()
	{
		using VizEngine::ComponentRegistry;
		ComponentRegistry::Register<Spin>("Spin")
			.Field("Speed", &Spin::Speed, { 0.0f, 5.0f });
		ComponentRegistry::Register<Hover>("Hover")
			.Field("Height", &Hover::Height, { 0.0f, 2.0f })
			.Field("Speed", &Hover::Speed, { 0.0f, 5.0f })
			.Hidden("Time", &Hover::Time)
			.Hidden("Offset", &Hover::Offset);  // Is already in the Transform, so both belong together
		ComponentRegistry::Register<Blink>("Blink")
			.Field("Interval", &Blink::Interval, { 0.5f, 5.0f })  // Faster flashing can be harmful
			.Hidden("Time", &Blink::Time);
		ComponentRegistry::Register<MainLight>("MainLight");
		ComponentRegistry::Register<SmallLight>("SmallLight").NotInInspector();  // The slider in Lighting counts them
	}

	// Put the object back to the height it has without Hover (Chapter 58).
	// EnTT calls this, also when the whole entity goes. Its Transform can be gone first
	static void OnHoverRemoved(entt::registry& registry, entt::entity entity)
	{
		if (auto* transform = registry.try_get<VizEngine::Transform>(entity))
			transform->Position.y -= registry.get<Hover>(entity).Offset;
	}

	// =========================================================================
	// Systems (Chapter 51)
	// =========================================================================
	// Moves the camera with keys and mouse (Chapter 53)
	void UpdateCamera(float deltaTime)
	{
		auto& registry = m_Scene.GetRegistry();
		// The inspector can remove its components (Chapter 58)
		if (!registry.valid(m_CameraEntity) || !registry.all_of<VizEngine::Transform, VizEngine::CameraLens>(m_CameraEntity)) return;

		auto& transform = registry.get<VizEngine::Transform>(m_CameraEntity);
		auto& lens = registry.get<VizEngine::CameraLens>(m_CameraEntity);

		// Input is polled, so ask whether ImGui uses it (Chapter 26)
		auto& uiManager = VizEngine::Engine::Get().GetUIManager();

		float speed = m_MoveSpeed * deltaTime;
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::LeftShift))
			speed *= m_SprintMultiplier;
		if (uiManager.WantsKeyboard())
			speed = 0.0f;  // The keys belong to a panel

		// The camera looks along its Z axis, and its right side is -X (Chapter 53).
		// Relative to the parent, like everything in a Transform
		const glm::mat4 local = VizEngine::Transform(glm::vec3(0.0f), transform.Rotation).GetModelMatrix();
		const glm::vec3 forward(local[2]);
		const glm::vec3 right(-local[0]);
		const glm::vec3 up(local[1]);

		// WASD movement
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::W)) transform.Position += forward * speed;
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::S)) transform.Position -= forward * speed;
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::A)) transform.Position -= right * speed;
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::D)) transform.Position += right * speed;
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::E)) transform.Position += up * speed;
		if (VizEngine::Input::IsKeyHeld(VizEngine::KeyCode::Q)) transform.Position -= up * speed;

		// Mouse look (hold right mouse button)
		if (!uiManager.WantsMouse() && VizEngine::Input::IsMouseButtonHeld(VizEngine::MouseCode::Right))
		{
			glm::vec2 delta = VizEngine::Input::GetMouseDelta();
			transform.Rotation.y -= delta.x * m_LookSensitivity;
			transform.Rotation.x += delta.y * m_LookSensitivity;  // Positive turns the camera down
			transform.Rotation.x = glm::clamp(transform.Rotation.x, -1.5f, 1.5f);
		}

		// Scroll zoom
		float scroll = uiManager.WantsMouse() ? 0.0f : VizEngine::Input::GetScrollDelta();
		if (scroll != 0.0f)
			lens.FOV = glm::clamp(lens.FOV - scroll * 2.0f, 10.0f, 90.0f);
	}

	// The others visit the entities that have all the components in their view, in no special order.
	// They only ask for a Transform, so they also move lights and cameras (Chapter 52)
	void UpdateSpin(float deltaTime)
	{
		for (auto [entity, transform, spin] : m_Scene.GetRegistry().view<VizEngine::Transform, Spin>().each())
			transform.Rotation.y += spin.Speed * deltaTime;
	}

	void UpdateHover(float deltaTime)
	{
		for (auto [entity, transform, hover] : m_Scene.GetRegistry().view<VizEngine::Transform, Hover>().each())
		{
			hover.Time += hover.Speed * deltaTime;

			// From 0 up to Height and back, never below the start
			const float offset = hover.Height * (0.5f - 0.5f * std::cos(hover.Time));

			// Add only the change, so that the panel can still move the object
			transform.Position.y += offset - hover.Offset;
			hover.Offset = offset;
		}
	}

	void UpdateBlink(float deltaTime)
	{
		for (auto [entity, blink] : m_Scene.GetRegistry().view<Blink>().each())
		{
			blink.Time += deltaTime;
			if (blink.Time < blink.Interval) continue;

			blink.Time = 0.0f;
			m_Scene.SetEnabled(entity, !m_Scene.IsEnabled(entity));
		}
	}

	// =========================================================================
	// Helpers
	// =========================================================================
	// For the camera. 0 / 0 while the window is minimized, which Scene::GetCamera() accepts
	float GetAspectRatio() const
	{
		return static_cast<float>(m_WindowWidth) / static_cast<float>(m_WindowHeight);
	}

	// One of the material files of the project (Chapter 56b)
	static std::shared_ptr<VizEngine::Material> GetMaterial(const std::string& name)
	{
		return VizEngine::Assets::GetMaterial("assets/materials/" + name + ".material");
	}

	// A small color grading LUT: dark colors turn toward teal, bright colors toward orange
	static std::unique_ptr<VizEngine::Texture3D> CreateTealOrangeLUT()
	{
		const int size = 16;
		const glm::vec3 shadowTint(0.50f, 1.05f, 1.25f);
		const glm::vec3 lightTint(1.20f, 1.00f, 0.75f);

		std::vector<float> data;
		data.reserve(size * size * size * 3);

		// Same order as CreateNeutralLUT(): red changes fastest, then green, then blue
		for (int b = 0; b < size; ++b)
		{
			for (int g = 0; g < size; ++g)
			{
				for (int r = 0; r < size; ++r)
				{
					glm::vec3 color = glm::vec3(r, g, b) / static_cast<float>(size - 1);
					float luminance = glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));

					// sqrt: the LUT works on linear colors, where most of the picture is below 0.3
					color *= glm::mix(shadowTint, lightTint, std::sqrt(luminance));
					color = glm::clamp(color, 0.0f, 1.0f);

					data.push_back(color.r);
					data.push_back(color.g);
					data.push_back(color.b);
				}
			}
		}

		return std::make_unique<VizEngine::Texture3D>(size, size, size, data.data());
	}

	// Chapter 46: many small lights spread over the ground in a spiral
	void UpdateSmallLights()
	{
		auto& registry = m_Scene.GetRegistry();

		// Create or destroy only the difference: each reuse of an entity takes one of its 4095 versions
		auto smallLights = registry.view<SmallLight>();
		const auto wanted = static_cast<size_t>(m_SmallLightCount);
		while (smallLights.size() > wanted)
			registry.destroy(smallLights.front());
		while (smallLights.size() < wanted)
		{
			// Without a Name, so that they do not fill the object list
			const entt::entity entity = registry.create();
			registry.emplace<SmallLight>(entity);
			registry.emplace<VizEngine::Transform>(entity);
			registry.emplace<VizEngine::PointLight>(entity);
		}

		int i = 0;
		for (auto [entity, transform, light] : registry.view<VizEngine::Transform, VizEngine::PointLight, SmallLight>().each())
		{
			const float t = (i + 0.5f) / static_cast<float>(m_SmallLightCount);
			const float angle = i * 2.39996f;  // Golden angle: even spacing
			const float radius = 12.0f * std::sqrt(t);

			transform.Position = glm::vec3(radius * std::cos(angle), -0.5f, radius * std::sin(angle));
			light.Diffuse = 2.0f * (0.5f + 0.5f * glm::cos(glm::vec3(0.0f, 2.1f, 4.2f) + i * 1.7f));
			light.Range = m_SmallLightRange;
			++i;
		}
	}

	// Chapter 42c: one model with both kinds of alpha. The leaves are cut out, the glass is blended
	void CreateVase()
	{
		auto model = VizEngine::Assets::GetModel("assets/gltf-samples/Models/GlassVaseFlowers/glTF-Binary/GlassVaseFlowers.glb");
		if (!model)
		{
			VP_ERROR("Failed to load Glass Vase model!");
			return;
		}

		// The parts keep their place below one entity, so this moves all of them (Chapter 53)
		auto& registry = m_Scene.GetRegistry();
		const entt::entity vase = m_Scene.Add(*model, "Flower Vase");
		auto& transform = registry.get<VizEngine::Transform>(vase);
		transform.Position = glm::vec3(4.2f, -1.0f, -5.5f);
		transform.Scale = glm::vec3(16.0f);

		// The file has a second vase, whose glass needs light transmission. Our shaders cannot do that
		for (entt::entity part : m_Scene.GetChildren(vase))
		{
			const std::string& name = registry.get<VizEngine::Name>(part).Value;
			if (name == "Flowers2" || name == "GlassTransmission")
				m_Scene.Remove(part);
		}
	}

	// Chapter 52: a sphere that glows, lights its surroundings and hovers, all on one entity
	void CreateLamp()
	{
		auto& registry = m_Scene.GetRegistry();
		const glm::vec3 color(1.0f, 0.3f, 0.05f);

		const entt::entity lamp = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/sphere"), "Lamp");
		auto& transform = registry.get<VizEngine::Transform>(lamp);
		transform.Position = glm::vec3(0.0f, 0.0f, -1.7f);  // Relative to the pivot
		transform.Scale = glm::vec3(0.2f);

		// The light sits inside the sphere, where it cannot light the surface. Emission does that,
		// but weaker than the light, or the sphere would look white
		registry.get<VizEngine::MeshRenderer>(lamp).Surface = GetMaterial("lamp");

		auto& light = registry.emplace<VizEngine::PointLight>(lamp);
		light.Diffuse = color * 20.0f;
		light.Range = 8.0f;

		registry.emplace<Hover>(lamp).Height = 1.5f;

		// Nobody sees the pivot. It turns inside the sphere, and carries the lamp around it (Chapter 53)
		const entt::entity pivot = m_Scene.Create("Lamp Pivot");
		registry.emplace<VizEngine::Transform>(pivot).Position = glm::vec3(-1.5f, -0.6f, -4.0f);
		registry.emplace<Spin>(pivot).Speed = 0.8f;
		m_Scene.SetParent(lamp, pivot, false);
	}

	// Create a grid of instanced cubes
	void SetupInstancingDemo()
	{
		// Create a dedicated cube mesh for instancing (separate VAO from scene cubes)
		auto mesh = std::shared_ptr<VizEngine::Mesh>(VizEngine::Mesh::CreateCube().release());

		// Generate a grid of instance transforms
		const int gridSize = 10;
		const int instanceCount = gridSize * gridSize;
		std::vector<glm::mat4> instanceMatrices(instanceCount);

		float spacing = 3.0f;
		float offset = (gridSize - 1) * spacing * 0.5f;

		int index = 0;
		for (int z = 0; z < gridSize; z++)
		{
			for (int x = 0; x < gridSize; x++)
			{
				glm::mat4 model = glm::mat4(1.0f);
				model = glm::translate(model, glm::vec3(
					x * spacing - offset,
					5.0f,   // Elevated above scene
					z * spacing - offset
				));
				instanceMatrices[index++] = model;
			}
		}

		// Create instance VBO with transform data
		auto matrices = std::make_shared<VizEngine::VertexBuffer>(
			instanceMatrices.data(),
			static_cast<unsigned int>(instanceCount * sizeof(glm::mat4))
		);

		// Setup instance attributes on the dedicated cube mesh's VAO
		// mat4 = 4 x vec4 (locations 6, 7, 8, 9)
		VizEngine::VertexBufferLayout instanceLayout;
		instanceLayout.Push<float>(4);  // Column 0 (location 6)
		instanceLayout.Push<float>(4);  // Column 1 (location 7)
		instanceLayout.Push<float>(4);  // Column 2 (location 8)
		instanceLayout.Push<float>(4);  // Column 3 (location 9)

		mesh->GetVertexArray().LinkInstanceBuffer(*matrices, instanceLayout, 6);

		// Add instanced mesh to the scene so it renders through the main pipeline
		// The entity is the only owner of mesh and buffer, so both go when it is deleted (Chapter 52)
		auto& registry = m_Scene.GetRegistry();
		const entt::entity entity = m_Scene.Create("Instanced Cubes");
		registry.emplace<VizEngine::Instances>(entity, instanceCount, matrices);
		auto& object = registry.emplace<VizEngine::MeshRenderer>(entity, mesh);
		object.Surface->BaseColor = glm::vec4(0.4f, 0.7f, 0.9f, 1.0f);  // Light blue
		m_Scene.SetEnabled(entity, false);

		VP_INFO("Instancing demo ready: {} instances ({}x{} grid)", instanceCount, gridSize, gridSize);
	}

	// Scene Renderer (Chapter 43)
	std::unique_ptr<VizEngine::SceneRenderer> m_SceneRenderer;

	// Scene
	VizEngine::Scene m_Scene;
	entt::entity m_CameraEntity = entt::null;  // Chapter 52

	// Point lights (Chapter 37): Diffuse = color * intensity
	float m_PBRLightIntensity = 3.0f;
	int m_SmallLightCount = 0;         // Chapter 46: stress test for Forward+
	float m_SmallLightRange = 2.5f;
	glm::vec3 m_PBRLightColor = glm::vec3(1.0f);

	// Directional light: Diffuse = color * intensity
	glm::vec3 m_SunColor = glm::vec3(1.0f, 1.0f, 0.94f);
	float m_SunIntensity = 4.0f;

	// Assets
	std::shared_ptr<VizEngine::Shader> m_DefaultLitShader;

	// Shadow map, normals, occlusion and other textures (Chapter 50)
	bool m_ShowDebugViews = false;

	// Skybox
	std::shared_ptr<VizEngine::Texture> m_SkyboxCubemap;
	std::unique_ptr<VizEngine::Skybox> m_Skybox;
	bool m_ShowSkybox = true;

	// IBL maps (Chapter 38)
	std::shared_ptr<VizEngine::Texture> m_IrradianceMap;
	std::shared_ptr<VizEngine::Texture> m_PrefilteredMap;
	std::shared_ptr<VizEngine::Texture> m_BRDFLut;
	bool m_UseIBL = true;
	float m_IBLIntensity = 0.3f;  // Balance between direct and ambient lighting

	// Lower hemisphere fallback
	glm::vec3 m_LowerHemisphereColor = glm::vec3(0.15f, 0.15f, 0.2f);  // Slightly blue-ish ground
	float m_LowerHemisphereIntensity = 0.5f;

	// Material System (Chapter 42)
	std::shared_ptr<VizEngine::PBRMaterial> m_PBRMaterial;

	// Stencil outlines
	bool m_EnableOutlines = true;
	glm::vec4 m_OutlineColor = glm::vec4(1.0f, 0.6f, 0.0f, 1.0f);  // Orange
	float m_OutlineScale = 1.05f;

	// Normal mapping
	bool m_EnableNormalMaps = true;
	std::map<std::shared_ptr<VizEngine::Material>, std::shared_ptr<VizEngine::Texture>> m_HiddenNormalMaps;

	// Chapter 35: Instancing
	std::shared_ptr<VizEngine::Shader> m_InstancedShader;

	// Runtime state
	float m_ClearColor[4] = { 0.1f, 0.1f, 0.15f, 1.0f };
	float m_AnimationSpeed = 1.0f;  // Factor for the time of all systems
	entt::entity m_SelectedObject = entt::null;
	int m_NextObjectID = 1;  // Numbers new objects, so every name in the list stays unique

	// Engine stats
	bool m_ShowEngineStats = true;
	float m_FpsUpdateTimer = 0.0f;
	int m_FpsFrameCount = 0;
	float m_CurrentFPS = 0.0f;
	int m_WindowWidth = 1280;
	int m_WindowHeight = 720;

	// Camera controller settings
	float m_MoveSpeed = 5.0f;
	float m_SprintMultiplier = 2.5f;
	float m_LookSensitivity = 0.003f;
};

std::unique_ptr<VizEngine::Application> VizEngine::CreateApplication(VizEngine::EngineConfig& config)
{
	config.Title = "Sandbox - VizPsyche";
	config.Width = 1280;
	config.Height = 720;
	return std::make_unique<Sandbox>();
}

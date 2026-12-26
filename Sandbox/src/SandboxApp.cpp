// Sandbox/src/SandboxApp.cpp

#include <VizEngine.h>
#include <VizEngine/OpenGL/Commons.h>
#include <VizEngine/OpenGL/Texture3D.h>
#include <VizEngine/OpenGL/GPUTimer.h>
#include <VizEngine/Renderer/SceneRenderer.h>
#include <VizEngine/Renderer/DebugLinePass.h>
#include <VizEngine/Renderer/PostProcessPipeline.h>
#include <VizEngine/Renderer/LightManager.h>
#include <VizEngine/Renderer/ShadowPass.h>
#include <VizEngine/Renderer/DepthNormalPrepass.h>
#include <VizEngine/Renderer/SSAOEffect.h>
#include <VizEngine/Renderer/SSREffect.h>
#include <VizEngine/Renderer/RenderPath.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <thread>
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

// One of the many cubes of the grid (Chapter 62)
struct GridCube {};

// Switches an object off and on again (Chapter 58)
struct Blink
{
	float Interval = 1.0f;  // Seconds
	float Time = 0.0f;      // Since the last change
};

// Turns an object around its vertical axis, so that it looks at another entity (Chapter 59)
struct LookAt
{
	entt::entity Target = entt::null;
	float Front = 0.0f;  // Where its face is, in degrees. 0: along +Z, as the camera
};

// Falls, and bounces off the ground (Chapter 63b)
struct Bounce
{
	bool InFixedSteps = true;  // False: once per frame, to compare
	float Velocity = 0.0f;     // Upwards, in meters per second
};

static const char* const SceneFile = "assets/scenes/sandbox.scene";
static const char* const DuckFile = "assets/gltf-samples/Models/Duck/glTF-Binary/Duck.glb";

class Sandbox : public VizEngine::Application
{
public:
	void OnCreate() override
	{
		// =========================================================================
		// Scene
		// =========================================================================
		RegisterComponents();
		m_Scene.GetRegistry().on_destroy<Hover>().connect<&Sandbox::OnHoverRemoved>();

		// Everything else that is in the scene is in this file (Chapter 59)
		VizEngine::LoadScene(VizEngine::Paths::Resolve(SceneFile), m_Scene);
		CreateGenerated();
		if (const auto roots = m_Scene.GetRoots(); !roots.empty())
			m_SelectedObject = roots.front();

		// =========================================================================
		// Load Assets
		// =========================================================================
		m_DefaultLitShader = std::make_shared<VizEngine::Shader>("resources/shaders/defaultlit.shader");
		m_InstancedShader = std::make_shared<VizEngine::Shader>("resources/shaders/instanced.shader");

		// =========================================================================
		// Material System Setup (Chapter 42)
		// =========================================================================
		m_PBRMaterial = std::make_shared<VizEngine::PBRMaterial>(m_DefaultLitShader, "Scene PBR Material");

		// =========================================================================
		// Create Scene Renderer (Chapter 43)
		// =========================================================================
		m_SceneRenderer = std::make_unique<VizEngine::SceneRenderer>(m_WindowWidth, m_WindowHeight);

		// Wire up external resources
		m_SceneRenderer->SetPBRMaterial(m_PBRMaterial);

		// Outline settings
		auto outlineShader = std::make_shared<VizEngine::Shader>("resources/shaders/outline.shader");
		m_SceneRenderer->SetOutlineShader(outlineShader);
		m_SceneRenderer->SetEnableOutlines(m_EnableOutlines);
		m_SceneRenderer->SetOutlineColor(m_OutlineColor);
		m_SceneRenderer->SetOutlineScale(m_OutlineScale);
		m_SceneRenderer->SetSelectedObject(m_SelectedObject);
		m_SceneRenderer->SetInstancedShader(m_InstancedShader);
		m_SceneRenderer->SetCPUTimer(&VizEngine::Engine::Get().GetCPUTimer());  // Chapter 62

		// Color grading LUT (Chapter 41)
		if (auto* postProcess = m_SceneRenderer->GetPostProcess())
			postProcess->SetColorGradingLUT(CreateTealOrangeLUT());

		// Render path and quality level, as the user left them (Chapter 55b)
		m_SceneRenderer->ApplyGraphics(VizEngine::Engine::Get().GetGraphicsSettings());

		VP_INFO("Scene Renderer initialized: {}", m_SceneRenderer->GetRenderPathName());
	}

	// The simulation. In one frame, this can run never or several times (Chapter 63b)
	void OnFixedUpdate(float step) override
	{
		m_Scene.BeginStep();
		UpdateBounce(step, true);
		m_Scene.EndStep();
	}

	void OnUpdate(float deltaTime) override
	{
		// For the experiment in the section Time (Chapter 63b)
		if (m_SlowFrames > 0)
			std::this_thread::sleep_for(std::chrono::milliseconds(m_SlowFrames));

		// =========================================================================
		// Engine Stats
		// =========================================================================
		m_FpsFrameCount++;
		m_FpsUpdateTimer += VizEngine::Engine::Get().GetDeltaTime();  // Measured, so a pause does not stop it (Chapter 63)
		if (m_FpsUpdateTimer >= 0.5f)  // Average of 0.5 seconds
		{
			m_CurrentFPS = m_FpsFrameCount / m_FpsUpdateTimer;
			m_FpsFrameCount = 0;
			m_FpsUpdateTimer = 0.0f;
		}

		// =========================================================================
		// Systems (Chapters 51, 53)
		// =========================================================================
		// deltaTime is game time. The camera must also fly in a pause, so it asks for another one (Chapter 63)
		const auto& clock = VizEngine::Engine::Get().GetClock();

		// The order matters: who changes a Transform comes before who reads the result
		UpdateCamera(clock.GetUnscaledDelta());        // Input
		UpdateSpin(deltaTime);                         // Animation
		UpdateHover(deltaTime);
		UpdateBlink(deltaTime);
		UpdateBounce(deltaTime, false);                // Chapter 63b
		UpdateLookAt();                                // Chapter 59
		VizEngine::SkyAtmosphere::AdvanceTime(m_Scene, deltaTime);  // Chapter 58d
		if (m_EnableNormalMaps)                        // Changed prefabs. They wait while their materials have no maps (Chapter 60b)
			VizEngine::UpdatePrefabs(m_Scene);
		// Results, for the camera, the lights and all passes. Between the last two fixed steps (Chapter 63b)
		m_Scene.UpdateWorldTransforms(m_SmoothMotion ? clock.GetStepFraction() : 1.0f);
		VizEngine::DrawEntityShapes(m_Scene, m_ShowShapes ? m_SelectedObject : entt::null, m_ShowAllShapes,
			GetAspectRatio(), m_SceneRenderer.get());  // Chapter 61

		// =========================================================================
		// Sync settings to SceneRenderer (in case ImGui changed them)
		// =========================================================================
		if (m_SceneRenderer)
		{
			m_SceneRenderer->SetTime(clock.GetTime());  // Chapter 63
			m_SceneRenderer->SetUseIBL(m_UseIBL);
			m_SceneRenderer->SetShowSkybox(m_ShowSkybox);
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
			VizEngine::Camera camera = m_Scene.GetCamera(m_Scene.GetActiveCamera(), GetAspectRatio());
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
		section("Scene", &Sandbox::DrawScene);
		section("Time", &Sandbox::DrawTime);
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
		section("Debug Drawing", &Sandbox::DrawDebugDrawing);
		section("Culling", &Sandbox::DrawCulling);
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
		for (const char* name : { "Atmosphere", "Shadow", "Prepass", "G-buffer", "Light culling", "SSAO", "SSR", "Lighting",
			"Sky", "Transparent", "Outline", "Bloom", "Tone mapping", "Debug lines" })
		{
			row(name, timer->GetMilliseconds(name), compareTimer ? compareTimer->GetMilliseconds(name) : 0.0f);
		}
		uiManager.Separator();
		row("Total", timer->GetTotalMilliseconds(), compareTimer ? compareTimer->GetTotalMilliseconds() : 0.0f);
		uiManager.Separator();

		// The stages of the whole frame. A comparison counts both sides (Chapter 62)
		const auto& cpuTimer = VizEngine::Engine::Get().GetCPUTimer();
		uiManager.Text("%-18s %8s", "CPU ms", "");
		for (const char* name : { "Fixed steps", "Update", "Object culling", "Drawing", "Interface", "Waiting for screen" })
			uiManager.Text("%-18s %8.3f", name, cpuTimer.GetMilliseconds(name));
		uiManager.Text("%-18s %8.3f", "Total", cpuTimer.GetTotalMilliseconds());
		uiManager.Separator();

		const size_t count = m_SceneRenderer->GetObjectCount();
		uiManager.Text("Camera draws %zu of %zu objects", m_SceneRenderer->GetVisibleCount(), count);
		uiManager.Text("Sun draws %zu of %zu objects", m_SceneRenderer->GetShadowCasterCount(), count);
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
		if (m_SceneRenderer->GetEnableSSR() && m_SceneRenderer->IsUsingIBL())
			show("SSR (what a mirror would show)", m_SceneRenderer->GetSSR()->GetTexture());

		// Tiles, heatmap and G-buffer
		m_SceneRenderer->OnImGuiDebug();
	}

	void DrawSceneObjects(VizEngine::UIManager& uiManager)
	{
		auto& registry = m_Scene.GetRegistry();

		// Everything with a Name, also lights and the camera (Chapter 52)
		uiManager.Text("Entities (%zu)", registry.view<VizEngine::Name>().size());
		uiManager.Separator();

		// In the order in which they were created (Chapter 59). Children follow their parent (Chapter 53)
		for (entt::entity root : m_Scene.GetRoots())
			DrawBranch(uiManager, root, 0);

		uiManager.Separator();

		// Edit selected object. In a file, an entity can be without a name (Chapter 59)
		if (registry.valid(m_SelectedObject) && registry.all_of<VizEngine::Name>(m_SelectedObject))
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

		// A second camera, where the active one is (Chapter 61). The inspector can take components away
		const entt::entity activeCamera = m_Scene.GetActiveCamera();
		if (registry.valid(activeCamera) && registry.all_of<VizEngine::Transform, VizEngine::CameraLens>(activeCamera)
			&& uiManager.Button("Add Camera"))
		{
			// Copies first: emplace() can move the originals
			const VizEngine::Transform transform = registry.get<VizEngine::Transform>(activeCamera);
			const VizEngine::CameraLens lens = registry.get<VizEngine::CameraLens>(activeCamera);

			m_SelectedObject = m_Scene.Create("Camera " + std::to_string(m_NextObjectID++));
			registry.emplace<VizEngine::Transform>(m_SelectedObject, transform);
			registry.emplace<VizEngine::CameraLens>(m_SelectedObject, lens);
			m_Scene.SetParent(m_SelectedObject, m_Scene.GetParent(activeCamera), false);
		}
		uiManager.Separator();

		// Copies of a prefab (Chapter 60). The button above, at the selected object, uses the same path
		uiManager.InputText("Prefab", m_PrefabPath);
		if (uiManager.Button("Add Prefab"))
		{
			const entt::entity copy = VizEngine::AddPrefab(m_Scene, m_PrefabPath);
			if (copy != entt::null)
			{
				m_SelectedObject = copy;
				if (auto* transform = registry.try_get<VizEngine::Transform>(copy))
					transform->Position = glm::vec3(0.0f, 0.0f, -7.0f);
			}
		}
		uiManager.Separator();

		uiManager.Text("Outline of the selected object (F5)");
		uiManager.Checkbox("Enable Outlines", &m_EnableOutlines);
		uiManager.ColorEdit4("Outline Color", &m_OutlineColor.x);
		uiManager.SliderFloat("Outline Scale", &m_OutlineScale, 1.01f, 1.3f);
	}

	// The scene as a file (Chapter 59)
	void DrawScene(VizEngine::UIManager& uiManager)
	{
		uiManager.Text("%s", SceneFile);

		// The switch in Scene Controls has taken the normal maps out of the materials
		if (!m_EnableNormalMaps)
		{
			uiManager.Text("Not possible while the normal maps are off");
			return;
		}

		const std::filesystem::path file = VizEngine::Paths::Resolve(SceneFile);
		if (uiManager.Button("Save Scene"))
			VizEngine::SaveScene(file, m_Scene);
		uiManager.SameLine();
		if (uiManager.Button("Load Scene"))
		{
			// The handle will be invalid, but the ID stays
			const VizEngine::UUID selected = m_Scene.GetRegistry().valid(m_SelectedObject) ? m_Scene.GetID(m_SelectedObject) : VizEngine::UUID();
			if (VizEngine::LoadScene(file, m_Scene))
				CreateGenerated();
			m_SelectedObject = m_Scene.Find(selected);
		}
	}

	// The clock of the game (Chapter 63)
	void DrawTime(VizEngine::UIManager& uiManager)
	{
		auto& engine = VizEngine::Engine::Get();
		auto& clock = engine.GetClock();

		bool paused = clock.IsPaused();
		if (uiManager.Checkbox("Pause (F8)", &paused))
			clock.SetPaused(paused);
		uiManager.SameLine();
		if (uiManager.Button("One Step (F9)"))
			clock.Step();

		float scale = clock.GetScale();
		if (uiManager.SliderFloat("Time Scale", &scale, 0.0f, 5.0f))
			clock.SetScale(scale);
		uiManager.Text("Game time: %.2f s", clock.GetTime());

		// To see what a long frame does. The window does not react for this second
		if (uiManager.Button("Freeze for 1 Second"))
			std::this_thread::sleep_for(std::chrono::seconds(1));

		// The next frame has other values, so keep them
		if (engine.GetDeltaTime() > VizEngine::GameClock::MaxFrameTime)
		{
			m_LongFrame = engine.GetDeltaTime();
			m_LongFrameGameTime = clock.GetDelta();
		}
		uiManager.Text("Last long frame: %.0f ms, the game moved %.0f ms", m_LongFrame * 1000.0f, m_LongFrameGameTime * 1000.0f);
		uiManager.Separator();

		// Fixed steps (Chapter 63b)
		uiManager.Text("Red: once per frame. Green: fixed steps");
		if (uiManager.Button("Drop Balls"))
			DropBalls();
		// Not up to 100 ms: there, the limit of the clock begins, and both balls are slow
		uiManager.SliderInt("Slow Frames (ms)", &m_SlowFrames, 0, 80);
		uiManager.Checkbox("Smooth Motion", &m_SmoothMotion);
		uiManager.Checkbox("Speed as an Arrow", &m_ShowSpeed);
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
		const bool isCopy = m_Scene.GetRegistry().all_of<VizEngine::PrefabCopy>(entity);  // Chapter 60
		const std::string label = std::string(depth * 4, ' ') + (name ? name->Value : "(no name)") + (isCopy ? " [prefab]" : "")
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

	// Where the entity comes from, if not from the scene file (Chapter 60), and the way back into that file (Chapter 60b)
	void DrawPrefab(VizEngine::UIManager& uiManager, entt::entity entity)
	{
		// As for the scene: a file or a copy would lose the normal maps now
		if (!m_EnableNormalMaps)
		{
			uiManager.Text("Prefabs: not possible while the normal maps are off");
			return;
		}

		auto& registry = m_Scene.GetRegistry();
		const bool isCopy = registry.all_of<VizEngine::PrefabCopy>(entity);
		const bool isPart = registry.all_of<VizEngine::PrefabPart>(entity);  // The root of a copy inside another one is both
		const std::vector<entt::entity> copies = VizEngine::GetPrefabCopies(m_Scene, entity);

		if (copies.empty() && uiManager.Button("Save as Prefab"))
			VizEngine::SaveAsPrefab(m_Scene, entity, m_PrefabPath);

		// An entity of the scene that is directly below a copy
		const std::string parentPath = VizEngine::GetPrefabPath(m_Scene, m_Scene.GetParent(entity));
		if (!isPart && !parentPath.empty() && uiManager.Button("Add to Prefab"))
			VizEngine::AddToPrefab(m_Scene, entity);

		// One line for each file, from the inside to the outside
		for (entt::entity root : copies)
		{
			const std::string label = "Apply to Prefab##" + std::to_string(entt::to_integral(root));
			if (uiManager.Button(label.c_str()))
				VizEngine::ApplyToPrefab(m_Scene, root);
			uiManager.SameLine();
			uiManager.Text("%s", Shorten(VizEngine::GetPrefabPath(m_Scene, root)).c_str());
		}

		// The values of an inner root are in the file around it
		if (isPart)
			uiManager.Text("Changes here are lost without Apply to\n%s", Shorten(isCopy ? parentPath : VizEngine::GetPrefabPath(m_Scene, entity)).c_str());
		if (!isCopy) return;

		// What this copy has for itself. Other copies get it only on request
		const std::vector<std::string> ownValues = VizEngine::GetOwnValues(m_Scene, entity);
		for (const std::string& value : ownValues)
			uiManager.Text("Own value: %s", value.c_str());
		if (!ownValues.empty() && uiManager.Button("Apply Root Values"))
			VizEngine::ApplyToPrefab(m_Scene, entity, true);

		// Only for the outermost copy. This entity stays, but parts below it can go
		if (isPart) return;
		if (uiManager.Button("Revert"))
			VizEngine::RevertPrefab(m_Scene, entity);
		uiManager.SameLine();
		if (uiManager.Button("Unpack"))
			VizEngine::UnpackPrefab(m_Scene, entity);
	}

	// The inspector of the engine shows the components. What only the Sandbox knows is around it (Chapter 58)
	void DrawSelectedObject(VizEngine::UIManager& uiManager, entt::entity entity)
	{
		auto& registry = m_Scene.GetRegistry();
		const bool isCamera = entity == m_Scene.GetActiveCamera();

		uiManager.Text("Selected: %s", registry.get<VizEngine::Name>(entity).Value.c_str());
		DrawPrefab(uiManager, entity);

		if (registry.all_of<VizEngine::CameraLens>(entity) && !isCamera && uiManager.Button("Look Through This Camera"))
			m_Scene.SetActiveCamera(entity);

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
			if (m_Scene.IsBelow(m_Scene.GetActiveCamera(), entity))
				m_Scene.SetParent(m_Scene.GetActiveCamera(), entt::null);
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

		// The hour of an atmosphere can decide about the direction of the sun (Chapter 58d)
		float* hour = nullptr;
		for (auto [entity, atmosphere] : registry.view<VizEngine::Atmosphere>(entt::exclude<VizEngine::Inactive>).each())
			if (atmosphere.UseTime)
				hour = &atmosphere.Hour;

		// The renderer reads the lights from the scene every frame, so it is enough to change them here
		for (auto [entity, sun] : registry.view<VizEngine::DirectionalLight>().each())
		{
			uiManager.Text("Directional Light");
			if (hour)
				uiManager.SliderFloat("Hour", hour, 0.0f, 24.0f);
			else
				uiManager.DragFloat3("Direction", &sun.Direction.x, 0.01f, -1.0f, 1.0f);
			EditLight(uiManager, "Sun Intensity", "Dir Color", sun.Diffuse, 20.0f);
			uiManager.Separator();
		}

		uiManager.Text("All main lights (%zu)", registry.view<MainLight>().size());
		auto mainLights = registry.view<VizEngine::PointLight, MainLight>();
		if (mainLights.begin() != mainLights.end())
		{
			// Shows the values of one of them, and changes all
			glm::vec3 diffuse = registry.get<VizEngine::PointLight>(*mainLights.begin()).Diffuse;
			if (EditLight(uiManager, "Intensity", "Point Color", diffuse, 100.0f))
			{
				for (auto [entity, light] : mainLights.each())
					light.Diffuse = diffuse;
			}
		}
		uiManager.Separator();

		bool smallLightsChanged = uiManager.SliderInt("Small Lights", &m_SmallLightCount, 0, 1024);
		smallLightsChanged |= uiManager.SliderFloat("Small Light Range", &m_SmallLightRange, 0.5f, 10.0f);
		if (smallLightsChanged)
			UpdateSmallLights();
	}

	// Diffuse = color * intensity. The panel keeps no copy of the two: after loading it would be wrong (Chapter 59)
	static bool EditLight(VizEngine::UIManager& uiManager, const char* intensityLabel, const char* colorLabel,
		glm::vec3& diffuse, float max)
	{
		float intensity = std::max({ diffuse.r, diffuse.g, diffuse.b });
		glm::vec3 color = intensity > 0.0f ? diffuse / intensity : glm::vec3(1.0f);

		// Not down to 0, where the color would be lost
		bool changed = uiManager.SliderFloat(intensityLabel, &intensity, 0.01f, max);
		changed |= uiManager.ColorEdit3(colorLabel, &color.x);
		if (changed)
			diffuse = color * intensity;
		return changed;
	}

	void DrawSceneControls(VizEngine::UIManager& uiManager)
	{
		auto& registry = m_Scene.GetRegistry();

		uiManager.Text("Camera");
		const entt::entity camera = m_Scene.GetActiveCamera();
		if (auto* transform = registry.valid(camera) ? registry.try_get<VizEngine::Transform>(camera) : nullptr)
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

	// Switches for experiments. The values are in the entity "Environment" (Chapter 58b)
	void DrawSkybox(VizEngine::UIManager& uiManager)
	{
		uiManager.Checkbox("Show Skybox", &m_ShowSkybox);
	}

	void DrawIBL(VizEngine::UIManager& uiManager)
	{
		uiManager.Checkbox("Use IBL", &m_UseIBL);
		if (m_UseIBL && !m_SceneRenderer->IsUsingIBL())
			uiManager.Text("Off: the scene has no sky");
	}

	void DrawToneMapping(VizEngine::UIManager& uiManager)
	{
		auto* postProcess = m_SceneRenderer->GetPostProcess();
		float gamma = postProcess->GetGamma();
		if (uiManager.SliderFloat("Gamma", &gamma, 1.8f, 2.6f))
			postProcess->SetGamma(gamma);

		if (auto hdrFB = m_SceneRenderer->GetHDRFramebuffer())
		{
			uiManager.Text("HDR Buffer: %dx%d RGB16F", hdrFB->GetWidth(), hdrFB->GetHeight());
			uiManager.Text("Memory: ~%.2f MB",
				(hdrFB->GetWidth() * hdrFB->GetHeight() * 6) / (1024.0f * 1024.0f));
		}
	}

	void DrawPostProcessing(VizEngine::UIManager& uiManager)
	{
		auto* postProcess = m_SceneRenderer->GetPostProcess();
		bool enableBloom = postProcess->GetEnableBloom();
		if (uiManager.Checkbox("Enable Bloom", &enableBloom))
			postProcess->SetEnableBloom(enableBloom);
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
		else if (m_SceneRenderer->GetEnableSSAO() || (m_SceneRenderer->GetEnableSSR() && m_SceneRenderer->IsUsingIBL()))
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
		if (!m_SceneRenderer->IsUsingIBL())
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

	// What an entity without a mesh is, and how far it reaches (Chapter 61)
	void DrawDebugDrawing(VizEngine::UIManager& uiManager)
	{
		uiManager.Checkbox("Selected Entity", &m_ShowShapes);
		uiManager.Checkbox("All Lights and Cameras (F6)", &m_ShowAllShapes);

		auto* lines = m_SceneRenderer->GetDebugLines();
		float width = lines->GetWidth();
		float hidden = lines->GetHiddenOpacity();
		if (uiManager.SliderFloat("Line Width", &width, 1.0f, 10.0f))
			lines->SetWidth(width);
		if (uiManager.SliderFloat("Hidden Parts", &hidden, 0.0f, 1.0f))
			lines->SetHiddenOpacity(hidden);
	}

	// What the renderer leaves out (Chapter 62)
	void DrawCulling(VizEngine::UIManager& uiManager)
	{
		bool enable = m_SceneRenderer->GetEnableCulling();
		if (uiManager.Checkbox("Enable Culling", &enable))
			m_SceneRenderer->SetEnableCulling(enable);
		bool freeze = m_SceneRenderer->GetFreezeCulling();
		if (uiManager.Checkbox("Freeze the View (F7)", &freeze))
			m_SceneRenderer->SetFreezeCulling(freeze);
		bool boxes = m_SceneRenderer->GetShowObjectBoxes();
		if (uiManager.Checkbox("Object Boxes", &boxes))
			m_SceneRenderer->SetShowObjectBoxes(boxes);

		if (uiManager.SliderInt("Grid of Cubes", &m_GridCubeCount, 0, 10000))
			UpdateGrid();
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
		if (VizEngine::IsPrefabMaterial(m_Scene, entity, surface))  // Chapter 60
			uiManager.Text("It belongs to the prefab. Changes are lost without Apply");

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
				// F6 toggles the shapes of all lights and cameras
				if (event.GetKeyCode() == VizEngine::KeyCode::F6 && !event.IsRepeat())
				{
					m_ShowAllShapes = !m_ShowAllShapes;
					VP_INFO("Shapes of all lights and cameras: {}", m_ShowAllShapes ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F7 freezes the view that the culling tests against
				if (event.GetKeyCode() == VizEngine::KeyCode::F7 && !event.IsRepeat() && m_SceneRenderer)
				{
					m_SceneRenderer->SetFreezeCulling(!m_SceneRenderer->GetFreezeCulling());
					VP_INFO("Frozen culling: {}", m_SceneRenderer->GetFreezeCulling() ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F8 pauses the game
				auto& clock = VizEngine::Engine::Get().GetClock();
				if (event.GetKeyCode() == VizEngine::KeyCode::F8 && !event.IsRepeat())
				{
					clock.SetPaused(!clock.IsPaused());
					VP_INFO("Pause: {}", clock.IsPaused() ? "ON" : "OFF");
					return true;  // Consumed
				}
				// F9 moves the paused game on by one step. Held down, it repeats
				if (event.GetKeyCode() == VizEngine::KeyCode::F9)
				{
					clock.Step();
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
		ComponentRegistry::Register<LookAt>("LookAt")
			.Field("Target", &LookAt::Target)
			.Field("Front", &LookAt::Front, { -180.0f, 180.0f });
		ComponentRegistry::Register<Bounce>("Bounce")
			.Field("InFixedSteps", &Bounce::InFixedSteps)
			.Hidden("Velocity", &Bounce::Velocity);
		ComponentRegistry::Register<MainLight>("MainLight");
		ComponentRegistry::Register<SmallLight>("SmallLight").NotInInspector();  // The slider in Lighting counts them
		ComponentRegistry::Register<GridCube>("GridCube").NotInInspector();      // The slider in Culling too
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
		const entt::entity camera = m_Scene.GetActiveCamera();
		if (!registry.valid(camera) || !registry.all_of<VizEngine::Transform, VizEngine::CameraLens>(camera)) return;

		auto& transform = registry.get<VizEngine::Transform>(camera);
		auto& lens = registry.get<VizEngine::CameraLens>(camera);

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

	// Speed and height grow in small steps, so the result depends on the length of a step (Chapter 63b)
	void UpdateBounce(float deltaTime, bool inFixedSteps)
	{
		for (auto [entity, transform, bounce] : m_Scene.GetRegistry().view<VizEngine::Transform, Bounce>().each())
		{
			if (bounce.InFixedSteps != inFixedSteps) continue;

			bounce.Velocity -= 9.81f * deltaTime;
			transform.Position.y += bounce.Velocity * deltaTime;

			// The ground is at -1, and the sphere has a radius of 1 without its scale
			const float lowest = -1.0f + transform.Scale.y;
			if (transform.Position.y < lowest)
			{
				transform.Position.y = lowest;
				bounce.Velocity *= -0.8f;  // Some speed is lost
			}

			if (m_ShowSpeed)
				VizEngine::DebugDraw::Arrow(transform.Position, transform.Position + glm::vec3(0.0f, 0.3f * bounce.Velocity, 0.0f), glm::vec4(1.0f, 1.0f, 0.0f, 1.0f));
		}
	}

	// Reads the world transforms of the last frame: this frame has none yet, and nobody sees the delay (Chapter 59)
	void UpdateLookAt()
	{
		auto& registry = m_Scene.GetRegistry();
		for (auto [entity, transform, lookAt] : registry.view<VizEngine::Transform, LookAt>().each())
		{
			// The target can be deleted at any time. valid() also knows null
			if (!registry.valid(lookAt.Target) || !registry.all_of<VizEngine::WorldTransform>(lookAt.Target)) continue;

			// Into the space in which our own Transform is: that of the parent
			glm::vec4 target = glm::vec4(registry.get<VizEngine::WorldTransform>(lookAt.Target).GetPosition(), 1.0f);
			const entt::entity parent = m_Scene.GetParent(entity);
			if (parent != entt::null && registry.all_of<VizEngine::WorldTransform>(parent))
				target = glm::inverse(registry.get<VizEngine::WorldTransform>(parent).Matrix) * target;

			const glm::vec3 direction = glm::vec3(target) - transform.Position;
			transform.Rotation.y = std::atan2(direction.x, direction.z) - glm::radians(lookAt.Front);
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

	// What is not in the scene file, because code makes it (Chapter 59)
	void CreateGenerated()
	{
		SetupInstancingDemo();
		UpdateSmallLights();
		UpdateGrid();

		// A pink cube shows where the file of a prefab is missing (Chapter 60)
		std::vector<entt::entity> missing;
		for (entt::entity copy : m_Scene.GetRegistry().view<VizEngine::PrefabCopy>())
		{
			if (VizEngine::IsPrefabMissing(m_Scene, copy)) missing.push_back(copy);
		}
		for (entt::entity copy : missing)
		{
			const entt::entity cube = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/cube"), "Missing");
			m_Scene.GetRegistry().get<VizEngine::MeshRenderer>(cube).Surface->BaseColor = glm::vec4(1.0f, 0.0f, 1.0f, 1.0f);
			m_Scene.GetRegistry().emplace<VizEngine::Transient>(cube);
			m_Scene.SetParent(cube, copy, false);
		}
	}

	// Two balls that fall from the same height, for the comparison (Chapter 63b)
	void DropBalls()
	{
		auto& registry = m_Scene.GetRegistry();
		for (entt::entity old : { m_FrameBall, m_StepBall })
			m_Scene.Remove(old);

		const auto add = [&](const char* name, float x, const glm::vec4& color, bool inFixedSteps)
		{
			const entt::entity ball = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/sphere"), name);
			registry.emplace<VizEngine::Transient>(ball);
			registry.emplace<Bounce>(ball).InFixedSteps = inFixedSteps;
			if (inFixedSteps)
				registry.emplace<VizEngine::SmoothMotion>(ball);
			registry.get<VizEngine::Transform>(ball) = VizEngine::Transform(glm::vec3(x, 2.5f, -3.0f), glm::vec3(0.0f), glm::vec3(0.5f));
			registry.get<VizEngine::MeshRenderer>(ball).Surface->BaseColor = color;
			return ball;
		};
		m_FrameBall = add("Ball per Frame", 1.1f, glm::vec4(0.8f, 0.1f, 0.1f, 1.0f), false);
		m_StepBall = add("Ball in Fixed Steps", 0.0f, glm::vec4(0.1f, 0.6f, 0.1f, 1.0f), true);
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
			registry.emplace<VizEngine::Transient>(entity);  // The slider makes them (Chapter 59)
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

	// Chapter 62: many separate objects with the same mesh and material, around the scene
	void UpdateGrid()
	{
		auto& registry = m_Scene.GetRegistry();
		auto cubes = registry.view<GridCube>();
		const auto wanted = static_cast<size_t>(m_GridCubeCount);
		while (cubes.size() > wanted)
			registry.destroy(cubes.front());
		while (cubes.size() < wanted)
		{
			// Like the small lights: without a Name and an ID, so they are in no list and in no file
			const entt::entity entity = registry.create();
			registry.emplace<GridCube>(entity);
			registry.emplace<VizEngine::Transient>(entity);
			registry.emplace<VizEngine::Transform>(entity);
			registry.emplace<VizEngine::MeshRenderer>(entity, VizEngine::Assets::GetMesh("builtin/cube")).Surface = GetMaterial("wicker");
		}

		const int side = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(m_GridCubeCount))));
		int i = 0;
		for (auto [entity, transform] : registry.view<VizEngine::Transform, GridCube>().each())
		{
			const float x = static_cast<float>(i % side) - (side - 1) * 0.5f;
			const float z = static_cast<float>(i / side) - (side - 1) * 0.5f;
			transform.Position = glm::vec3(x, -1.0f, z) * 3.0f;
			i++;
		}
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
		registry.emplace<VizEngine::Transient>(entity);  // The matrices are only on the GPU (Chapter 59)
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

	int m_SmallLightCount = 0;         // Chapter 46: stress test for Forward+
	float m_SmallLightRange = 2.5f;
	int m_GridCubeCount = 0;           // Chapter 62

	// Assets
	std::shared_ptr<VizEngine::Shader> m_DefaultLitShader;

	// Shadow map, normals, occlusion and other textures (Chapter 50)
	bool m_ShowDebugViews = false;

	// Debug drawing (Chapter 61)
	bool m_ShowShapes = true;      // Of the selected entity
	bool m_ShowAllShapes = false;  // Of all lights and cameras

	// Switches for experiments. What the sky looks like is in the scene (Chapter 58b)
	bool m_ShowSkybox = true;
	bool m_UseIBL = true;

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
	float m_LongFrame = 0.0f;          // Seconds, for the panel Time (Chapter 63)
	float m_LongFrameGameTime = 0.0f;

	// Fixed steps (Chapter 63b)
	entt::entity m_FrameBall = entt::null;
	entt::entity m_StepBall = entt::null;
	int m_SlowFrames = 0;  // Milliseconds of extra waiting in each frame
	bool m_SmoothMotion = true;
	bool m_ShowSpeed = false;

	entt::entity m_SelectedObject = entt::null;
	std::string m_PrefabPath = "assets/prefabs/lamp.prefab";  // Chapter 60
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

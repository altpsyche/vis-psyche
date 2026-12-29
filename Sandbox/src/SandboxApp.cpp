// Sandbox/src/SandboxApp.cpp

#include <VizEngine.h>
#include <VizEngine/EntryPoint.h>  // main() (Chapter 66d)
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

// Somebody has used a switch. The receiver decides what that means (Chapter 66b)
struct Activate {};

// Shows or hides a part of a prefab, if there is one (Chapter 66b)
static void ShowPart(VizEngine::Scene& scene, entt::entity part, bool show)
{
	if (scene.GetRegistry().valid(part))
		scene.SetEnabled(part, show);
}

// A barrier across the road (Chapter 66). A message opens it (Chapter 66b), and after a while it closes (Chapter 66c)
class Barrier : public VizEngine::Behaviour
{
public:
	bool IsOpen = false;  // In the file, so an open barrier is open again after loading
	float Speed = 1.2f;   // Of the arm, in radians per second
	float Range = 1.5f;   // It does not close while the camera is closer to the arm, in meters
	entt::entity Arm = entt::null;
	entt::entity Signal = entt::null;  // A light that says that the barrier works

	// At once where it belongs, without a movement at the start
	void OnStart() override
	{
		if (auto* arm = Find<VizEngine::Transform>(Arm))
			arm->Rotation.z = GetWantedAngle();
		if (IsOpen)
			m_Story = Run(OpenAndClose());  // Waiting is not in the file
	}

	void OnEnable() override { ShowPart(GetScene(), Signal, true); }
	void OnDisable() override { ShowPart(GetScene(), Signal, false); }

	// Also while it is open or moves. Then it begins again
	void OnActivate(const Activate&, entt::entity)
	{
		Stop(m_Story);
		IsOpen = true;
		m_Story = Run(OpenAndClose());
	}

private:
	// The whole story of the barrier (Chapter 66c)
	VizEngine::Task OpenAndClose()
	{
		co_await MoveArm();
		co_await VizEngine::Seconds{ 3.0f };
		co_await VizEngine::Until{ [this] { return !IsCameraInTheWay(); } };
		IsOpen = false;
		co_await MoveArm();
	}

	VizEngine::Task MoveArm()
	{
		const Blinking blinking(*this);
		while (TurnArm())
			co_await VizEngine::NextStep{};
	}

	// One step to where IsOpen wants the arm. False if it is already there, or gone
	bool TurnArm()
	{
		auto* arm = Find<VizEngine::Transform>(Arm);
		if (!arm || arm->Rotation.z == GetWantedAngle()) return false;
		const float most = Speed * static_cast<float>(VizEngine::GameClock::StepTime);
		arm->Rotation.z += glm::clamp(GetWantedAngle() - arm->Rotation.z, -most, most);
		return true;
	}

	// The signal blinks as long as this object exists. So it also ends if somebody stops the story
	struct Blinking
	{
		Barrier& Owner;
		bool IsLit = true;
		int Timer = 0;

		explicit Blinking(Barrier& owner) : Owner(owner)
		{
			Timer = Owner.Every(0.3f, [this]
			{
				IsLit = !IsLit;
				ShowPart(Owner.GetScene(), Owner.Signal, IsLit);
			});
		}
		~Blinking()
		{
			Owner.Stop(Timer);
			if (Owner.GetState() == VizEngine::BehaviourState::On)  // Not after OnDisable()
				ShowPart(Owner.GetScene(), Owner.Signal, true);
		}
		Blinking(const Blinking&) = delete;
	};

	bool IsCameraInTheWay() const
	{
		const entt::entity camera = GetScene().GetActiveCamera();
		if (!Find<VizEngine::Transform>(camera)) return false;
		// Seen from the barrier, its closed arm goes from 0 to 5 along X
		const glm::vec3 place = glm::inverse(GetScene().ComputeWorldMatrix(GetEntity())) * GetScene().ComputeWorldMatrix(camera)[3];
		return place.x > -Range && place.x < 5.0f + Range && std::abs(place.z) < Range;
	}

	float GetWantedAngle() const { return IsOpen ? glm::radians(80.0f) : 0.0f; }

	int m_Story = 0;
};

// A post with a switch. It tells its target that somebody has used it, and does not know what the target is (Chapter 66b)
class Switch : public VizEngine::Behaviour
{
public:
	float Range = 4.0f;  // How close the camera has to be, in meters
	entt::entity Target = entt::null;
	VizEngine::MessageName Message;
	entt::entity Light = entt::null;  // On while the camera is near enough

	void OnDisable() override { ShowPart(GetScene(), Light, false); }

	void OnFixedUpdate(float) override
	{
		const bool isNear = IsCameraNear();
		ShowPart(GetScene(), Light, isNear);
		if (isNear && VizEngine::Engine::Get().GetActions().IsPressed("Interact"))
			VizEngine::Messages::Send(GetScene(), Target, Message, GetEntity());
	}

private:
	bool IsCameraNear() const
	{
		const entt::entity camera = GetScene().GetActiveCamera();
		if (!Find<VizEngine::Transform>(camera)) return false;
		const glm::mat4 offset = GetScene().ComputeWorldMatrix(camera) - GetScene().ComputeWorldMatrix(GetEntity());
		return glm::length(glm::vec3(offset[3])) < Range;
	}
};

// A lamp that a message turns on and off (Chapter 66b)
class Lamp : public VizEngine::Behaviour
{
public:
	bool IsOn = true;  // Not Enabled: a behaviour that is off gets no messages
	entt::entity Glow = entt::null;  // The light, and what is bright because of it

	void OnEnable() override { ShowPart(GetScene(), Glow, IsOn); }
	void OnUpdate(float) override { ShowPart(GetScene(), Glow, IsOn); }  // Also after a change in the inspector
	void OnDisable() override { ShowPart(GetScene(), Glow, false); }

	void OnActivate(const Activate&, entt::entity) { IsOn = !IsOn; }
};

static const char* const DuckFile = "assets/gltf-samples/Models/Duck/glTF-Binary/Duck.glb";

class Sandbox : public VizEngine::Application
{
public:
	void OnCreate() override
	{
		// =========================================================================
		// Components and Systems. The engine loads the scene after this (Chapter 65)
		// =========================================================================
		RegisterComponents();
		AddSystems();

		// The engine draws. The Sandbox only changes settings (Chapter 65b)
		m_SceneRenderer = &VizEngine::Engine::Get().GetSceneRenderer();

		// Color grading LUT (Chapter 41)
		if (auto* postProcess = m_SceneRenderer->GetPostProcess())
			postProcess->SetColorGradingLUT(CreateTealOrangeLUT());
	}

	// What is not in the file (Chapter 65)
	void OnSceneLoaded(VizEngine::Scene&) override
	{
		CreateGenerated();

		// The old handles are invalid, but in the same scene the ID is the same
		m_SelectedObject = m_Scene.Find(m_SelectedID);
		m_SecondCamera = entt::null;  // Chapter 67
		if (const auto roots = m_Scene.GetRoots(); m_SelectedObject == entt::null && !roots.empty())
			m_SelectedObject = roots.front();
	}

	void OnUpdate(float) override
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
	}

	void OnImGuiRender() override
	{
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
		uiManager.Text("F1 stats, F2 second view, F3 debug views");
		uiManager.SameLine();
		if (uiManager.Button("Quit"))  // Escape lets go of the selected object instead (Chapter 64)
			VizEngine::Engine::Get().Quit();
		// The picture does not show these errors, because the old version stays (Chapter 57)
		for (const auto& files : { VizEngine::Shader::GetBrokenFiles(), VizEngine::Assets::GetBrokenFiles() })
		{
			for (const std::string& file : files)
				uiManager.ErrorText("Error in %s", Shorten(file).c_str());
		}
		if (VizEngine::Engine::Get().GetActions().IsFileBroken())  // Chapter 64
			uiManager.ErrorText("Error in assets/input.json");
		section("Quality", &Sandbox::DrawQuality, true);
		section("Scene", &Sandbox::DrawScene);
		section("Systems", &Sandbox::DrawSystems);
		section("Time", &Sandbox::DrawTime);
		section("Input", &Sandbox::DrawInput);
		section("Second View", &Sandbox::DrawSecondView);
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
		DrawSecondViewWindow(uiManager);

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

		// What all views share, and what each of them costs (Chapter 67)
		const auto& shared = *m_SceneRenderer->GetTimer();
		const auto& window = VizEngine::Engine::Get().GetWindowView();
		auto row = [&](const char* name, float time, float secondTime)
		{
			if (m_SecondView)
				uiManager.Text("%-13s %8.3f %8.3f", name, time, secondTime);
			else
				uiManager.Text("%-13s %8.3f", name, time);
		};

		if (m_SecondView)
			uiManager.Text("%-13s %8s %8s", "GPU ms", m_SceneRenderer->GetRenderPathName(window), m_SceneRenderer->GetRenderPathName(*m_SecondView));
		else
			uiManager.Text("%-13s %8s", "GPU ms", m_SceneRenderer->GetRenderPathName(window));

		// The names that the engine gives to its passes, in the order of a frame
		for (const char* name : { "Prepass", "G-buffer", "Light culling", "SSAO", "SSR", "Lighting",
			"Sky", "Transparent", "Outline", "Bloom", "Tone mapping", "Grid", "Debug lines" })
		{
			row(name, window.Timer.GetMilliseconds(name), m_SecondView ? m_SecondView->Timer.GetMilliseconds(name) : 0.0f);
		}
		uiManager.Separator();
		const float second = m_SecondView ? m_SecondView->Timer.GetTotalMilliseconds() : 0.0f;
		row("View", window.Timer.GetTotalMilliseconds(), second);
		for (const char* name : { "Atmosphere", "Shadow" })
			uiManager.Text("%-13s %8.3f", name, shared.GetMilliseconds(name));
		uiManager.Text("%-13s %8.3f", "Total", shared.GetTotalMilliseconds() + window.Timer.GetTotalMilliseconds() + second);
		uiManager.Separator();

		// The stages of the whole frame. It counts all views (Chapter 62)
		const auto& cpuTimer = VizEngine::Engine::Get().GetCPUTimer();
		uiManager.Text("%-18s %8s", "CPU ms", "");
		for (const char* name : { "Fixed steps", "Update", "Object culling", "Drawing", "Interface", "Waiting for screen" })
			uiManager.Text("%-18s %8.3f", name, cpuTimer.GetMilliseconds(name));
		float systems = 0.0f;  // They do not count for "Fixed steps" and "Update" (Chapter 65)
		for (const auto& system : GetRuntime().GetSystems())
			systems += cpuTimer.GetMilliseconds(system.Stage);
		for (const auto& type : VizEngine::ComponentRegistry::GetAll())
			systems += type.FindBehaviour ? cpuTimer.GetMilliseconds(type.Stage) : 0.0f;  // Chapter 66
		uiManager.Text("%-18s %8.3f", "Systems", systems);
		uiManager.Text("%-18s %8.3f", "Total", cpuTimer.GetTotalMilliseconds());
		uiManager.Separator();

		const size_t count = m_SceneRenderer->GetObjectCount();
		uiManager.Text("Camera draws %zu of %zu objects", window.VisibleObjects.size(), count);
		uiManager.Text("Sun draws %zu of %zu objects", m_SceneRenderer->GetShadowCasterCount(), count);
	}

	// The textures between the passes (Chapter 50). They belong to the view of the window (Chapter 67)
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

		const auto& window = VizEngine::Engine::Get().GetWindowView();
		// Without a sun, the shadow map is the one of an earlier frame
		if (m_SceneRenderer->GetLightManager()->HasDirectionalLight())
			show("Shadow map", m_SceneRenderer->GetShadowPass()->GetShadowMap());
		// Negative components show black. Deferred has its own normals, see below
		if (m_SceneRenderer->GetRenderPathType() != VizEngine::RenderPathType::Deferred)
			show("World normals", window.Prepass.Normals);
		if (m_SceneRenderer->GetEnableSSAO())
			show("SSAO (red: open, black: occluded)", m_SceneRenderer->GetSSAO()->GetTexture(window.SSAO));
		if (m_SceneRenderer->GetEnableSSR() && m_SceneRenderer->IsUsingIBL())
			show("SSR (what a mirror would show)", window.SSR.Reflections);

		// Tiles, heatmap and G-buffer
		m_SceneRenderer->OnImGuiDebug(window);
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
			registry.get<VizEngine::MeshRenderer>(newEntity).Surface = GetMaterial("sandstone");
		}
		uiManager.SameLine();
		if (uiManager.Button("Add Cube"))
		{
			const entt::entity newEntity = m_Scene.Add(VizEngine::Assets::GetMesh("builtin/cube"), "Cube " + std::to_string(m_NextObjectID++));
			registry.emplace<Spin>(newEntity);
			registry.get<VizEngine::Transform>(newEntity).Scale = glm::vec3(2.0f);
			registry.get<VizEngine::MeshRenderer>(newEntity).Surface = GetMaterial("brick");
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
		uiManager.ColorEdit4("Outline Color", &m_Outline.Main.x);
		uiManager.SliderFloat("Outline Width", &m_Outline.Width, 1.0f, 8.0f);
		uiManager.SliderFloat("Outline Behind Objects", &m_Outline.HiddenOpacity, 0.0f, 1.0f);
	}

	// The scenes of the project as files (Chapters 59, 65)
	void DrawScene(VizEngine::UIManager& uiManager)
	{
		const std::string current = GetRuntime().GetScenePath();
		if (!current.empty() && uiManager.Button("Save Scene"))
			VizEngine::SaveScene(VizEngine::Paths::Resolve(current), m_Scene);

		uiManager.Text("Click to load. Unsaved changes are lost");
		std::error_code ignored;  // Without the folder, the list is empty
		for (const auto& file : std::filesystem::directory_iterator(VizEngine::Paths::Resolve("assets/scenes"), ignored))
		{
			const std::string path = "assets/scenes/" + VizEngine::Paths::ToUtf8(file.path().filename());
			if (!path.ends_with(".scene") || !uiManager.Selectable(path.c_str(), path == current)) continue;

			m_SelectedID = m_Scene.GetRegistry().valid(m_SelectedObject) ? m_Scene.GetID(m_SelectedObject) : VizEngine::UUID();
			GetRuntime().SwitchScene(path);
		}
	}

	// What runs in each frame, and how long it takes (Chapter 65)
	void DrawSystems(VizEngine::UIManager& uiManager)
	{
		bool running = GetRuntime().IsRunning();
		if (uiManager.Checkbox("Run the Game", &running))
			GetRuntime().SetRunning(running);

		const char* const phases[] = { "Fixed Step", "Update", "Late Update" };
		for (int phase = 0; phase < 3; phase++)
		{
			uiManager.Separator();
			uiManager.Text("%s, CPU ms", phases[phase]);
			for (VizEngine::System& system : GetRuntime().GetSystems())
			{
				if (static_cast<int>(system.When) != phase) continue;
				uiManager.Text("%.3f", VizEngine::Engine::Get().GetCPUTimer().GetMilliseconds(system.Stage));
				uiManager.SameLine();
				uiManager.Checkbox((system.Name + (system.WhenStopped ? " (also when stopped)" : "") + "##System").c_str(), &system.Enabled);
			}
		}

		// One line for each class, with all of its functions (Chapter 66)
		uiManager.Separator();
		uiManager.Text("Behaviours, CPU ms");
		for (const VizEngine::ComponentType& type : VizEngine::ComponentRegistry::GetAll())
		{
			if (type.FindBehaviour)
				uiManager.Text("%.3f  %s", VizEngine::Engine::Get().GetCPUTimer().GetMilliseconds(type.Stage), type.Name.c_str());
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
		bool smooth = GetRuntime().GetSmoothMotion();
		if (uiManager.Checkbox("Smooth Motion", &smooth))
			GetRuntime().SetSmoothMotion(smooth);
		uiManager.Checkbox("Speed as an Arrow", &m_ShowSpeed);
	}

	// All actions and what the player does with them (Chapter 64)
	void DrawInput(VizEngine::UIManager& uiManager)
	{
		uiManager.Text("Gamepad: %s", VizEngine::Input::IsGamepadConnected() ? "connected" : "not connected");
		for (const auto& [name, action] : VizEngine::Engine::Get().GetActions().GetAll())
		{
			const glm::vec2 value = action.Frame.Value;
			if (action.Type == VizEngine::ActionType::Button)
				uiManager.Text("%-15s %s", name.c_str(), action.Frame.Held ? "held" : "-");
			else if (action.Type == VizEngine::ActionType::Axis)
				uiManager.Text("%-15s %6.2f", name.c_str(), value.x);
			else
				uiManager.Text("%-15s %6.2f %6.2f", name.c_str(), value.x, value.y);
		}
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

		if (isPart && uiManager.Button("Revert Part"))  // Chapter 69c
			VizEngine::RevertPart(m_Scene, entity);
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

		// A field that does nothing needs an explanation (Chapter 58d)
		if (registry.all_of<VizEngine::DirectionalLight>(entity))
		{
			for (auto [sky, atmosphere] : registry.view<VizEngine::Atmosphere>(entt::exclude<VizEngine::Inactive>).each())
				if (atmosphere.UseTime)
					uiManager.Text("UseTime is on: Hour replaces Direction");
		}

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
		bool normalMaps = m_SceneRenderer->GetEnableNormalMaps();
		if (uiManager.Checkbox("Enable Normal Maps", &normalMaps))
			m_SceneRenderer->SetEnableNormalMaps(normalMaps);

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

		if (auto hdrFB = VizEngine::Engine::Get().GetWindowView().HDRTarget)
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

		// Chapter 71b
		auto& grid = VizEngine::Engine::Get().GetWindowView().Grid;
		bool showGrid = grid.has_value();
		if (uiManager.Checkbox("Grid on the Ground", &showGrid))
			grid = showGrid ? std::optional(VizEngine::GridLook{}) : std::nullopt;
	}

	// What the renderer leaves out (Chapter 62)
	void DrawCulling(VizEngine::UIManager& uiManager)
	{
		bool enable = m_SceneRenderer->GetEnableCulling();
		if (uiManager.Checkbox("Enable Culling", &enable))
			m_SceneRenderer->SetEnableCulling(enable);
		auto& window = VizEngine::Engine::Get().GetWindowView();  // Chapter 67
		uiManager.Checkbox("Freeze the View (F7)", &window.FreezeCulling);
		uiManager.Checkbox("Object Boxes", &window.ShowObjectBoxes);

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

	// The same scene in a second picture, from another camera or with another path (Chapter 67)
	void DrawSecondView(VizEngine::UIManager& uiManager)
	{
		uiManager.Checkbox("Show (F2)", &m_ShowSecondView);

		// The camera of the window comes first
		const auto& registry = m_Scene.GetRegistry();
		std::vector<entt::entity> cameras = { entt::null };
		std::vector<const char*> names = { "As in the window" };
		int camera = 0;
		for (auto [entity, lens, name] : registry.view<const VizEngine::CameraLens, const VizEngine::Name>().each())
		{
			if (entity == m_Scene.GetActiveCamera()) continue;
			if (entity == m_SecondCamera)
				camera = static_cast<int>(cameras.size());
			cameras.push_back(entity);
			names.push_back(name.Value.c_str());
		}
		if (uiManager.Combo("Camera", &camera, names.data(), static_cast<int>(names.size())))
			m_SecondCamera = cameras[camera];

		const char* const paths[] = { "From the settings", "Forward", "Forward+", "Deferred" };
		uiManager.Combo("Path", &m_SecondPath, paths, 4);
	}

	void DrawSecondViewWindow(VizEngine::UIManager& uiManager)
	{
		if (!m_SecondView || !m_SecondView->Picture) return;  // Not before the first picture

		uiManager.SetNextWindowPlace(400.0f, 380.0f, 500.0f, 330.0f);
		uiManager.StartWindow("Second View");
		const float width = 480.0f;
		uiManager.Image(reinterpret_cast<void*>(static_cast<uintptr_t>(m_SecondView->Picture->GetID())),
			width, width * m_SecondView->Height / m_SecondView->Width);
		uiManager.Text("%s, %d x %d", m_SceneRenderer->GetRenderPathName(*m_SecondView), m_SecondView->Width, m_SecondView->Height);
		uiManager.EndWindow();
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

		// For the shapes of cameras and for the panel
		dispatcher.Dispatch<VizEngine::WindowResizeEvent>(
			[this](VizEngine::WindowResizeEvent& event) {
				m_WindowWidth = event.GetWidth();
				m_WindowHeight = event.GetHeight();
				return false;  // Don't consume, allow propagation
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
			.Hidden("Offset", &Hover::Offset)  // Is already in the Transform, so both belong together
			.OnRemoved<&Sandbox::OnHoverRemoved>();  // Chapter 65
		ComponentRegistry::Register<Blink>("Blink")
			.Field("Interval", &Blink::Interval, { 0.5f, 5.0f })  // Faster flashing can be harmful
			.Hidden("Time", &Blink::Time);
		ComponentRegistry::Register<LookAt>("LookAt")
			.Field("Target", &LookAt::Target)
			.Field("Front", &LookAt::Front, { -180.0f, 180.0f });
		ComponentRegistry::Register<Bounce>("Bounce")
			.Field("InFixedSteps", &Bounce::InFixedSteps)
			.Hidden("Velocity", &Bounce::Velocity);
		VizEngine::Messages::Register<Activate>("Activate");  // Chapter 66b
		ComponentRegistry::Register<Barrier>("Barrier")
			.Field("IsOpen", &Barrier::IsOpen)
			.Field("Speed", &Barrier::Speed, { 0.1f, 5.0f })
			.Field("Range", &Barrier::Range, { 0.0f, 10.0f })
			.Field("Arm", &Barrier::Arm)
			.Field("Signal", &Barrier::Signal)
			.Receives<&Barrier::OnActivate>();
		ComponentRegistry::Register<Switch>("Switch")
			.Field("Range", &Switch::Range, { 0.0f, 20.0f })
			.Field("Target", &Switch::Target)
			.Field("Message", &Switch::Message)
			.Field("Light", &Switch::Light);
		ComponentRegistry::Register<Lamp>("Lamp")
			.Field("IsOn", &Lamp::IsOn)
			.Field("Glow", &Lamp::Glow)
			.Receives<&Lamp::OnActivate>();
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
	static VizEngine::SceneRuntime& GetRuntime() { return VizEngine::Engine::Get().GetSceneRuntime(); }

	// The engine runs them (Chapter 65). Inside a phase, the order here counts
	void AddSystems()
	{
		using VizEngine::Phase;
		using VizEngine::RunWhenStopped;
		using VizEngine::Scene;
		auto& runtime = GetRuntime();

		// The tools of the Sandbox. The camera must also fly in a pause, so it asks for another time (Chapter 63)
		runtime.AddSystem("Hotkeys", Phase::Update, [this](Scene&, float) { UpdateHotkeys(); }, RunWhenStopped);
		runtime.AddSystem("Camera", Phase::Update, [this](Scene&, float)
			{ UpdateCamera(VizEngine::Engine::Get().GetClock().GetUnscaledDelta()); }, RunWhenStopped);

		// The game
		runtime.AddSystem("Spin", Phase::Update, UpdateSpin);
		runtime.AddSystem("Hover", Phase::Update, UpdateHover);
		runtime.AddSystem("Blink", Phase::Update, UpdateBlink);
		runtime.AddSystem("Bounce per Frame", Phase::Update, [this](Scene&, float time) { UpdateBounce(time, false); });
		runtime.AddSystem("Look At", Phase::Update, UpdateLookAt);
		runtime.AddSystem("Bounce", Phase::FixedStep, [this](Scene&, float step) { UpdateBounce(step, true); });

		// Tools that need the world transforms, or the result of the hotkeys
		runtime.AddSystem("Shapes", Phase::LateUpdate, [this](Scene& scene, float)
			{
				// Chapter 61. Only in the window, not in the second view (Chapter 71b)
				VizEngine::RenderView& window = VizEngine::Engine::Get().GetWindowView();
				const std::vector<entt::entity> selected = m_ShowShapes ? std::vector{ m_SelectedObject } : std::vector<entt::entity>{};
				VizEngine::DrawEntityShapes(window.Lines, scene, selected, m_ShowAllShapes, GetAspectRatio(), m_SceneRenderer);
			}, RunWhenStopped);
		runtime.AddSystem("Picture", Phase::LateUpdate, [this](Scene&, float) { UpdatePicture(); }, RunWhenStopped);
		runtime.AddSystem("Second View", Phase::LateUpdate, [this](Scene&, float) { UpdateSecondView(); }, RunWhenStopped);  // Chapter 67
	}

	// What the renderer needs to know (Chapter 43)
	void UpdatePicture()
	{
		m_SceneRenderer->SetUseIBL(m_UseIBL);
		m_SceneRenderer->SetShowSkybox(m_ShowSkybox);
		m_SceneRenderer->SetEnableOutlines(m_EnableOutlines);
		m_SceneRenderer->GetSelection()->Look = m_Outline;
		VizEngine::Engine::Get().GetWindowView().Selected = { m_SelectedObject };  // Chapter 71
	}

	// The camera of the second view, and its size (Chapter 67)
	void UpdateSecondView()
	{
		auto& engine = VizEngine::Engine::Get();
		if (m_ShowSecondView && !m_SecondView)
			m_SecondView = &engine.AddView("Second view", 640, 360);
		if (!m_ShowSecondView && m_SecondView)
		{
			engine.RemoveView(*m_SecondView);
			m_SecondView = nullptr;
		}
		if (!m_SecondView) return;

		if (m_SecondPath > 0)
			m_SecondView->Path = static_cast<VizEngine::RenderPathType>(m_SecondPath - 1);
		else
			m_SecondView->Path.reset();

		// With the camera of the window it also gets its size. Only then the GPU times can be compared
		entt::entity camera = m_SecondCamera;
		const bool isOther = m_Scene.GetRegistry().valid(camera) && m_Scene.GetRegistry().all_of<VizEngine::CameraLens>(camera);
		if (!isOther)
			camera = m_Scene.GetActiveCamera();
		m_SecondView->Width = isOther ? 640 : m_WindowWidth;
		m_SecondView->Height = isOther ? 360 : m_WindowHeight;
		if (camera != entt::null && m_SecondView->Height > 0)
			m_SecondView->ActiveCamera = m_Scene.GetCamera(camera, static_cast<float>(m_SecondView->Width) / m_SecondView->Height);
	}

	// What used to be in OnEvent(). The keys are in assets/input.json (Chapter 64)
	void UpdateHotkeys()
	{
		auto& engine = VizEngine::Engine::Get();
		const auto& actions = engine.GetActions();

		const auto toggle = [&](const char* action, bool& value)
		{
			if (!actions.IsPressed(action)) return;
			value = !value;
			VP_INFO("{}: {}", action, value ? "ON" : "OFF");
		};
		toggle("ShowStats", m_ShowEngineStats);
		toggle("ShowDebugViews", m_ShowDebugViews);
		toggle("ShowSkybox", m_ShowSkybox);
		toggle("ShowOutlines", m_EnableOutlines);
		toggle("ShowShapes", m_ShowAllShapes);

		toggle("ShowSecondView", m_ShowSecondView);
		toggle("FreezeCulling", engine.GetWindowView().FreezeCulling);

		bool paused = engine.GetClock().IsPaused();
		toggle("Pause", paused);
		engine.GetClock().SetPaused(paused);
		if (actions.IsPressed("OneStep"))
			engine.GetClock().Step();

		if (actions.IsPressed("Cancel"))
			m_SelectedObject = entt::null;
	}

	// Moves the camera with keys, mouse and gamepad (Chapters 53, 64)
	void UpdateCamera(float deltaTime)
	{
		// While the right mouse button is held, the mouse turns the camera and not the cursor (Chapter 64)
		const auto& actions = VizEngine::Engine::Get().GetActions();
		VizEngine::Input::SetCursorCaptured(actions.IsHeld("LookAround"));

		auto& registry = m_Scene.GetRegistry();
		// The inspector can remove its components (Chapter 58)
		const entt::entity camera = m_Scene.GetActiveCamera();
		if (!registry.valid(camera) || !registry.all_of<VizEngine::Transform, VizEngine::CameraLens>(camera)) return;

		auto& transform = registry.get<VizEngine::Transform>(camera);
		auto& lens = registry.get<VizEngine::CameraLens>(camera);

		// The actions know whether a panel uses the input (Chapter 64)
		float speed = m_MoveSpeed * deltaTime;
		if (actions.IsHeld("Sprint"))
			speed *= m_SprintMultiplier;

		// The camera looks along its Z axis, and its right side is -X (Chapter 53).
		// Relative to the parent, like everything in a Transform
		const glm::mat4 local = VizEngine::Transform(glm::vec3(0.0f), transform.Rotation).GetModelMatrix();
		const glm::vec3 forward(local[2]);
		const glm::vec3 right(-local[0]);
		const glm::vec3 up(local[1]);

		const glm::vec2 move = actions.GetVector("Move");
		transform.Position += (right * move.x + forward * move.y + up * actions.GetAxis("Lift")) * speed;

		// A distance already, so without the time
		const glm::vec2 look = actions.GetVector("Look") * m_LookSensitivity;
		if (look != glm::vec2(0.0f))
		{
			transform.Rotation.y -= look.x;
			transform.Rotation.x = glm::clamp(transform.Rotation.x - look.y, -1.5f, 1.5f);  // Positive turns the camera down
		}

		const float zoom = actions.GetVector("Zoom").y;
		if (zoom != 0.0f)
			lens.FOV = glm::clamp(lens.FOV - zoom * 2.0f, 10.0f, 90.0f);
	}

	// The others visit the entities that have all the components in their view, in no special order.
	// They only ask for a Transform, so they also move lights and cameras (Chapter 52)
	static void UpdateSpin(VizEngine::Scene& scene, float deltaTime)
	{
		for (auto [entity, transform, spin] : scene.GetRegistry().view<VizEngine::Transform, Spin>().each())
			transform.Rotation.y += spin.Speed * deltaTime;
	}

	static void UpdateHover(VizEngine::Scene& scene, float deltaTime)
	{
		for (auto [entity, transform, hover] : scene.GetRegistry().view<VizEngine::Transform, Hover>().each())
		{
			hover.Time += hover.Speed * deltaTime;

			// From 0 up to Height and back, never below the start
			const float offset = hover.Height * (0.5f - 0.5f * std::cos(hover.Time));

			// Add only the change, so that the panel can still move the object
			transform.Position.y += offset - hover.Offset;
			hover.Offset = offset;
		}
	}

	static void UpdateBlink(VizEngine::Scene& scene, float deltaTime)
	{
		for (auto [entity, blink] : scene.GetRegistry().view<Blink>().each())
		{
			blink.Time += deltaTime;
			if (blink.Time < blink.Interval) continue;

			blink.Time = 0.0f;
			scene.SetEnabled(entity, !scene.IsEnabled(entity));
		}
	}

	// Speed and height grow in small steps, so the result depends on the length of a step (Chapter 63b)
	void UpdateBounce(float deltaTime, bool inFixedSteps)
	{
		for (auto [entity, transform, bounce] : m_Scene.GetRegistry().view<VizEngine::Transform, Bounce>().each())
		{
			if (bounce.InFixedSteps != inFixedSteps) continue;

			// In a fixed step too, each press counts once (Chapter 64)
			if (VizEngine::Engine::Get().GetActions().IsPressed("Jump"))
				bounce.Velocity += 4.0f;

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
	static void UpdateLookAt(VizEngine::Scene& scene, float)
	{
		auto& registry = scene.GetRegistry();
		for (auto [entity, transform, lookAt] : registry.view<VizEngine::Transform, LookAt>().each())
		{
			// The target can be deleted at any time. valid() also knows null
			if (!registry.valid(lookAt.Target) || !registry.all_of<VizEngine::WorldTransform>(lookAt.Target)) continue;

			// Into the space in which our own Transform is: that of the parent
			glm::vec4 target = glm::vec4(registry.get<VizEngine::WorldTransform>(lookAt.Target).GetPosition(), 1.0f);
			const entt::entity parent = scene.GetParent(entity);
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
			registry.emplace<VizEngine::MeshRenderer>(entity, VizEngine::Assets::GetMesh("builtin/cube")).Surface = GetMaterial("brick");
		}

		const int side = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(m_GridCubeCount))));
		int i = 0;
		for (auto [entity, transform] : registry.view<VizEngine::Transform, GridCube>().each())
		{
			const float x = static_cast<float>(i % side) - (side - 1) * 0.5f;
			const float z = static_cast<float>(i / side) - (side - 1) * 0.5f;
			transform.Position = glm::vec3(3.0f * x, -1.6f, 3.0f * z);  // Out of the sea, but below the terrace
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
	VizEngine::SceneRenderer* m_SceneRenderer = nullptr;  // Belongs to the engine (Chapter 65b)

	// The one of the engine. It stays the same object when another scene is loaded (Chapter 65)
	VizEngine::Scene& m_Scene = GetRuntime().GetScene();

	int m_SmallLightCount = 0;         // Chapter 46: stress test for Forward+
	float m_SmallLightRange = 2.5f;
	int m_GridCubeCount = 0;           // Chapter 62

	// Second view (Chapter 67)
	bool m_ShowSecondView = false;
	entt::entity m_SecondCamera = entt::null;  // Null: the one of the window
	int m_SecondPath = 0;                      // 0: the one from the settings
	VizEngine::RenderView* m_SecondView = nullptr;  // Belongs to the engine

	// Shadow map, normals, occlusion and other textures (Chapter 50)
	bool m_ShowDebugViews = false;

	// Debug drawing (Chapter 61)
	bool m_ShowShapes = true;      // Of the selected entity
	bool m_ShowAllShapes = false;  // Of all lights and cameras

	// Switches for experiments. What the sky looks like is in the scene (Chapter 58b)
	bool m_ShowSkybox = true;
	bool m_UseIBL = true;

	// Outlines
	bool m_EnableOutlines = true;
	VizEngine::OutlineLook m_Outline;  // Chapter 71

	// Runtime state
	float m_LongFrame = 0.0f;          // Seconds, for the panel Time (Chapter 63)
	float m_LongFrameGameTime = 0.0f;

	// Fixed steps (Chapter 63b)
	entt::entity m_FrameBall = entt::null;
	entt::entity m_StepBall = entt::null;
	int m_SlowFrames = 0;  // Milliseconds of extra waiting in each frame
	bool m_ShowSpeed = false;

	entt::entity m_SelectedObject = entt::null;
	VizEngine::UUID m_SelectedID;  // Before another scene is loaded (Chapter 65)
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

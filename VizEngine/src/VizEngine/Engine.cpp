// VizEngine/src/VizEngine/Engine.cpp

#include "Engine.h"
#include "Application.h"
#include "Log.h"
#include "Events/Event.h"
#include "Events/KeyEvent.h"

#include "OpenGL/GLFWManager.h"
#include "OpenGL/Renderer.h"
#include "OpenGL/Shader.h"
#include "OpenGL/ErrorHandling.h"
#include "GUI/UIManager.h"
#include "Core/Assets.h"
#include "Core/ComponentRegistry.h"
#include "Core/Image.h"
#include "Core/Input.h"
#include "Core/Paths.h"
#include "Core/Prefab.h"
#include "Events/ApplicationEvent.h"
#include "Renderer/DebugDraw.h"
#include "Renderer/MaterialFactory.h"
#include "Renderer/RenderView.h"
#include "Renderer/SceneRenderer.h"
#include "Renderer/SceneState.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

namespace VizEngine
{
	Engine& Engine::Get()
	{
		static Engine instance;
		return instance;
	}

	// Chapter 73
	EngineConfig MakeConfig(const ProjectSettings& project)
	{
		EngineConfig config;
		config.Title = project.GetTitle();
		config.Width = static_cast<uint32_t>(project.Window.Width);
		config.Height = static_cast<uint32_t>(project.Window.Height);
		config.VSync = project.Window.VSync;
		config.Maximized = project.Window.Mode == ProjectWindow::Maximized;
		config.Fullscreen = project.Window.Mode == ProjectWindow::Fullscreen;
		config.Resizable = project.Window.Resizable;
		config.Icon = project.Icon;
		config.FullscreenKeys = true;
		return config;
	}

	bool Engine::Run(std::unique_ptr<Application> app, const EngineConfig& config)
	{
		if (!app)
		{
			VP_CORE_ERROR("Engine::Run called with null application!");
			return false;
		}

		m_App = app.get();  // Store raw pointer for event routing

		if (!Init(config))
		{
			VP_CORE_ERROR("Engine initialization failed!");
			m_App = nullptr;
			Shutdown();  // Frees what Init() created before it failed
			return false;
		}

		m_Running = true;
		m_Clock = GameClock();  // Before OnCreate(), which may start with a pause (Chapter 63)
		bool success = true;

		bool appCreated = false;
		try
		{
			// Application initialization
			m_SceneRuntime.SwitchScene(Paths::GetStartScene());  // Before OnCreate(), which can ask for another one (Chapter 65)
			app->OnCreate();
			appCreated = true;
			ComponentRegistry::ConnectHooks(m_SceneRuntime.GetScene().GetRegistry());  // OnCreate() has registered its components

			// Before the first scene, which needs the components of the game (Chapter 66d)
			const std::filesystem::path copies = config.HotReload ? Paths::GetUserFile(".game") : std::filesystem::path();  // Chapter 66e
			if (!Paths::GetGameLibrary().empty() && !m_Game.Load(Paths::GetGameLibrary(), copies))
				m_Running = success = !config.NeedsGame;  // The log says why
			m_WantsGame = false;  // Chapter 72j

			// The window can have another size than the application asked for, because of the settings
			// file or a scaled display. So tell the real size once (Chapter 55b)
			int width = 0, height = 0;
			glfwGetFramebufferSize(m_Window->GetWindow(), &width, &height);
			WindowResizeEvent sizeEvent(width, height);
			OnEvent(sizeEvent);

			double prevTime = glfwGetTime();
			double nextFileCheck = prevTime;

			// Main game loop
			while (success)
			{
				// The button of the window is a wish like Quit(). The application may refuse both (Chapter 67e)
				if (!m_Running || m_Window->WindowShouldClose())
				{
					if (app->CanQuit()) break;
					m_Running = true;
					m_Window->KeepOpen();
				}

				// Nobody is in a loop over the entities now. The time for loading is no time of the game (Chapter 65)
				if (SwitchScene())
					prevTime = glfwGetTime();

				// Waiting is no time of the game either (Chapter 67c)
				if (m_IdleWait > 0.0)
				{
					// Again and again, because Wayland also wakes us for messages that are no input
					m_HasNewEvent = false;
					const double end = glfwGetTime() + m_IdleWait;
					for (double rest = m_IdleWait; rest > 0.0 && !m_HasNewEvent; rest = end - glfwGetTime())
						m_Window->WaitEvents(rest);
					prevTime = glfwGetTime();
				}

				// Delta time calculation
				double currentTime = glfwGetTime();
				m_DeltaTime = static_cast<float>(currentTime - prevTime);
				prevTime = currentTime;

				m_CPUTimer.Begin("Update");  // Chapter 62

				// Poll events first (fresh input for this frame)
				m_Window->PollEvents();

				// Between two frames, so that nobody is drawing with what we replace (Chapter 57)
				std::string text;  // What the application does not want to lose (Chapter 67f)
				const auto keep = [&] { text = app->KeepScene(); };
				bool isReloaded = std::exchange(m_WantsReload, false);  // Chapter 71f
				if (isReloaded)
					m_Game.LoadAgain(keep);
				if (m_WantsGame && app->CanReloadGame())  // Chapter 72j
				{
					m_WantsGame = false;
					keep();
					m_Game.Load(Paths::GetGameLibrary(), copies);  // If it fails, the log says why
					isReloaded = true;
				}
				if (config.HotReload && currentTime >= nextFileCheck)
				{
					nextFileCheck = currentTime + 0.25;
					Shader::ReloadChanged();
					Assets::ReloadChanged();
					m_Actions.ReloadChanged();  // Chapter 64
					if (!isReloaded && app->CanReloadGame())  // Chapter 71f
						isReloaded = m_Game.ReloadChanged(keep);  // Chapter 66e
				}
				if (isReloaded)
				{
					// At once, or the next picture would be empty. The scene that was open, and not
					// the one that VP_GAME() asks for: that is where a new game starts. Also without a game,
					// or an editor would save an empty scene over the file (Chapter 67e)
					if (!text.empty() || !m_SceneRuntime.GetScenePath().empty())
						m_SceneRuntime.RestoreScene(std::move(text), m_SceneRuntime.GetScenePath());
					SwitchScene();
					prevTime = glfwGetTime();
				}

				// Input phase
				m_Window->ProcessInput();
				m_Clock.Advance(m_DeltaTime);  // After the input, so that a key for the pause acts at once (Chapter 63)
				m_CPUTimer.End();

				m_CPUTimer.Begin("Interface");
				m_UIManager->BeginFrame();

				// Only now ImGui knows whether it needs the keyboard and the mouse (Chapter 64)
				m_Actions.Update({ m_Clock.GetUnscaledDelta(), m_Clock.GetDelta() > 0.0f,
					m_UIManager->WantsKeyboard(), m_UIManager->WantsMouse(), InputActions::ReadDevice });
				m_CPUTimer.End();

				// None, one or several, so that they keep up with the time of the game (Chapter 63b)
				m_CPUTimer.Begin("Fixed steps");
				RunGame([&]  // Chapter 71f
				{
					m_SceneRuntime.SwitchBehaviours(&m_CPUTimer);  // Chapter 66
					while (m_Clock.TakeStep())
					{
						DebugDraw::BeginStep();
						m_Actions.BeginStep();
						m_SceneRuntime.GetScene().BeginStep();
						app->OnFixedUpdate(static_cast<float>(GameClock::StepTime));
						m_SceneRuntime.RunSystems(Phase::FixedStep, static_cast<float>(GameClock::StepTime), &m_CPUTimer);  // Chapter 65
						m_SceneRuntime.GetScene().EndStep();
					}
				});
				DebugDraw::EndSteps();
				m_Actions.EndSteps();
				m_CPUTimer.End();

				// Application hooks
				m_CPUTimer.Begin("Update");
				app->OnUpdate(m_Clock.GetDelta());
				RunGame([&] { m_SceneRuntime.Update(m_Clock.GetDelta(), m_Clock.GetStepFraction(), &m_CPUTimer); });  // Chapter 65
				m_CPUTimer.End();

				m_CPUTimer.Begin("Drawing");
				const bool isDrawn = DrawScene();  // Chapter 65b
				if (isDrawn)
					DebugDraw::Clear();  // Not at the end: lines from OnImGuiRender() wait for the next picture (Chapter 61)
				app->OnRender();
				if (!isDrawn)
					DebugDraw::Clear();  // An application with a renderer of its own has drawn them now
				m_CPUTimer.End();

				m_CPUTimer.Begin("Interface");
				app->OnImGuiRender();

				// Present phase
				m_UIManager->Render();
				m_CPUTimer.End();

				m_CPUTimer.Begin("Waiting for screen");
				m_Window->SwapBuffers();
				m_CPUTimer.End();
				Input::EndFrame();  // Reset scroll delta for next frame
				m_CPUTimer.EndFrame();
			}
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("Exception in engine loop: {}", e.what());
			success = false;
		}
		catch (...)
		{
			VP_CORE_ERROR("Unknown exception in engine loop");
			success = false;
		}

		// Application cleanup: runs once, after a normal exit and after an exception.
		// Each part has its own try block, because Shutdown() must run even if OnDestroy() throws
		const auto cleanUp = [&success](const char* name, const auto& function)
		{
			try
			{
				function();
			}
			catch (const std::exception& e)
			{
				VP_CORE_ERROR("Exception in {}: {}", name, e.what());
				success = false;
			}
			catch (...)
			{
				VP_CORE_ERROR("Unknown exception in {}", name);
				success = false;
			}
		};
		if (appCreated)
		{
			// The behaviours first, because they can use the application (Chapter 66)
			cleanUp("OnDestroy of a behaviour", [&] { m_SceneRuntime.GetScene().EndBehaviours(); });
			cleanUp("OnDestroy", [&] { app->OnDestroy(); });
		}

		// Only after a normal end: the settings may be the reason for the failure (Chapter 55b)
		if (success)
			SaveSettings(Paths::GetUserFile(".settings.json"), m_Settings, m_DefaultSettings);

		// Nothing from the game may be left when its library goes (Chapter 66d). The renderer keeps the maps
		// of the last sky, and shaders that the game has given to it
		m_SceneRenderer.reset();
		m_Game.Unload();

		// Before the application, because the systems use its members (Chapter 65)
		m_SceneRuntime.Clear();

		// Destroy the application while the OpenGL context still exists: its shaders, textures and
		// buffers call glDelete* in their destructors
		m_App = nullptr;
		app.reset();

		Shutdown();
		return success;
	}

	bool Engine::SwitchScene()
	{
		bool isNew = false;
		RunGame([&] { isNew = m_SceneRuntime.LoadWantedScene(); });  // The old behaviours end (Chapter 71f)
		if (!isNew) return false;

		// Both lists. In a pause, the lines of the last fixed step would stay in the new scene
		DebugDraw::Clear();
		DebugDraw::BeginStep();
		DebugDraw::EndSteps();

		ForgetLastFrames();  // Chapter 67

		ShowMissingPrefabs(m_SceneRuntime.GetScene());
		m_App->OnSceneLoaded(m_SceneRuntime.GetScene());

		// After loading, so that what both scenes use stays in memory
		Assets::RemoveUnused();
		return true;
	}

	bool Engine::RunGame(const std::function<void()>& function)
	{
		// Only the text goes on. The exception can belong to the library of the game, which may be unloaded next
		std::string fault;
		try
		{
			function();
			return true;
		}
		catch (const std::exception& e) { fault = e.what(); }
		catch (...) { fault = "Unknown exception"; }
		if (!m_App->OnGameFault(fault)) throw std::runtime_error(fault);
		return false;
	}

	void Engine::LoadGame(const std::filesystem::path& library)
	{
		Paths::SetGameLibrary(library);
		m_WantsGame = true;
	}

	SceneRenderer& Engine::GetSceneRenderer()
	{
		VP_CORE_ASSERT(m_Window, "Engine not initialized or already shut down!");
		if (!m_SceneRenderer)
		{
			m_SceneRenderer = std::make_unique<SceneRenderer>();
			m_SceneRenderer->SetCPUTimer(&m_CPUTimer);
			m_SceneRenderer->ApplyGraphics(m_Settings.Graphics);
		}
		return *m_SceneRenderer;
	}

	RenderView& Engine::GetWindowView()
	{
		VP_CORE_ASSERT(m_WindowView, "Engine not initialized or already shut down!");
		return *m_WindowView;
	}

	RenderView& Engine::AddView(const std::string& name, int width, int height, ExtraScene* source)
	{
		VP_CORE_ASSERT(m_Window, "Engine not initialized or already shut down!");
		RenderView& view = *m_Views.emplace_back(std::make_unique<RenderView>(name, width, height, false));
		view.Source = source;
		return view;
	}

	void Engine::RemoveView(RenderView& view)
	{
		const auto found = std::find_if(m_Views.begin(), m_Views.end(), [&](const auto& other) { return other.get() == &view; });
		if (found == m_Views.end()) return;

		// Not at once: a panel of this frame can still show the picture, and ImGui draws it at the end
		m_RemovedViews.push_back(std::move(*found));
		m_Views.erase(found);
	}

	ExtraScene& Engine::AddScene(const std::string& name)
	{
		VP_CORE_ASSERT(m_Window, "Engine not initialized or already shut down!");
		return *m_ExtraScenes.emplace_back(std::make_unique<ExtraScene>(name));
	}

	void Engine::RemoveScene(ExtraScene& scene)
	{
		std::vector<RenderView*> views;
		for (const auto& view : m_Views)
			if (view->Source == &scene) views.push_back(view.get());
		for (RenderView* view : views)
			RemoveView(*view);
		std::erase_if(m_ExtraScenes, [&](const auto& other) { return other.get() == &scene; });
	}

	void Engine::ForgetLastFrames()
	{
		const auto forget = [](RenderView& view)
		{
			view.ForgetLastFrame();
			view.Selected.clear();
			view.Pointed = entt::null;
			view.ForgetQuestion();
		};
		forget(*m_WindowView);
		for (const auto& view : m_Views)
			forget(*view);
	}

	void Engine::RenewSceneRenderer()
	{
		ForgetLastFrames();  // They show the old game (Chapter 67)
		for (const auto& extra : m_ExtraScenes)  // Also the lists for components of the game (Chapter 72b)
		{
			extra->Contents.Clear();
			extra->Contents.Renew();
		}
		if (!m_SceneRenderer) return;

		// Only mistakes: more than 50 lines on textures and framebuffers would hide what happens to the game
		const auto level = Log::GetCoreLogger()->level();
		Log::SetCoreLogLevel(Log::LogLevel::Warn);

		std::unique_ptr<SceneRenderer> old = std::move(m_SceneRenderer);
		std::swap(*old, GetSceneRenderer());  // Which creates a new one, because there is none
		std::swap(old, m_SceneRenderer);
		old.reset();

		Log::GetCoreLogger()->set_level(level);
	}

	bool Engine::DrawScene()
	{
		// Without a camera, the window is black
		const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		m_Renderer->Clear(black);

		// The UI of the last frame has been drawn, so nobody shows them any more (Chapter 67)
		m_RemovedViews.clear();

		// A minimized window has no area, so there is nothing to draw
		RenderView& window = *m_WindowView;
		glfwGetFramebufferSize(m_Window->GetWindow(), &window.Width, &window.Height);

		Scene& scene = m_SceneRuntime.GetScene();
		const entt::entity camera = scene.GetActiveCamera();
		const bool hasCamera = m_SceneInWindow && camera != entt::null && scene.GetRegistry().all_of<WorldTransform, CameraLens>(camera);
		if (hasCamera && window.Width > 0 && window.Height > 0)
			window.ActiveCamera = scene.GetCamera(camera, static_cast<float>(window.Width) / static_cast<float>(window.Height));

		// The window last, so that OnRender() finds its framebuffer and its viewport (Chapter 67)
		const auto getViews = [this](const ExtraScene* source)
		{
			std::vector<RenderView*> views;
			for (const auto& view : m_Views)
				if (view->Source == source) views.push_back(view.get());
			return views;
		};
		const auto hasCameras = [](const std::vector<RenderView*>& views)
		{
			return std::any_of(views.begin(), views.end(), [](const RenderView* view) { return view->ActiveCamera.has_value(); });
		};

		// The other scenes before the active one (Chapter 72b)
		for (const auto& extra : m_ExtraScenes)
		{
			const std::vector<RenderView*> views = getViews(extra.get());
			if (!hasCameras(views)) continue;
			extra->Contents.UpdateWorldTransforms();
			GetSceneRenderer().Render(extra->Contents, views, *m_Renderer, &extra->State);
		}

		std::vector<RenderView*> views = getViews(nullptr);
		views.push_back(&window);

		// An application that draws everything itself needs no renderer from us
		if (m_SceneRenderer || hasCameras(views))
		{
			SceneRenderer& sceneRenderer = GetSceneRenderer();
			sceneRenderer.SetTime(m_Clock.GetTime());
			sceneRenderer.Render(scene, views, *m_Renderer);
		}
		// Also those of a view that had no picture, or they would become more and more (Chapter 71b)
		for (RenderView* view : views)
			view->Lines.Clear();
		return hasCamera;
	}

	void Engine::Quit()
	{
		m_Running = false;
	}

	GLFWManager& Engine::GetWindow()
	{
		VP_CORE_ASSERT(m_Window, "Engine not initialized or already shut down!");
		return *m_Window;
	}

	Renderer& Engine::GetRenderer()
	{
		VP_CORE_ASSERT(m_Renderer, "Engine not initialized or already shut down!");
		return *m_Renderer;
	}

	UIManager& Engine::GetUIManager()
	{
		VP_CORE_ASSERT(m_UIManager, "Engine not initialized or already shut down!");
		return *m_UIManager;
	}

	bool Engine::Init(const EngineConfig& config)
	{
		// Guard against double initialization
		if (m_Window)
		{
			VP_CORE_WARN("Engine::Init called while already initialized!");
			return true;
		}

		VP_CORE_INFO("Initializing Engine...");

		// The application chooses the defaults, the file of the user replaces them (Chapter 55b)
		m_DefaultSettings.Window = { static_cast<int>(config.Width), static_cast<int>(config.Height), config.VSync, config.Maximized, config.Fullscreen };
		m_DefaultSettings.Graphics = config.Graphics;
		m_Settings = m_DefaultSettings;
		LoadSettings(Paths::GetUserFile(".settings.json"), m_Settings);
		const bool graphicsDebug = m_Settings.DebugContext.value_or(config.GraphicsDebug);

		// Create window
		try
		{
			m_Window = std::make_unique<GLFWManager>(
				m_Settings.Window.Width,
				m_Settings.Window.Height,
				config.Title.c_str(),
				graphicsDebug,
				m_Settings.Window.Maximized
			);
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("Failed to create window: {}", e.what());
			return false;
		}
		catch (...)
		{
			VP_CORE_ERROR("Failed to create window: Unknown error");
			return false;
		}

		// Chapter 73
		if (!config.Resizable)
			m_Window->SetResizable(false);
		if (!config.Icon.empty())
			m_Window->SetIcon(Image::Read(Paths::Resolve(config.Icon)));
		m_HasFullscreenKeys = config.FullscreenKeys;

		// Initialize GLAD
		if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
		{
			VP_CORE_ERROR("Failed to initialize GLAD");
			return false;
		}

		// First of all the debug output, so that it sees every call after this one (Chapter 54)
		if (graphicsDebug)
			ErrorHandling::HandleErrors(config.BreakOnGraphicsError);

		// We only asked for a debug context. This is what we got
		GLint contextFlags = 0;
		glGetIntegerv(GL_CONTEXT_FLAGS, &contextFlags);
		m_HasDebugContext = (contextFlags & GL_CONTEXT_FLAG_DEBUG_BIT) != 0;

		// The first thing to look at in the log of another computer
		m_GraphicsCard = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
		m_GraphicsDriver = std::string("OpenGL ") + reinterpret_cast<const char*>(glGetString(GL_VERSION));
		VP_CORE_INFO("{}", m_GraphicsDriver);
		VP_CORE_INFO("GPU: {}, debug context: {}", m_GraphicsCard, m_HasDebugContext ? "yes" : "no");

		m_Window->SetFullscreen(m_Settings.Window.Fullscreen);  // Before the VSync, which some drivers keep for each screen (Chapter 73)
		SetVSync(m_Settings.Window.VSync);

		// OpenGL state setup
		glEnable(GL_DEPTH_TEST);
		glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);  // Filter across cubemap face edges

		// Wire event callback
		m_Window->SetEventCallback([this](Event& e) {
			OnEvent(e);
		});

		// Create subsystems
		m_UIManager = std::make_unique<UIManager>(m_Window->GetWindow());
		m_Renderer = std::make_unique<Renderer>();
		m_SceneInWindow = config.SceneInWindow;  // Chapter 67b
		m_WindowView = std::make_unique<RenderView>("Window", 0, 0, true);  // DrawScene() sets the size (Chapter 67)
		m_Actions.Load(Paths::Resolve("assets/input.json"));  // Chapter 64

		VP_CORE_INFO("Engine initialized successfully");
		return true;
	}

	void Engine::SetTitle(const std::string& title)
	{
		GetWindow().SetTitle(title);
	}

	void Engine::SetVSync(bool enable)
	{
		m_Settings.Window.VSync = enable;

		// Wait for 1 screen refresh per swap, or 0 to swap immediately
		glfwSwapInterval(enable ? 1 : 0);
	}

	// Chapter 73
	void Engine::SetFullscreen(bool enable)
	{
		m_Settings.Window.Fullscreen = enable;  // First, because the window reports its new size at once
		GetWindow().SetFullscreen(enable);
	}

	void Engine::ResetSettings()
	{
		m_Settings = m_DefaultSettings;
		SetFullscreen(m_Settings.Window.Fullscreen);
		SetVSync(m_Settings.Window.VSync);
		glfwRestoreWindow(m_Window->GetWindow());  // A maximized window has no size of its own
		glfwSetWindowSize(m_Window->GetWindow(), m_Settings.Window.Width, m_Settings.Window.Height);
	}

	// Keeps the size for the next start. Not the one of the event: on a scaled display that is
	// the framebuffer, which is larger, so the window would grow with every start
	void Engine::RememberWindowSize()
	{
		if (m_Settings.Window.Fullscreen || m_Window->IsFullscreen())
			return;  // This is the size of the screen (Chapter 73)

		int width = 0, height = 0;
		glfwGetWindowSize(m_Window->GetWindow(), &width, &height);

		// A minimized window can have the size 0
		if (std::min(width, height) < WindowSettings::MinSize)
			return;

		// A maximized one has the size of the screen. Keep the one from before (Chapter 67c)
		m_Settings.Window.Maximized = glfwGetWindowAttrib(m_Window->GetWindow(), GLFW_MAXIMIZED) == GLFW_TRUE;
		if (m_Settings.Window.Maximized)
			return;

		m_Settings.Window.Width = width;
		m_Settings.Window.Height = height;
	}

	void Engine::OnEvent(Event& e)
	{
		m_HasNewEvent = true;  // Chapter 67c

		if (e.GetEventType() == EventType::WindowResize)
		{
			RememberWindowSize();
		}

		// Before everybody else, and the game does not hear of this Enter (Chapter 73)
		if (m_HasFullscreenKeys && e.GetEventType() == EventType::KeyPressed)
		{
			const auto& pressed = static_cast<KeyPressedEvent&>(e);
			const auto isHeld = [this](int key) { return glfwGetKey(m_Window->GetWindow(), key) == GLFW_PRESS; };
			if (pressed.GetKeyCode() == KeyCode::Enter && (isHeld(GLFW_KEY_LEFT_ALT) || isHeld(GLFW_KEY_RIGHT_ALT)))
			{
				Input::TakeKey(KeyCode::Enter);
				if (!pressed.IsRepeat())
					SetFullscreen(!m_Window->IsFullscreen());
				return;
			}
		}

		// Give ImGui first chance to handle events
		m_UIManager->OnEvent(e);

		// Only forward to application if not consumed
		if (!e.Handled && m_App)
		{
			m_App->OnEvent(e);
		}
	}

	void Engine::Shutdown()
	{
		VP_CORE_INFO("Shutting down Engine...");

		// Both keep their objects in static variables. Free them while the OpenGL context exists
		MaterialFactory::ClearCache();
		Assets::Clear();

		// Reset subsystems in reverse order of creation
		m_WindowView.reset();
		m_Views.clear();
		m_RemovedViews.clear();
		m_ExtraScenes.clear();
		m_SceneRenderer.reset();
		m_Renderer.reset();
		m_UIManager.reset();
		m_Window.reset();

		VP_CORE_INFO("Engine shutdown complete");
	}
}

#include "Engine.h"
#include "Application.h"
#include "Log.h"
#include "Events/Event.h"

#include "OpenGL/GLFWManager.h"
#include "OpenGL/Renderer.h"
#include "OpenGL/ErrorHandling.h"
#include "GUI/UIManager.h"
#include "Core/Input.h"
#include "Renderer/MaterialFactory.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>

namespace VizEngine
{
	Engine& Engine::Get()
	{
		static Engine instance;
		return instance;
	}

	void Engine::Run(std::unique_ptr<Application> app, const EngineConfig& config)
	{
		if (!app)
		{
			VP_CORE_ERROR("Engine::Run called with null application!");
			return;
		}

		m_App = app.get();  // Store raw pointer for event routing

		if (!Init(config))
		{
			VP_CORE_ERROR("Engine initialization failed!");
			m_App = nullptr;
			Shutdown();  // Frees what Init() created before it failed
			return;
		}

		m_Running = true;

		bool appCreated = false;
		try
		{
			// Application initialization
			app->OnCreate();
			appCreated = true;

			double prevTime = glfwGetTime();

			// Main game loop
			while (m_Running && !m_Window->WindowShouldClose())
			{
				// Delta time calculation
				double currentTime = glfwGetTime();
				m_DeltaTime = static_cast<float>(currentTime - prevTime);
				prevTime = currentTime;

				// Poll events first to get fresh input data
				m_Window->PollEvents();

				// Input phase (reads fresh state from callbacks)
				m_Window->ProcessInput();
				m_UIManager->BeginFrame();

				// Application hooks (scroll data is now current-frame)
				app->OnUpdate(m_DeltaTime);
				app->OnRender();
				app->OnImGuiRender();

				// Present phase
				m_UIManager->Render();
				m_Window->SwapBuffers();
				Input::EndFrame();  // Reset scroll delta for next frame
			}
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("Exception in engine loop: {}", e.what());
		}
		catch (...)
		{
			VP_CORE_ERROR("Unknown exception in engine loop");
		}

		// Application cleanup: runs once, after a normal exit and after an exception.
		// It has its own try block, because Shutdown() must run even if OnDestroy() throws
		if (appCreated)
		{
			try
			{
				app->OnDestroy();
			}
			catch (const std::exception& e)
			{
				VP_CORE_ERROR("Exception in OnDestroy: {}", e.what());
			}
			catch (...)
			{
				VP_CORE_ERROR("Unknown exception in OnDestroy");
			}
		}

		// Destroy the application while the OpenGL context still exists: its shaders, textures and
		// buffers call glDelete* in their destructors
		m_App = nullptr;
		app.reset();

		Shutdown();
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

		// Create window
		try
		{
			m_Window = std::make_unique<GLFWManager>(
				config.Width,
				config.Height,
				config.Title.c_str()
			);
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("Failed to create window: {0}", e.what());
			return false;
		}
		catch (...)
		{
			VP_CORE_ERROR("Failed to create window: Unknown error");
			return false;
		}

		// Initialize GLAD
		if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
		{
			VP_CORE_ERROR("Failed to initialize GLAD");
			return false;
		}

		// VSync: wait for 1 screen refresh per swap, or 0 to swap immediately
		glfwSwapInterval(config.VSync ? 1 : 0);

		// OpenGL state setup
		// Blending stays off by default: only transparent draws enable it, and they disable it again
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glEnable(GL_DEPTH_TEST);
		glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);  // Chapter 30: filter across cubemap face edges

		// Wire event callback
		m_Window->SetEventCallback([this](Event& e) {
			OnEvent(e);
		});

		// Create subsystems
		m_UIManager = std::make_unique<UIManager>(m_Window->GetWindow());
		m_Renderer = std::make_unique<Renderer>();

		// Enable OpenGL debug output
		ErrorHandling::HandleErrors();

		VP_CORE_INFO("Engine initialized successfully");
		return true;
	}

	void Engine::OnEvent(Event& e)
	{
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

		// The factory caches its shaders in static variables. Free them while the OpenGL context exists
		MaterialFactory::ClearCache();

		// Reset subsystems in reverse order of creation
		m_Renderer.reset();
		m_UIManager.reset();
		m_Window.reset();
		m_App = nullptr;

		VP_CORE_INFO("Engine shutdown complete");
	}
}

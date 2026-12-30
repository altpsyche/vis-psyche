// VizEngine/src/VizEngine/Engine.h
// Chapter 23: Engine and Game Loop — Engine singleton (game loop, subsystem owner).
// Chapter 25: Event System — routes window events to the application.
// Chapter 54: Debug and Release Builds — result of Run(), debug context.
// Chapter 55b: Settings and Quality Levels — loads the settings before the window, saves them at the end.
// Chapter 57: Hot Reload — looks for changed files a few times per second.
// Chapter 62: Bounds and Frustum Culling — measures the stages of a frame on the CPU.
// Chapter 63: Time — owns the clock of the game.
// Chapter 63b: Fixed Time Step — runs the fixed steps of each frame.
// Chapter 64: Input Actions — owns the actions.
// Chapter 65: Scene Runtime — owns the active scene and runs its systems.
// Chapter 65b: The Engine Draws — owns the renderer of the window and draws the active scene.
// Chapter 66: Behaviours — starts them before the fixed steps, and ends them before the application.
// Chapter 66d: The Game as a Library — loads the game before the first scene, and unloads it after the last frame.
// Chapter 66e: Reloading the Game — looks for a new build of the game too.
// Chapter 67: Views — owns the view of the window and all others, and draws them.
// Chapter 67b: The Editor Program — the window can stay without a picture of the scene.
// Chapter 67c: Preferences — waits between two frames on request.
// Chapter 67e: Scene Documents — the application can refuse to quit, and change the title of the window.
// Chapter 71f: Play Mode — an exception of the game goes to the application, which can also ask for the game to be loaded again.
// Chapter 72b: Previews — draws more scenes than the active one.
// Chapter 72j: Building the Code — a game can come later, and an editor also runs without one.
// Chapter 73: Project Settings — a configuration from the project file, fullscreen, and an icon.

#pragma once

#include <string>
#include <memory>
#include <cstdint>
#include <functional>
#include <vector>
#include "Core.h"
#include "Core/Settings.h"
#include "Core/CPUTimer.h"
#include "Core/GameClock.h"
#include "Core/GameLibrary.h"
#include "Core/InputActions.h"
#include "Core/SceneRuntime.h"

namespace VizEngine
{
	// Forward declarations
	class Application;
	class GLFWManager;
	class Renderer;
	class SceneRenderer;
	struct RenderView;
	struct ExtraScene;
	class UIManager;
	class Event;
	struct ProjectSettings;

	/**
	 * Configuration for the Engine.
	 * Pass to CreateApplication() to customize window and rendering settings.
	 * The settings file of the user comes after it and can replace Width, Height, VSync,
	 * GraphicsDebug and Graphics (Chapter 55b).
	 */
	struct EngineConfig
	{
		std::string Title = "VizPsyche";
		uint32_t Width = 800;
		uint32_t Height = 800;
		bool VSync = true;
		GraphicsSettings Graphics;  // Chapter 55b

		// Let OpenGL report mistakes (Chapter 54). A release build can switch it on too
#ifdef VP_DEBUG_BUILD
		bool GraphicsDebug = true;
#else
		bool GraphicsDebug = false;
#endif
		// Stop inside the wrong OpenGL call. Use it with a debugger, without one the program ends
		bool BreakOnGraphicsError = false;

		// Load shaders, textures, materials and input actions again when their files change (Chapter 57),
		// and the game after a new build (Chapter 66e)
		bool HotReload = true;

		// False for a program that shows the scene only in views of its own, such as an editor (Chapter 67b)
		bool SceneInWindow = true;

		// False for a program that goes on without the game if its library cannot be loaded (Chapter 72j)
		bool NeedsGame = true;

		// Chapter 73
		bool Maximized = false;
		bool Fullscreen = false;
		bool Resizable = true;
		std::string Icon;            // A picture, such as "assets/icon.png"
		bool FullscreenKeys = false;  // Alt+Enter goes to fullscreen and back
	};

	/** What a project wants. CreateApplication() gets it, and can still change it (Chapter 73). */
	VizEngine_API EngineConfig MakeConfig(const ProjectSettings& project);

	/**
	 * Engine singleton that owns the game loop and core subsystems.
	 * Separates engine infrastructure from game logic.
	 */
	class VizEngine_API Engine
	{
	public:
		/**
		 * Get the singleton instance.
		 * Uses Meyer's singleton pattern for thread-safe lazy initialization.
		 */
		static Engine& Get();

		// Non-copyable
		Engine(const Engine&) = delete;
		Engine& operator=(const Engine&) = delete;

		/**
		 * Run the game loop with the given application.
		 * @param app The application to run (ownership transferred via unique_ptr)
		 * @param config Engine configuration settings
		 * @return false if the engine could not start or an exception ended it (Chapter 54)
		 */
		bool Run(std::unique_ptr<Application> app, const EngineConfig& config = {});

		/**
		 * Request the engine to quit at the end of the current frame.
		 * The application can refuse it, see Application::CanQuit() (Chapter 67e).
		 */
		void Quit();

		// Subsystem accessors
		GLFWManager& GetWindow();
		Renderer& GetRenderer();
		UIManager& GetUIManager();

		/** For reports: the name of the graphics card, and "OpenGL" with the version of its driver (Chapter 73e). */
		const std::string& GetGraphicsCard() const { return m_GraphicsCard; }
		const std::string& GetGraphicsDriver() const { return m_GraphicsDriver; }
		CPUTimer& GetCPUTimer() { return m_CPUTimer; }  // Chapter 62
		GameClock& GetClock() { return m_Clock; }       // Chapter 63
		const InputActions& GetActions() const { return m_Actions; }  // Chapter 64, from assets/input.json
		SceneRuntime& GetSceneRuntime() { return m_SceneRuntime; }    // Chapter 65

		/**
		 * Call something that runs code of the game. An exception goes to Application::OnGameFault() (Chapter 71f).
		 * The engine does this in each frame. An editor needs it too, because deleting an entity calls OnDestroy().
		 * @return False if there was one
		 */
		bool RunGame(const std::function<void()>& function);

		/**
		 * Before the next frame, load the library of the game again, with the scene of Application::KeepScene() (Chapter 71f).
		 * As after a new build (Chapter 66e), but also if there is none. Without a library, only the scene comes again.
		 */
		void ReloadGame() { m_WantsReload = true; }

		/**
		 * Before the next frame, replace the game with another library, with the scene of Application::KeepScene() (Chapter 72j).
		 * From then on, its new builds come by themselves (Chapter 66e). In OnCreate(), it is the first game.
		 */
		void LoadGame(const std::filesystem::path& library);

		/**
		 * Draws the active scene into the window, through its active camera (Chapter 65b).
		 * The first call creates it, from OnCreate() on. An application only needs it to change settings.
		 * If the game is loaded again, it starts with the default ones, before OnSceneLoaded() (Chapter 66e).
		 */
		SceneRenderer& GetSceneRenderer();

		/**
		 * The picture in the window (Chapter 67). The engine sets its camera and its size.
		 */
		RenderView& GetWindowView();

		/**
		 * One more picture of the active scene, which ends in a texture (Chapter 67).
		 * It belongs to the engine. Give it a camera in each frame, from OnUpdate() or a system.
		 * @param source Another scene than the active one (Chapter 72b)
		 */
		RenderView& AddView(const std::string& name, int width, int height, ExtraScene* source = nullptr);

		/**
		 * The reference is invalid after this. A game that has added a view removes it at its end.
		 */
		void RemoveView(RenderView& view);

		/**
		 * An empty scene besides the active one, for a picture of something that is not in the game (Chapter 72b).
		 * It belongs to the engine. Only views show it, see AddView().
		 */
		ExtraScene& AddScene(const std::string& name);

		/** Its views go too. */
		void RemoveScene(ExtraScene& scene);

		/**
		 * Get the measured time (seconds) since the last frame. It ignores pause, scale and limit.
		 * For the time of the game, use GetClock() (Chapter 63).
		 */
		float GetDeltaTime() const { return m_DeltaTime; }

		/**
		 * True if the driver has given us a debug context (Chapter 54).
		 */
		bool HasDebugContext() const { return m_HasDebugContext; }

		/**
		 * The settings of the user (Chapter 55b). The engine saves them when the program ends.
		 */
		const Settings& GetSettings() const { return m_Settings; }

		/**
		 * To change the graphics settings. The engine only keeps them, so give them to
		 * SceneRenderer::ApplyGraphics() too.
		 */
		GraphicsSettings& GetGraphicsSettings() { return m_Settings.Graphics; }

		void SetTitle(const std::string& title);  // Of the window (Chapter 67e)
		void SetVSync(bool enable);
		void SetFullscreen(bool enable);  // Chapter 73

		/**
		 * Wait before each frame until something happens, but at most this long (Chapter 67c). 0: never wait.
		 * For programs in which nothing moves by itself. The clock of the game stands still while we wait.
		 */
		void SetIdleWait(double seconds) { m_IdleWait = seconds; }

		/**
		 * Back to the values of CreateApplication(), also for the size of the window.
		 */
		void ResetSettings();

		/**
		 * Handle an event from the window system.
		 * Routes to the application's OnEvent handler.
		 */
		void OnEvent(Event& e);

	private:
		Engine() = default;
		~Engine() = default;

		/**
		 * Initialize the engine and all subsystems.
		 * @return true if initialization succeeded
		 */
		bool Init(const EngineConfig& config);

		/**
		 * Shutdown the engine and clean up subsystems.
		 */
		void Shutdown();

		void RememberWindowSize();

		// Loads the scene that somebody has asked for (Chapter 65)
		bool SwitchScene();

		// Draws the active scene (Chapter 65b). False without a camera
		bool DrawScene();

		// What the views remember belongs to a scene that is gone (Chapter 67)
		void ForgetLastFrames();

		// Nothing from the game may be left when its library goes. A new renderer at the same address, because somebody can have a pointer to it (Chapter 66e)
		void RenewSceneRenderer();

		// Settings (Chapter 55b)
		Settings m_Settings;
		Settings m_DefaultSettings;

		// Subsystems
		std::unique_ptr<GLFWManager> m_Window;
		std::unique_ptr<Renderer> m_Renderer;
		std::unique_ptr<UIManager> m_UIManager;
		std::unique_ptr<SceneRenderer> m_SceneRenderer;  // Chapter 65b

		// Chapter 67
		std::unique_ptr<RenderView> m_WindowView;
		std::vector<std::unique_ptr<RenderView>> m_Views;
		std::vector<std::unique_ptr<RenderView>> m_RemovedViews;  // Until the UI has drawn their pictures
		std::vector<std::unique_ptr<ExtraScene>> m_ExtraScenes;   // Chapter 72b

		CPUTimer m_CPUTimer;  // Chapter 62
		GameClock m_Clock;    // Chapter 63
		InputActions m_Actions;  // Chapter 64

		// Not a pointer as above: an application can use it in its constructor, before Init() (Chapter 65)
		SceneRuntime m_SceneRuntime;
		// Chapter 66d. The renderer keeps the maps of the last sky, and shaders that the game has given to it
		GameLibrary m_Game{ m_SceneRuntime, [this] { RenewSceneRenderer(); } };

		Application* m_App = nullptr;  // Stored for event routing
		float m_DeltaTime = 0.0f;
		double m_IdleWait = 0.0;  // Seconds (Chapter 67c)
		bool m_HasNewEvent = false;  // Ends the wait
		bool m_WantsReload = false;  // Chapter 71f
		bool m_WantsGame = false;    // Chapter 72j
		bool m_Running = false;
		bool m_SceneInWindow = true;  // Chapter 67b
		bool m_HasDebugContext = false;
		std::string m_GraphicsCard;    // Chapter 73e
		std::string m_GraphicsDriver;
		bool m_HasFullscreenKeys = false;  // Chapter 73
	};
}

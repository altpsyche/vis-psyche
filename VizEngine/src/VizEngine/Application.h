// VizEngine/src/VizEngine/Application.h
// Chapter 4: DLL Architecture — Application base class with Run().
// Chapter 23: Engine and Game Loop — lifecycle hooks OnCreate, OnUpdate, OnRender, OnImGuiRender and OnDestroy.
// Chapter 25: Event System — OnEvent added.
// Chapter 63: Time — OnUpdate() gets game time.
// Chapter 63b: Fixed Time Step — OnFixedUpdate added.
// Chapter 65: Scene Runtime — OnSceneLoaded added.
// Chapter 65b: The Engine Draws — the scene is there before OnRender().
// Chapter 67e: Scene Documents — CanQuit added.
// Chapter 67f: Never Losing Work — KeepScene added.
// Chapter 71f: Play Mode — OnGameFault and CanReloadGame added.

#pragma once

#include <memory>
#include <string>
#include "Core.h"

namespace VizEngine
{
	// Forward declarations
	struct EngineConfig;
	class Event;
	class Scene;

	/**
	 * Base class for game applications.
	 * Inherit from this class and override lifecycle methods to implement your game.
	 */
	class VizEngine_API Application
	{
	public:
		Application();
		virtual ~Application();

		// Non-copyable
		Application(const Application&) = delete;
		Application& operator=(const Application&) = delete;

		/**
		 * Called once before the game loop starts.
		 * Use for loading assets, creating the scene, and initial setup.
		 */
		virtual void OnCreate() {}

		/**
		 * Called when the engine has loaded a scene file: at the start, if the project file names a scene,
		 * and after each SceneRuntime::SwitchScene() that worked (Chapter 65).
		 * Use for entities that are not in the file. What OnCreate() adds to the scene is deleted by the loading.
		 */
		virtual void OnSceneLoaded(Scene& scene) { (void)scene; }

		/**
		 * Called for each fixed step, before OnUpdate(). In one frame, this can be never or several times.
		 * Use for what adds up small changes, such as speed and gravity (Chapter 63b).
		 * @param step Always GameClock::StepTime
		 */
		virtual void OnFixedUpdate(float step) { (void)step; }

		/**
		 * Called every frame.
		 * @param deltaTime Game time in seconds since the last frame: 0 in a pause, and never
		 * a large jump. For other times, see GameClock (Chapter 63).
		 * Use for game logic, camera controllers, physics updates.
		 */
		virtual void OnUpdate(float deltaTime) { (void)deltaTime; }

		/**
		 * Called every frame after the engine has drawn the active scene into the window (Chapter 65b).
		 * Use for drawing on top of it. Without a camera in the scene, the window is black.
		 */
		virtual void OnRender() {}

		/**
		 * Called every frame after OnRender.
		 * Use for ImGui panels and debug UI.
		 */
		virtual void OnImGuiRender() {}

		/**
		 * Called when an event occurs (window resize, input, etc.).
		 * Use EventDispatcher to handle specific event types.
		 * @param e The event to handle
		 */
		virtual void OnEvent(Event& e) { (void)e; }

		/**
		 * Called when the user closes the window, and after Engine::Quit() (Chapter 67e).
		 * @return False: the program goes on. It can ask the user something first, and then call Quit() again
		 */
		virtual bool CanQuit() { return true; }

		/**
		 * Called when there is a new build of the game, before the old one goes and the scene with it (Chapter 67f).
		 * @return A text from WriteSceneText(), if the scene has something that is not in its file. Empty: the file is enough
		 */
		virtual std::string KeepScene() { return ""; }

		/**
		 * Called when the game, and not the application, has thrown an exception (Chapter 71f).
		 * @param fault Who has thrown it, and its text
		 * @return False: the program ends. True: it goes on, and what has thrown is not repeated in this frame
		 */
		virtual bool OnGameFault(const std::string& fault) { (void)fault; return false; }

		/**
		 * Called a few times per second (Chapter 71f).
		 * @return False: a new build of the game has to wait
		 */
		virtual bool CanReloadGame() { return true; }

		/**
		 * Called once after the game loop ends.
		 * Use for cleanup (though RAII handles most cases).
		 */
		virtual void OnDestroy() {}
	};

	/**
	 * Factory function implemented by client applications.
	 * @param config Engine configuration that the application can modify.
	 * @return A new Application instance (ownership transferred via unique_ptr).
	 */
	std::unique_ptr<Application> CreateApplication(EngineConfig& config);
}

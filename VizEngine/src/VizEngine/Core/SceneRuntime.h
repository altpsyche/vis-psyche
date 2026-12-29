// VizEngine/src/VizEngine/Core/SceneRuntime.h
// Chapter 65: Scene Runtime — the active scene, and the systems that run in each frame.
// Chapter 66: Behaviours — starts them, and runs them before the systems.
// Chapter 66b: Messages — the scene has to know that the game is stopped.
// Chapter 66c: Timers and Coroutines — what waits in a behaviour goes on before its update.
// Chapter 67e: Scene Documents — a scene can also come from a text.
// Chapter 71f: Play Mode — an exception says which behaviour or system it comes from.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Scene.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace VizEngine
{
	class CPUTimer;

	// When a system runs. Inside a phase, systems run in the order in which they were added
	enum class Phase
	{
		FixedStep,  // Never, once or several times per frame, always with the same time (Chapter 63b)
		Update,     // Once per frame
		LateUpdate  // After the world transforms, before the picture. Only read here: what moves now is seen a frame later
	};

	// For tools such as the camera of an editor: the system also runs while the game is stopped
	inline constexpr bool RunWhenStopped = true;

	struct System
	{
		std::string Name;
		Phase When = Phase::Update;
		std::function<void(Scene& scene, float deltaTime)> Run;
		bool WhenStopped = false;
		std::string Stage;    // Its name in the CPUTimer
		bool Enabled = true;  // For experiments
	};

	/**
	 * Owns the active scene and knows what happens to it in each frame. The engine has one.
	 *
	 * The game adds its logic as systems. What every scene needs is already there: smooth motion,
	 * the hour of the day, prefabs and world transforms.
	 */
	class VizEngine_API SceneRuntime
	{
	public:
		/** Always the same object. A switch only replaces what is in it. */
		Scene& GetScene() { return m_Scene; }

		/** The file that the scene comes from, such as "assets/scenes/street.scene". Empty without one. */
		const std::string& GetScenePath() const { return m_ScenePath; }

		/**
		 * Ask for another scene. The engine loads it before the next frame, so a system can call this
		 * in the middle of a loop. Then it calls Application::OnSceneLoaded().
		 * The last request counts. If the file is missing or broken, the old scene stays.
		 */
		void SwitchScene(const std::string& path) { RestoreScene("", path); }

		/**
		 * The same with a text from WriteSceneText() instead of a file (Chapter 67e).
		 * @param path What GetScenePath() says afterwards. Empty for a scene that has no file yet
		 */
		void RestoreScene(std::string text, const std::string& path)
		{
			m_WantedText = std::move(text);
			m_WantedPath = path;
		}

		/** After the scene has been saved under another name (Chapter 67e). */
		void SetScenePath(const std::string& path) { m_ScenePath = path; }

		/**
		 * Add game logic. Not from inside a system.
		 * @param name Each system needs its own
		 */
		void AddSystem(const std::string& name, Phase phase, std::function<void(Scene& scene, float deltaTime)> run,
			bool whenStopped = false);

		/** To show them, and to switch them on and off. */
		std::vector<System>& GetSystems() { return m_Systems; }

		/**
		 * While the game is stopped, its systems do not run at all. The scene stays as it is, and is still drawn.
		 * In a pause (Chapter 63), they run with a time of 0.
		 */
		void SetRunning(bool running) { m_Scene.SetRunning(running); }
		bool IsRunning() const { return m_Scene.IsRunning(); }

		/** False: show the last fixed step, and nothing between two steps (Chapter 63b). */
		void SetSmoothMotion(bool smooth) { m_SmoothMotion = smooth; }
		bool GetSmoothMotion() const { return m_SmoothMotion; }

		// For Engine::Run()

		/** @return True if there is a new scene now */
		bool LoadWantedScene();

		/**
		 * Start the behaviours that are new, and switch those on or off whose Enabled or entity has changed (Chapter 66).
		 * One of the two points of a frame is before the fixed steps, the other one is in Update().
		 */
		void SwitchBehaviours(CPUTimer* timer = nullptr);

		/** First the behaviours, each one after what waits in it (Chapter 66c), then the systems. */
		void RunSystems(Phase phase, float deltaTime, CPUTimer* timer = nullptr);

		/** Everything between the input and the picture, except for the fixed steps. */
		void Update(float deltaTime, float stepFraction, CPUTimer* timer = nullptr);

		/** Forget everything, while the OpenGL context still exists. */
		void Clear();

	private:
		void RunBehaviours(Phase phase, float deltaTime, CPUTimer* timer);

		Scene m_Scene;
		std::string m_ScenePath;
		std::string m_WantedPath;
		std::string m_WantedText;  // Empty: read the file
		std::vector<System> m_Systems;
		bool m_SmoothMotion = true;
	};
}

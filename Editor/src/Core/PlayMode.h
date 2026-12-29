// Editor/src/Core/PlayMode.h
// Chapter 71f: Play Mode — starts the game in the open scene, and brings the scene back afterwards.

#pragma once

#include "Selection.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/GameClock.h>
#include <VizEngine/Core/SceneRuntime.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace Editor
{
	struct PlayOptions
	{
		enum NewBuildChoice { StartAgain, Stop, Wait };
		int NewBuild = StartAgain;   // What a new build of the game does while it plays
		bool StopAtError = false;    // Otherwise the game stands still, and everything can be looked at
		bool FreshLibrary = true;    // Static variables are new in each play, as in the player
		bool ClearConsole = false;
		bool ShowFrame = true;
	};

	enum class PlayState
	{
		Editing,
		Starting,  // Until another scene than the open one is there
		Playing,
		Held,
		Broken,    // Held for good, because the game has thrown an exception
		Stopping   // Until the scene from before the start is there again
	};

	/** What the editor has before the start, and gets back. */
	struct BeforePlay
	{
		std::string Text;       // The scene
		std::string Path;       // The game can open other scenes
		std::string Materials;  // For Assets::ReadChangedMaterials()
		Selection Selected;
	};

	/**
	 * The game plays in the scene that is open, not in a copy. The text of the scene is the way back.
	 */
	class PlayMode
	{
	public:
		PlayOptions Options;
		float Speed = 1.0f;

		/** @param reload Loads the library of the game again, and then the scene of KeepScene(). See Engine::ReloadGame() */
		PlayMode(VizEngine::SceneRuntime& runtime, VizEngine::GameClock& clock, std::function<void()> reload)
			: m_Runtime(runtime), m_Clock(clock), m_Reload(std::move(reload)) {}

		PlayState GetState() const { return m_State; }
		bool IsActive() const { return m_State != PlayState::Editing; }
		bool IsPlaying() const { return m_State == PlayState::Playing; }
		bool CanStep() const { return m_State == PlayState::Playing || m_State == PlayState::Held; }

		/** @param scene Another one to begin with. Empty: the open one */
		void Start(BeforePlay before, const std::string& scene = "");
		void Hold(bool held);
		void Step();  // One frame of GameClock::StepTime. Holds a game that plays
		void Stop();

		/** After each frame of the game. */
		void EndFrame();

		/** @return True if the scene from before the start is there again */
		bool OnSceneLoaded();

		/** For Application::KeepScene(), while the game plays: a new build is there, or Stop() wants the library fresh. */
		std::string KeepScene();
		bool CanReloadGame() const { return !IsActive() || Options.NewBuild != PlayOptions::Wait; }

		/** The game has thrown an exception. */
		void OnFault();

		const BeforePlay& GetBefore() const { return m_Before; }

		/** After the stop: the scene to play again with because there is a new build. */
		bool TakeRestart(std::string& scene);

		/** Remember all values of these entities. They belong to the scene after the stop. */
		void Keep(const std::vector<entt::entity>& entities);

		/** After the stop. @return Those that have their values now. The others are not in the scene, because the game has made them */
		std::vector<entt::entity> ApplyKept();
		size_t GetKeptCount() const { return m_Kept.size(); }

		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		void Begin();

		VizEngine::SceneRuntime& m_Runtime;
		VizEngine::GameClock& m_Clock;
		std::function<void()> m_Reload;

		PlayState m_State = PlayState::Editing;
		BeforePlay m_Before;
		std::string m_FirstScene;
		bool m_IsStepping = false;
		bool m_StartsAgain = false;
		std::map<VizEngine::UUID, std::string> m_Kept;  // As text, because the entities go
	};
}

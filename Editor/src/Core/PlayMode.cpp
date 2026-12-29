// Editor/src/Core/PlayMode.cpp

#include "PlayMode.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentFile.h>

#include <utility>

namespace Editor
{
	using VizEngine::Assets;

	void PlayMode::Start(BeforePlay before, const std::string& scene)
	{
		if (IsActive()) return;
		m_Before = std::move(before);
		m_FirstScene = scene;
		m_Kept.clear();
		m_StartsAgain = false;
		if (scene.empty())
			Begin();
		else
		{
			m_State = PlayState::Starting;
			m_Runtime.SwitchScene(scene);
		}
	}

	void PlayMode::Begin()
	{
		m_State = PlayState::Playing;
		m_Clock = {};
		m_Clock.SetSpeed(Speed);
		m_Runtime.SetRunning(true);
	}

	void PlayMode::Hold(bool held)
	{
		if (!CanStep()) return;
		m_State = held ? PlayState::Held : PlayState::Playing;
		m_IsStepping = false;
		m_Clock.SetHeld(held);
		m_Runtime.SetRunning(!held);  // In a pause of the clock, all systems would run on with a time of 0
	}

	void PlayMode::Step()
	{
		if (!CanStep()) return;
		Hold(true);
		m_IsStepping = true;
		m_Clock.StepHeld();
		m_Runtime.SetRunning(true);
	}

	void PlayMode::EndFrame()
	{
		if (m_State == PlayState::Starting)
			Stop();  // The runtime has tried it before this frame, and OnSceneLoaded() did not come
		if (std::exchange(m_IsStepping, false))
			m_Runtime.SetRunning(false);
		if (IsActive())
			m_Clock.SetSpeed(Speed);
	}

	void PlayMode::Stop()
	{
		if (!IsActive() || m_State == PlayState::Stopping) return;
		m_State = PlayState::Stopping;
		m_IsStepping = false;
		m_Runtime.SetRunning(false);
		m_Runtime.SwitchScene("");  // The game may have asked for one in its last frame
		if (Options.FreshLibrary)
			m_Reload();
		else
			m_Runtime.RestoreScene(m_Before.Text, m_Before.Path);
	}

	std::string PlayMode::KeepScene()
	{
		if (m_State != PlayState::Stopping)  // A new build
		{
			m_StartsAgain = Options.NewBuild == PlayOptions::StartAgain;
			m_State = PlayState::Stopping;
			m_IsStepping = false;
			m_Runtime.SetRunning(false);
		}
		m_Runtime.SetScenePath(m_Before.Path);
		return m_Before.Text;
	}

	void PlayMode::OnFault()
	{
		m_IsStepping = false;
		m_Runtime.SetRunning(false);
		if (m_State == PlayState::Stopping)
		{
			// An OnDestroy(), before the scene was read. All behaviours have ended now, so it works the second time
			m_Runtime.RestoreScene(m_Before.Text, m_Before.Path);
			return;
		}
		m_State = PlayState::Broken;
		m_Clock.SetHeld(true);
		m_Runtime.SwitchScene("");
		if (Options.StopAtError)
			Stop();
	}

	bool PlayMode::OnSceneLoaded()
	{
		if (m_State == PlayState::Starting)
			Begin();
		if (m_State != PlayState::Stopping) return false;

		// The scene shares them with its files, so its text does not have them
		for (const std::string& path : Assets::GetChangedMaterials()) Assets::RevertMaterials(path);
		Assets::ReadChangedMaterials(m_Before.Materials);
		m_Clock = {};
		m_State = PlayState::Editing;
		return true;
	}

	bool PlayMode::TakeRestart(std::string& scene)
	{
		scene = m_FirstScene;
		return std::exchange(m_StartsAgain, false);
	}

	void PlayMode::Keep(const std::vector<entt::entity>& entities)
	{
		VizEngine::Scene& scene = m_Runtime.GetScene();
		for (entt::entity entity : entities)
			m_Kept[scene.GetID(entity)] = VizEngine::ToJson(scene.GetRegistry(), entity);
	}

	std::vector<entt::entity> PlayMode::ApplyKept()
	{
		VizEngine::Scene& scene = m_Runtime.GetScene();
		std::vector<entt::entity> entities;
		for (const auto& [id, values] : std::exchange(m_Kept, {}))
		{
			const entt::entity entity = scene.Find(id);
			if (entity != entt::null && VizEngine::FromJson(values, scene.GetRegistry(), entity))
				entities.push_back(entity);
		}
		return entities;
	}

	void PlayMode::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Play Mode", Options)
			.Choice("New Build", &PlayOptions::NewBuild, { "Start Again", "Stop", "Wait" }).Help("What a new build of the game does while it plays. Wait: it is loaded after the stop")
			.Field("Stop at an Error", &PlayOptions::StopAtError).Help("Otherwise the game stands still, and you can look at everything")
			.Field("Fresh Library", &PlayOptions::FreshLibrary).Help("Load the library of the game again after each stop. Its static variables are new then, as in the player")
			.Field("Clear the Console", &PlayOptions::ClearConsole).Help("At each start")
			.Field("Frame", &PlayOptions::ShowFrame).Help("Around the viewport and in the menu bar while the game plays");
	}
}

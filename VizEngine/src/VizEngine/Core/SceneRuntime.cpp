// VizEngine/src/VizEngine/Core/SceneRuntime.cpp

#include "SceneRuntime.h"
#include "CPUTimer.h"
#include "Paths.h"
#include "Prefab.h"
#include "SceneFile.h"
#include "VizEngine/Log.h"
#include "VizEngine/Renderer/SkyAtmosphere.h"

#include <utility>

namespace VizEngine
{
	void SceneRuntime::AddSystem(const std::string& name, Phase phase, std::function<void(Scene& scene, float deltaTime)> run,
		bool whenStopped)
	{
		for (const System& other : m_Systems)
		{
			if (other.Name != name) continue;
			VP_CORE_ERROR("There is already a system with the name \"{}\"", name);
			return;
		}
		m_Systems.push_back({ name, phase, std::move(run), whenStopped, "System: " + name });
	}

	void SceneRuntime::RunSystems(Phase phase, float deltaTime, CPUTimer* timer)
	{
		for (const System& system : m_Systems)
		{
			if (system.When != phase || !system.Enabled || !(m_IsRunning || system.WhenStopped)) continue;

			CPUTimer::Scope scope(timer, system.Stage.c_str());
			system.Run(m_Scene, deltaTime);
		}
	}

	void SceneRuntime::Update(float deltaTime, float stepFraction, CPUTimer* timer)
	{
		RunSystems(Phase::Update, deltaTime, timer);
		if (m_IsRunning)
			SkyAtmosphere::AdvanceTime(m_Scene, deltaTime);  // Chapter 58d

		// Who changes a Transform comes before who reads the result
		UpdatePrefabs(m_Scene);  // Chapter 60b
		m_Scene.UpdateWorldTransforms(m_SmoothMotion ? stepFraction : 1.0f);
		RunSystems(Phase::LateUpdate, deltaTime, timer);
	}

	bool SceneRuntime::LoadWantedScene()
	{
		if (m_WantedPath.empty()) return false;

		const std::string path = std::exchange(m_WantedPath, "");
		if (!LoadScene(Paths::Resolve(path), m_Scene)) return false;
		m_ScenePath = path;
		return true;
	}

	void SceneRuntime::Clear()
	{
		m_Systems.clear();
		m_Scene.Clear();
		m_ScenePath.clear();
		m_WantedPath.clear();
		m_IsRunning = true;
		m_SmoothMotion = true;
	}
}

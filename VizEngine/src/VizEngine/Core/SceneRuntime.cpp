// VizEngine/src/VizEngine/Core/SceneRuntime.cpp

#include "SceneRuntime.h"
#include "Behaviour.h"
#include "CPUTimer.h"
#include "ComponentRegistry.h"
#include "Components.h"
#include "Paths.h"
#include "Prefab.h"
#include "SceneFile.h"
#include "VizEngine/Log.h"
#include "VizEngine/Renderer/SkyAtmosphere.h"

#include <stdexcept>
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

	// If the function throws, the message says who it was (Chapter 71f)
	template <typename Function, typename GetWho>
	static void RunNamed(Function function, GetWho getWho)
	{
		try { function(); }
		catch (const std::exception& e) { throw std::runtime_error(getWho() + ": " + e.what()); }
	}

	// Calls the function for all behaviours of one class (Chapter 66)
	template <typename Function>
	static void ForEachBehaviour(Scene& scene, const ComponentType& type, CPUTimer* timer, Function function)
	{
		entt::registry& registry = scene.GetRegistry();
		const auto* storage = registry.storage(type.ID);
		if (!storage || storage->empty()) return;

		// The function can add others of this class, so first a list. It also contains the holes of EnTT
		CPUTimer::Scope scope(timer, type.Stage.c_str());
		const std::vector<entt::entity> entities(storage->begin(), storage->end());
		for (entt::entity entity : entities)
		{
			Behaviour* behaviour = type.FindBehaviour(registry, entity);
			if (!behaviour) continue;
			RunNamed([&] { function(*behaviour, entity); }, [&]
			{
				const Name* name = registry.try_get<Name>(entity);
				return type.Name + " of \"" + (name ? name->Value : "") + "\"";
			});
		}
	}

	void SceneRuntime::SwitchBehaviours(CPUTimer* timer)
	{
		if (!IsRunning()) return;
		{
			const Scene::HoldRemovals hold(m_Scene);
			for (const ComponentType& type : ComponentRegistry::GetAll())
			{
				if (!type.FindBehaviour) continue;
				ForEachBehaviour(m_Scene, type, timer, [this](Behaviour& behaviour, entt::entity entity)
				{
					const bool isOn = behaviour.GetState() == BehaviourState::On;
					if (isOn == (behaviour.Enabled && m_Scene.IsActive(entity))) return;
					if (isOn)
						behaviour.SwitchOff();
					else
						behaviour.SwitchOn(m_Scene, entity);
				});
			}
		}
		m_Scene.RemoveWaiting();
	}

	void SceneRuntime::RunBehaviours(Phase phase, float deltaTime, CPUTimer* timer)
	{
		const Scene::HoldRemovals hold(m_Scene);
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			const bool hasFunction = phase == Phase::FixedStep ? type.HasFixedUpdate
				: phase == Phase::Update ? type.HasUpdate : type.HasLateUpdate;
			// If something waits anywhere, look at every class (Chapter 66c)
			const bool canWait = type.FindBehaviour && phase != Phase::LateUpdate && Behaviour::IsAnyWaiting();
			if (!hasFunction && !canWait) continue;

			ForEachBehaviour(m_Scene, type, timer, [phase, deltaTime](Behaviour& behaviour, entt::entity)
			{
				if (behaviour.GetState() != BehaviourState::On) return;
				if (phase != Phase::LateUpdate) behaviour.GoOn(deltaTime, phase == Phase::FixedStep);
				if (phase == Phase::FixedStep) behaviour.OnFixedUpdate(deltaTime);
				else if (phase == Phase::Update) behaviour.OnUpdate(deltaTime);
				else behaviour.OnLateUpdate(deltaTime);
			});
		}
	}

	void SceneRuntime::RunSystems(Phase phase, float deltaTime, CPUTimer* timer)
	{
		if (IsRunning())
			RunBehaviours(phase, deltaTime, timer);  // Chapter 66
		m_Scene.RemoveWaiting();

		for (const System& system : m_Systems)
		{
			if (system.When != phase || !system.Enabled || !(IsRunning() || system.WhenStopped)) continue;

			CPUTimer::Scope scope(timer, system.Stage.c_str());
			RunNamed([&] { system.Run(m_Scene, deltaTime); }, [&] { return "System \"" + system.Name + "\""; });
		}
	}

	void SceneRuntime::Update(float deltaTime, float stepFraction, CPUTimer* timer)
	{
		RunSystems(Phase::Update, deltaTime, timer);
		if (IsRunning())
			SkyAtmosphere::AdvanceTime(m_Scene, deltaTime);  // Chapter 58d

		// Who changes a Transform comes before who reads the result
		UpdatePrefabs(m_Scene);  // Chapter 60b
		SwitchBehaviours(timer);  // After both, so that nobody is seen before OnStart() (Chapter 66)
		m_Scene.UpdateWorldTransforms(m_SmoothMotion ? stepFraction : 1.0f);
		RunSystems(Phase::LateUpdate, deltaTime, timer);
	}

	bool SceneRuntime::LoadWantedScene()
	{
		if (m_WantedPath.empty() && m_WantedText.empty()) return false;

		const std::string path = std::exchange(m_WantedPath, "");
		const std::string text = std::exchange(m_WantedText, "");  // Chapter 67e
		if (!text.empty())
		{
			if (!ReadSceneText(text, path.empty() ? "a new scene" : path, m_Scene)) return false;
		}
		else if (!LoadScene(Paths::Resolve(path), m_Scene)) return false;
		m_ScenePath = path;
		return true;
	}

	void SceneRuntime::Clear()
	{
		m_Systems.clear();
		m_Scene.Clear();
		m_ScenePath.clear();
		m_WantedPath.clear();
		m_WantedText.clear();
		SetRunning(true);
		m_SmoothMotion = true;
	}
}

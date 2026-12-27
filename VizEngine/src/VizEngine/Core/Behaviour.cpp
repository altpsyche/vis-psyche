#include "Behaviour.h"

#include <utility>

namespace VizEngine
{
	void Behaviour::SwitchOn(Scene& scene, entt::entity entity)
	{
		m_Scene = &scene;
		m_Entity = entity;
		if (m_State == BehaviourState::New)
		{
			m_State = BehaviourState::Starting;
			OnStart();
		}
		m_State = BehaviourState::On;
		OnEnable();
	}

	void Behaviour::SwitchOff()
	{
		m_State = BehaviourState::Off;
		OnDisable();
	}

	bool Behaviour::End(bool restart)
	{
		// First the state, so that nothing is called twice
		const BehaviourState before = std::exchange(m_State, BehaviourState::Ended);
		const bool hasStarted = before == BehaviourState::On || before == BehaviourState::Off;
		if (hasStarted)
		{
			const Scene::HoldRemovals hold(*m_Scene, true);
			if (before == BehaviourState::On) OnDisable();
			OnDestroy();
		}
		if (restart) m_State = BehaviourState::New;
		return hasStarted;
	}
}

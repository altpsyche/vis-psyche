#include "Behaviour.h"

#include <utility>
#include <vector>

namespace VizEngine
{
	// Chapter 66c
	static int s_LastNumber = 0;
	static int s_WaitingCount = 0;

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
			StopAll();  // Chapter 66c
			OnDestroy();
		}
		else
			StopAll();  // Also what is left after an exception in OnDisable()
		if (restart) m_State = BehaviourState::New;
		return hasStarted;
	}

	// =========================================================================
	// Waiting (Chapter 66c)
	// =========================================================================

	int Behaviour::After(float seconds, std::function<void()> function)
	{
		return Add({ .Function = std::move(function), .Time = seconds });
	}

	int Behaviour::Every(float seconds, std::function<void()> function)
	{
		return Add({ .Function = std::move(function), .Time = seconds, .Interval = seconds, .Repeats = true });
	}

	int Behaviour::Run(Task task)
	{
		return Add({ .Story = std::move(task) });
	}

	int Behaviour::Add(Waiting waiting)
	{
		if (m_State == BehaviourState::Ended) return 0;  // OnDestroy() is too late

		if (!m_Waiting) m_Waiting = std::make_unique<WaitingList>();
		waiting.Number = ++s_LastNumber;
		m_Waiting->push_back(std::move(waiting));
		s_WaitingCount++;
		return s_LastNumber;
	}

	Behaviour::WaitingList::iterator Behaviour::Erase(WaitingList::iterator waiting)
	{
		// First the content: the local objects of a coroutine can stop others, also the next one in the list
		waiting->Number = 0;
		waiting->Story.reset();
		waiting->Function = nullptr;
		s_WaitingCount--;
		return m_Waiting->erase(waiting);
	}

	void Behaviour::Stop(int number)
	{
		if (number == 0 || !m_Waiting) return;
		for (auto each = m_Waiting->begin(); each != m_Waiting->end(); ++each)
		{
			if (each->Number != number) continue;
			each->Number = 0;
			if (!each->IsRunning) Erase(each);  // Else GoOn() does it. Nobody can destroy the function that runs
			return;
		}
	}

	void Behaviour::StopAll()
	{
		if (!m_Waiting) return;
		std::vector<int> numbers;  // Each Stop() can stop others too
		for (const Waiting& each : *m_Waiting) numbers.push_back(each.Number);
		for (int number : numbers) Stop(number);
	}

	void Behaviour::GoOn(float deltaTime, bool isFixedStep)
	{
		if (!m_Waiting) return;

		const int last = s_LastNumber;  // What comes from now on waits for the next time
		for (auto each = m_Waiting->begin(); each != m_Waiting->end() && each->Number <= last;)
		{
			bool isOver = false;
			each->IsRunning = true;
			try
			{
				if (each->Story)
					isOver = each->Story->GoOn(deltaTime, isFixedStep);
				else if (!isFixedStep && (each->Time -= deltaTime) <= 0.0f)
				{
					each->Time += each->Interval;  // With the rest, or it would get slower with each call
					if (each->Time <= 0.0f) each->Time = each->Interval;  // A frame was too long. What is missed is missed
					isOver = !each->Repeats;
					each->Function();
				}
			}
			catch (...)
			{
				Erase(each);  // It cannot go on
				throw;
			}
			each->IsRunning = false;
			each = isOver || each->Number == 0 ? Erase(each) : std::next(each);
		}
	}

	bool Behaviour::IsAnyWaiting() { return s_WaitingCount > 0; }
}

// VizEngine/src/VizEngine/Core/Behaviour.h
// Chapter 66: Behaviours — game logic for a single entity, with functions that the engine calls.
// Chapter 66b: Messages — they can start a behaviour, except while one ends.
// Chapter 66c: Timers and Coroutines — a behaviour can wait, and go on later.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Core/Task.h"
#include <entt/entity/registry.hpp>
#include <functional>
#include <list>
#include <memory>
#include <optional>

namespace VizEngine
{
	enum class BehaviourState
	{
		New,       // Nothing has been called yet
		Starting,  // OnStart() runs
		On,        // The only state with updates
		Off,       // Its Enabled is false, or its entity or a parent is disabled
		Ended      // Nothing will be called any more
	};

	/**
	 * A component with functions. Inherit from it, register the class as every other component, and add it to an entity.
	 *
	 * The engine changes between on and off only at two points of a frame: before the fixed steps, and before the
	 * world transforms. While the game is stopped, it calls none of the functions, except for the last two
	 * if somebody removes a behaviour that has started. A message can switch one on earlier (Chapter 66b).
	 *
	 * What has to survive saving and a change of the prefab file is a registered field. OnStart() sets up everything else.
	 *
	 * To remove something from inside a behaviour, use Scene::Remove() and Scene::RemoveBehaviour(). They wait until
	 * nobody runs any more. The registry does not wait, and neither do Scene::Clear(), LoadScene(), ApplyToPrefab()
	 * and RevertPrefab().
	 */
	class VizEngine_API Behaviour
	{
	public:
		// EnTT leaves a hole when it removes a component, and moves no other one. So "this" stays valid
		static constexpr bool in_place_delete = true;

		bool Enabled = true;

		Behaviour() = default;
		virtual ~Behaviour() = default;

		// A copy starts for itself
		Behaviour(const Behaviour& other) : Enabled(other.Enabled) {}
		Behaviour& operator=(const Behaviour&) = delete;

		// Write "override" behind your own versions, so that the compiler compares them with these
		virtual void OnStart() {}                 // Once, before everything else
		virtual void OnEnable() {}                // After OnStart(), and each time it is on again
		virtual void OnFixedUpdate(float) {}      // The time of a step (Chapter 63b)
		virtual void OnUpdate(float) {}           // The time of a frame, 0 in a pause
		virtual void OnLateUpdate(float) {}       // After the world transforms. What moves here is seen a frame later
		virtual void OnDisable() {}
		virtual void OnDestroy() {}               // Only if OnStart() has run

		// From OnStart() on
		Scene& GetScene() const { return *m_Scene; }
		entt::entity GetEntity() const { return m_Entity; }

		/** A component of this entity that is certainly there. */
		template <typename Component>
		Component& Get() const { return m_Scene->GetRegistry().get<Component>(m_Entity); }

		/**
		 * A component or another behaviour of any entity. nullptr if it has none, or if the entity is gone.
		 * Keep the entity and not this pointer.
		 */
		template <typename Component>
		Component* Find(entt::entity entity) const
		{
			entt::registry& registry = m_Scene->GetRegistry();
			return registry.valid(entity) ? registry.try_get<Component>(entity) : nullptr;
		}

		// ----- Waiting (Chapter 66c) -----
		// All of it stands still while the behaviour is off, and goes on when it is on again. It ends between
		// OnDisable() and OnDestroy(). It is not saved and not copied, so OnStart() has to begin it again.
		// The numbers are for Stop(), and never 0.

		/** Call a function once, before the first OnUpdate() after this time of the game. */
		int After(float seconds, std::function<void()> function);

		/** Call a function again and again, but at most once per frame. */
		int Every(float seconds, std::function<void()> function);

		/** Run a coroutine. It starts before the next OnUpdate(). */
		int Run(Task task);

		/**
		 * It never goes on, and its local objects are destroyed. If it runs at the moment, only after it has returned
		 * or waits again. Does nothing with 0, or if it is already over.
		 */
		void Stop(int number);
		void StopAll();

		// For the engine

		BehaviourState GetState() const { return m_State; }
		void SwitchOn(Scene& scene, entt::entity entity);
		void SwitchOff();

		/**
		 * Call what is left to call.
		 * @param restart It is New again afterwards
		 * @return False if there was nothing to call
		 */
		bool End(bool restart = false);

		/** Before each OnFixedUpdate() and each OnUpdate() (Chapter 66c). */
		void GoOn(float deltaTime, bool isFixedStep);

		/** False: nothing waits in any behaviour, so nobody has to look. */
		static bool IsAnyWaiting();

	private:
		// A timer or a coroutine (Chapter 66c)
		struct Waiting
		{
			int Number = 0;                            // 0: stopped
			std::optional<Task> Story = std::nullopt;  // Without one, it is a timer
			std::function<void()> Function = nullptr;  // The rest is for a timer
			float Time = 0.0f;                         // Until the next call
			float Interval = 0.0f;
			bool Repeats = false;
			bool IsRunning = false;
		};
		using WaitingList = std::list<Waiting>;  // Nothing in it moves when others come and go

		int Add(Waiting waiting);
		WaitingList::iterator Erase(WaitingList::iterator waiting);

		Scene* m_Scene = nullptr;
		entt::entity m_Entity = entt::null;
		BehaviourState m_State = BehaviourState::New;
		std::unique_ptr<WaitingList> m_Waiting;  // Only a pointer, because most behaviours never wait
	};
}

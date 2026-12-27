// VizEngine/src/VizEngine/Core/Task.h
// Chapter 66c: Coroutines — a function that can stop in the middle and go on in a later frame.

#pragma once

#include <coroutine>
#include <exception>
#include <functional>
#include <utility>

namespace VizEngine
{
	// What a Task can wait for, such as: co_await Seconds{ 3.0f };
	// It goes on directly before OnUpdate(), and after NextStep directly before OnFixedUpdate()

	struct Seconds { float Value = 0.0f; };                 // Time of the game, so a pause stops it. 0 is the same as NextFrame
	struct NextFrame {};                                    // Also in a pause, as OnUpdate()
	struct NextStep {};                                     // The next fixed step (Chapter 63b)
	struct Until { std::function<bool()> Condition; };      // Asks once per frame, for the first time in the next one

	/**
	 * What a function returns that contains co_await. The call alone runs nothing of it.
	 * Give the Task to Behaviour::Run(), or wait for it in another one: co_await MoveArm();
	 *
	 * Parameters by value: what a reference points to can be gone when the function goes on.
	 * For the same reason, no lambda with captures.
	 */
	class [[nodiscard]] Task
	{
	public:
		struct promise_type;  // The compiler looks for this name
		using Coroutine = std::coroutine_handle<promise_type>;

		Task(Task&& other) noexcept : m_Coroutine(std::exchange(other.m_Coroutine, nullptr)) {}
		~Task() { if (m_Coroutine) m_Coroutine.destroy(); }  // Also its local objects, if it still waits

		/**
		 * Go on if the time has come. The first call starts it. An exception of the function comes out here.
		 * @param isFixedStep Where the call comes from: before a fixed step, or before the update of a frame
		 * @return True if the function has come to its end
		 */
		bool GoOn(float deltaTime, bool isFixedStep);

	private:
		explicit Task(Coroutine coroutine) : m_Coroutine(coroutine) {}

		Coroutine m_Coroutine;
	};

	/**
	 * Lives as long as the coroutine. The compiler calls these functions, so their names are fixed.
	 */
	struct Task::promise_type
	{
		struct Wait
		{
			Coroutine Next = nullptr;  // Who goes on: this task, or one that it waits for
			float Time = 0.0f;
			bool InFixedStep = false;
			std::function<bool()> Condition = nullptr;
		};

		Wait Own;
		Wait* Shared = &Own;       // That of the outermost task. Only one of them all waits for something
		Coroutine Outer = nullptr; // The task that waits for this one
		std::exception_ptr Error;

		Task get_return_object()
		{
			Own.Next = Coroutine::from_promise(*this);
			return Task(Own.Next);
		}
		std::suspend_always initial_suspend() noexcept { return {}; }  // Do not start yet
		void return_void() {}
		void unhandled_exception() { Error = std::current_exception(); }

		// ----- co_await -----

		std::suspend_always await_transform(Seconds seconds) { return WaitFor({ .Time = seconds.Value }); }
		std::suspend_always await_transform(NextFrame) { return WaitFor({}); }
		std::suspend_always await_transform(NextStep) { return WaitFor({ .InFixedStep = true }); }
		std::suspend_always await_transform(Until until) { return WaitFor({ .Condition = std::move(until.Condition) }); }

		std::suspend_always WaitFor(Wait wait)
		{
			*Shared = std::move(wait);
			Shared->Next = Coroutine::from_promise(*this);
			return {};  // Stop here, and return to GoOn()
		}

		// Another task: it runs now, and this one goes on after its end
		struct InnerTask
		{
			Coroutine Inner;
			bool await_ready() noexcept { return false; }
			Coroutine await_suspend(Coroutine outer) noexcept
			{
				Inner.promise().Outer = outer;
				Inner.promise().Shared = outer.promise().Shared;
				return Inner;  // Who runs next
			}
			void await_resume() { if (Inner.promise().Error) std::rethrow_exception(Inner.promise().Error); }
		};
		InnerTask await_transform(Task&& task) { return { task.m_Coroutine }; }

		// ----- The end -----

		struct End
		{
			bool await_ready() noexcept { return false; }
			std::coroutine_handle<> await_suspend(Coroutine ended) noexcept
			{
				if (ended.promise().Outer) return ended.promise().Outer;
				return std::noop_coroutine();  // Nobody. Return to GoOn()
			}
			void await_resume() noexcept {}
		};
		End final_suspend() noexcept { return {}; }
	};

	inline bool Task::GoOn(float deltaTime, bool isFixedStep)
	{
		promise_type::Wait& wait = m_Coroutine.promise().Own;
		if (wait.InFixedStep != isFixedStep) return false;

		wait.Time -= deltaTime;
		if (wait.Time > 0.0f || (wait.Condition && !wait.Condition())) return false;

		wait.Next.resume();  // Returns when somebody waits again, or at the end
		if (!m_Coroutine.done()) return false;
		if (m_Coroutine.promise().Error) std::rethrow_exception(m_Coroutine.promise().Error);
		return true;
	}
}

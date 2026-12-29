// VizEngine/src/VizEngine/Core/GameClock.h
// Chapter 63: Time — turns the measured time into the time of the game.
// Chapter 63b: Fixed Time Step — splits game time into steps of the same length.
// Chapter 71f: Play Mode — an editor can hold the game and change its speed, and the game does not see it.

#pragma once

#include "VizEngine/Core.h"

namespace VizEngine
{
	/**
	 * Decides how far the game moves on in each frame. It can be paused, and run slower or faster.
	 *
	 * All values stay the same during a frame. Engine::Run() brings the clock forward once,
	 * after the input. Whoever changes it later in the frame sees the effect in the next one.
	 */
	class VizEngine_API GameClock
	{
	public:
		/** A frame never counts for more than this, in seconds. */
		static constexpr double MaxFrameTime = 0.1;

		/** The length of a fixed step in seconds, and what Step() adds. */
		static constexpr double StepTime = 1.0 / 60.0;

		/**
		 * Start the next frame.
		 * @param measuredTime Real time since the last frame, in seconds
		 */
		void Advance(double measuredTime);

		void SetPaused(bool paused) { m_Paused = paused; }
		bool IsPaused() const { return m_Paused; }

		/** Move a paused game on by StepTime. Does nothing while the game runs. */
		void Step() { m_WaitingSteps++; }

		/** 1 is normal, 0.5 is half as fast. A pause does not change it. */
		void SetScale(float scale) { m_Scale = scale > 0.0f ? scale : 0.0f; }
		float GetScale() const { return m_Scale; }

		// For an editor around the game (Chapter 71f). The game cannot see it, so its own pause and scale stay as they are

		/** No time passes, except for StepHeld(). */
		void SetHeld(bool held) { m_Held = held; }

		/** The next frame gets StepTime, whatever the measured time is. Does nothing if the clock is not held. */
		void StepHeld() { m_HeldSteps++; }

		/** Changes the real time, as if the computer had another clock. */
		void SetSpeed(float speed) { m_Speed = speed > 0.0f ? speed : 0.0f; }

		/** Game time of this frame, in seconds. Application::OnUpdate() gets the same value. */
		float GetDelta() const { return m_Delta; }

		/** Without scale and pause, for the camera of a tool or a menu. Has the limit too. */
		float GetUnscaledDelta() const { return m_UnscaledDelta; }

		/**
		 * True as long as there is game time for one more fixed step, and takes this time away (Chapter 63b).
		 * Engine::Run() asks until the answer is false.
		 */
		bool TakeStep();

		/** How much of the next fixed step has passed, from 0 to 1. */
		float GetStepFraction() const { return static_cast<float>(m_StepRest / StepTime); }

		/** Game time since the start. A double, because a float gets inexact after some hours. */
		double GetTime() const { return m_Time; }

	private:
		bool m_Paused = false;
		int m_WaitingSteps = 0;
		float m_Scale = 1.0f;

		// Chapter 71f
		bool m_Held = false;
		int m_HeldSteps = 0;
		float m_Speed = 1.0f;

		float m_Delta = 0.0f;
		float m_UnscaledDelta = 0.0f;
		double m_Time = 0.0;
		double m_StepRest = 0.0;  // Game time that is not in a fixed step yet (Chapter 63b)
	};
}

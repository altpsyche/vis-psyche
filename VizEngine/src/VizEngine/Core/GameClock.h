// VizEngine/src/VizEngine/Core/GameClock.h
// Chapter 63: Time — turns the measured time into the time of the game.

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

		/** What Step() adds, in seconds. */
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

		/** Game time of this frame, in seconds. Application::OnUpdate() gets the same value. */
		float GetDelta() const { return m_Delta; }

		/** Without scale and pause, for the camera of a tool or a menu. Has the limit too. */
		float GetUnscaledDelta() const { return m_UnscaledDelta; }

		/** Game time since the start. A double, because a float gets inexact after some hours. */
		double GetTime() const { return m_Time; }

	private:
		bool m_Paused = false;
		int m_WaitingSteps = 0;
		float m_Scale = 1.0f;

		float m_Delta = 0.0f;
		float m_UnscaledDelta = 0.0f;
		double m_Time = 0.0;
	};
}

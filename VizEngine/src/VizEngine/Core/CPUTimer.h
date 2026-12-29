// VizEngine/src/VizEngine/Core/CPUTimer.h
// Chapter 62: Bounds and Frustum Culling — measures the stages of a frame on the CPU.

#pragma once

#include "VizEngine/Core.h"
#include "TimeAverages.h"
#include <string>
#include <vector>

namespace VizEngine
{
	/**
	 * CPUTimer measures how long the CPU works on each stage of a frame.
	 *
	 * Unlike the passes of GPUTimer, stages can be nested. The time of the inner stage does not
	 * count for the outer one, so the sum of all stages is never more than the frame.
	 */
	class VizEngine_API CPUTimer
	{
	public:
		/**
		 * Measures from its construction to the end of the block. Does nothing without a timer.
		 */
		class Scope
		{
		public:
			Scope(CPUTimer* timer, const char* name) : m_Timer(timer) { if (m_Timer) m_Timer->Begin(name); }
			~Scope() { if (m_Timer) m_Timer->End(); }

			Scope(const Scope&) = delete;
			Scope& operator=(const Scope&) = delete;

		private:
			CPUTimer* m_Timer;
		};

		void Begin(const char* name);
		void End();

		/**
		 * Call this once per frame, after the last stage.
		 */
		void EndFrame() { m_Averages.EndFrame(); }

		/**
		 * Average time per frame over the last half second. 0 for a stage that did not run.
		 */
		float GetMilliseconds(const std::string& name) const { return m_Averages.Get(name); }
		float GetTotalMilliseconds() const { return m_Averages.GetTotal(); }
		const std::vector<TimeAverages::Time>& GetTimes() const { return m_Averages.GetAll(); }  // Chapter 71c

	private:
		void AddTimeSinceLast();

		std::vector<const char*> m_Open;  // The innermost stage is the last one
		TimeAverages::Clock::time_point m_Last;
		TimeAverages m_Averages;
	};
}

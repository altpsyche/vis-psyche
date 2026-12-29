// VizEngine/src/VizEngine/OpenGL/GPUTimer.h
// Chapter 50: Render Path Comparison — measures how long the GPU needs for each pass.
// Chapter 54: Debug and Release Builds — the passes are also groups in tools such as RenderDoc.
// Chapter 62: Bounds and Frustum Culling — the averages are a class of their own.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/TimeAverages.h"
#include <deque>
#include <string>
#include <vector>

namespace VizEngine
{
	/**
	 * GPUTimer measures passes with timestamp queries.
	 *
	 * The GPU works on a frame after the CPU has sent it, so the times of a frame arrive a few
	 * frames later. EndFrame() takes what is ready and never waits for the rest.
	 *
	 * Usage:
	 *   { GPUTimer::Scope scope(timer, "Shadow"); ... }  // for each pass
	 *   timer->EndFrame();                               // once per frame
	 *   timer->GetMilliseconds("Shadow");
	 */
	class VizEngine_API GPUTimer
	{
	public:
		GPUTimer() = default;
		~GPUTimer();

		// Prevent copying, the queries have one owner
		GPUTimer(const GPUTimer&) = delete;
		GPUTimer& operator=(const GPUTimer&) = delete;

		/**
		 * Measures from its construction to the end of the block. Does nothing without a timer.
		 */
		class Scope
		{
		public:
			Scope(GPUTimer* timer, const char* name) : m_Timer(timer) { if (m_Timer) m_Timer->Begin(name); }
			~Scope() { if (m_Timer) m_Timer->End(); }

			Scope(const Scope&) = delete;
			Scope& operator=(const Scope&) = delete;

		private:
			GPUTimer* m_Timer;
		};

		/**
		 * Start a pass. Passes cannot be nested. Two passes with the same name are added up.
		 */
		void Begin(const char* name);
		void End();

		/**
		 * Call this once per frame, after the last pass.
		 */
		void EndFrame();

		/**
		 * Average time per frame over the last half second. 0 for a pass that did not run.
		 */
		float GetMilliseconds(const std::string& name) const { return m_Averages.Get(name); }

		/**
		 * The sum of all passes.
		 */
		float GetTotalMilliseconds() const { return m_Averages.GetTotal(); }
		const std::vector<TimeAverages::Time>& GetTimes() const { return m_Averages.GetAll(); }  // Chapter 71c

	private:
		struct Pass
		{
			std::string Name;
			unsigned int BeginQuery = 0;
			unsigned int EndQuery = 0;
		};

		unsigned int WriteTimestamp();
		double ReadTimestamp(unsigned int query);

		std::vector<Pass> m_CurrentFrame;
		std::deque<std::vector<Pass>> m_WaitingFrames;  // Sent to the GPU, oldest first

		std::vector<unsigned int> m_Queries;      // All of them, for the destructor
		std::vector<unsigned int> m_FreeQueries;  // Already read, so they can be used again

		TimeAverages m_Averages;  // Chapter 62
	};
}

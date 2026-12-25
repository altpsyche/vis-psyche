// VizEngine/src/VizEngine/OpenGL/GPUTimer.h
// Chapter 50: Render Path Comparison — measures how long the GPU needs for each pass.
// Chapter 54: Debug and Release Builds — the passes are also groups in tools such as RenderDoc.

#pragma once

#include "VizEngine/Core.h"
#include <chrono>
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
		float GetMilliseconds(const std::string& name) const;

		/**
		 * The sum of all passes.
		 */
		float GetTotalMilliseconds() const;

	private:
		struct Pass
		{
			std::string Name;
			unsigned int BeginQuery = 0;
			unsigned int EndQuery = 0;
		};

		struct Time
		{
			std::string Name;
			double Milliseconds = 0.0;
		};

		unsigned int WriteTimestamp();
		double ReadTimestamp(unsigned int query);
		void AddTime(const std::string& name, double milliseconds);

		std::vector<Pass> m_CurrentFrame;
		std::deque<std::vector<Pass>> m_WaitingFrames;  // Sent to the GPU, oldest first

		std::vector<unsigned int> m_Queries;      // All of them, for the destructor
		std::vector<unsigned int> m_FreeQueries;  // Already read, so they can be used again

		std::vector<Time> m_Sums;      // Since m_AverageStart
		std::vector<Time> m_Averages;  // Of the last finished half second
		int m_FrameCount = 0;
		std::chrono::steady_clock::time_point m_AverageStart = std::chrono::steady_clock::now();
	};
}

// VizEngine/src/VizEngine/Core/TimeAverages.h
// Chapter 50: Averages of named times, as a part of GPUTimer.
// Chapter 62: A class of its own, because CPUTimer needs the same.

#pragma once

#include "VizEngine/Core.h"
#include <chrono>
#include <string>
#include <vector>

namespace VizEngine
{
	/**
	 * Adds up named times and gives the average per frame. Single frames vary too much to read.
	 */
	class VizEngine_API TimeAverages
	{
	public:
		using Clock = std::chrono::steady_clock;

		/** Two times with the same name in one frame are added up. */
		void Add(const std::string& name, double milliseconds);

		/** Call this when all times of a frame are in. */
		void EndFrame(Clock::time_point now = Clock::now());

		/** Average of the last finished half second. 0 for an unknown name. */
		float Get(const std::string& name) const;
		float GetTotal() const;

		struct Time
		{
			std::string Name;
			double Milliseconds = 0.0;
		};

		/** All of them, in the order in which they were added (Chapter 71c). */
		const std::vector<Time>& GetAll() const { return m_Averages; }

	private:
		std::vector<Time> m_Sums;      // Since m_Start
		std::vector<Time> m_Averages;  // Of the last finished half second
		int m_FrameCount = 0;
		Clock::time_point m_Start = Clock::now();
	};
}

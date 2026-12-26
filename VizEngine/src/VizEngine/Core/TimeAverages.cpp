// VizEngine/src/VizEngine/Core/TimeAverages.cpp

#include "TimeAverages.h"

namespace VizEngine
{
	void TimeAverages::Add(const std::string& name, double milliseconds)
	{
		for (Time& time : m_Sums)
		{
			if (time.Name == name)
			{
				time.Milliseconds += milliseconds;
				return;
			}
		}
		m_Sums.push_back({ name, milliseconds });
	}

	void TimeAverages::EndFrame(Clock::time_point now)
	{
		m_FrameCount++;
		if (now - m_Start < std::chrono::milliseconds(500)) return;

		for (Time& time : m_Sums)
			time.Milliseconds /= m_FrameCount;

		m_Averages = std::move(m_Sums);
		m_Sums.clear();
		m_FrameCount = 0;
		m_Start = now;
	}

	float TimeAverages::Get(const std::string& name) const
	{
		for (const Time& time : m_Averages)
		{
			if (time.Name == name)
				return static_cast<float>(time.Milliseconds);
		}
		return 0.0f;
	}

	float TimeAverages::GetTotal() const
	{
		double total = 0.0;
		for (const Time& time : m_Averages)
			total += time.Milliseconds;
		return static_cast<float>(total);
	}
}

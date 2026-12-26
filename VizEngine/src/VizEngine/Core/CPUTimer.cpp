// VizEngine/src/VizEngine/Core/CPUTimer.cpp

#include "CPUTimer.h"

namespace VizEngine
{
	void CPUTimer::Begin(const char* name)
	{
		AddTimeSinceLast();  // For the stage around this one
		m_Open.push_back(name);
	}

	void CPUTimer::End()
	{
		AddTimeSinceLast();
		m_Open.pop_back();
	}

	void CPUTimer::AddTimeSinceLast()
	{
		const auto now = TimeAverages::Clock::now();
		if (!m_Open.empty())
			m_Averages.Add(m_Open.back(), std::chrono::duration<double, std::milli>(now - m_Last).count());
		m_Last = now;
	}
}

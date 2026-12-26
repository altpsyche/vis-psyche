// VizEngine/src/VizEngine/Core/GameClock.cpp

#include "GameClock.h"
#include <algorithm>

namespace VizEngine
{
	void GameClock::Advance(double measuredTime)
	{
		const double unscaled = std::clamp(measuredTime, 0.0, MaxFrameTime);
		const double delta = m_Paused ? m_WaitingSteps * StepTime : unscaled * m_Scale;
		m_WaitingSteps = 0;

		m_UnscaledDelta = static_cast<float>(unscaled);
		m_Delta = static_cast<float>(delta);
		m_Time += delta;
		m_StepRest += delta;
	}

	bool GameClock::TakeStep()
	{
		if (m_StepRest < StepTime) return false;

		m_StepRest -= StepTime;
		return true;
	}
}

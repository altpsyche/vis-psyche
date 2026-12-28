// Editor/src/Core/IdleTimer.h
// Chapter 67c: Preferences — decides when the editor can draw fewer pictures.

#pragma once

#include <VizEngine/Core/FieldFile.h>

namespace Editor
{
	struct PowerOptions
	{
		bool SlowDown = true;
		float Delay = 3.0f;  // Seconds
		int FrameRate = 10;
	};

	class IdleTimer
	{
	public:
		PowerOptions Options;

		/**
		 * Call it in each frame.
		 * @param now Seconds, of a clock that never stops
		 * @param isBusy The user does something, or something still moves
		 */
		void Update(double now, bool isBusy, bool hasFocus)
		{
			if (isBusy)
				m_LastBusy = now;
			// Without the focus, there is no reason to wait. But the mouse can still move over the window
			m_IsIdle = Options.SlowDown && !isBusy && (!hasFocus || now - m_LastBusy >= Options.Delay);
		}

		bool IsIdle() const { return m_IsIdle; }

		/** For Engine::SetIdleWait() */
		double GetWait() const { return m_IsIdle ? 1.0 / Options.FrameRate : 0.0; }

		void DescribeOptions(VizEngine::FieldFile& file)
		{
			file.AddGroup("Power", Options)
				.Field("Slow Down", &PowerOptions::SlowDown).Help("Draw fewer pictures while another window has the focus, or while you do nothing")
				.Field("Delay", &PowerOptions::Delay, { 0.5f, 60.0f }).Help("Seconds without mouse and keys, before the editor slows down")
				.Field("Pictures per Second", &PowerOptions::FrameRate, { 1.0f, 60.0f }).Help("While it is slow. Any input ends this at once");
		}

	private:
		double m_LastBusy = 0.0;
		bool m_IsIdle = false;
	};
}

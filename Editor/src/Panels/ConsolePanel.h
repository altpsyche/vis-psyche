// Editor/src/Panels/ConsolePanel.h
// Chapter 67b: The Editor Program — the log in a panel.

#pragma once

#include "Core/LogHistory.h"

#include <imgui.h>

#include <memory>

namespace Editor
{
	class ConsolePanel
	{
	public:
		static constexpr const char* Name = "Console";

		explicit ConsolePanel(std::shared_ptr<LogHistory> history) : m_History(std::move(history)) {}

		void Draw(bool& isOpen);

	private:
		std::shared_ptr<LogHistory> m_History;
		std::deque<LogLine> m_Lines;
		uint64_t m_Version = 0;

		int m_Level = 0;           // Index of the lowest one that is shown
		ImGuiTextFilter m_Filter;  // Understands several words, and -word to leave something out
	};
}

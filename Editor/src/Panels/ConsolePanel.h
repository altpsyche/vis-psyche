// Editor/src/Panels/ConsolePanel.h
// Chapter 67b: The Editor Program — the log in a panel.
// Chapter 67c: Preferences — options, equal lines in one, and work only after a change.
// Chapter 67d: Themes and Layouts — colors of the theme, and a font for code.
// Chapter 71f: Play Mode — Clear.

#pragma once

#include "Appearance.h"
#include "Core/LogHistory.h"

#include <VizEngine/Core/FieldFile.h>

#include <imgui.h>

#include <memory>

namespace Editor
{
	// Chapter 67c
	struct ConsoleOptions
	{
		int Level = 0;  // Index of the lowest one that is shown
		bool Merge = false;
		bool ShowTime = true;
		bool ShowLogger = false;
		int MaxLines = static_cast<int>(LogHistory::MaxLines);

		bool operator==(const ConsoleOptions&) const = default;
	};

	class ConsolePanel
	{
	public:
		ConsoleOptions Options;

		static constexpr const char* Name = "Console";

		explicit ConsolePanel(std::shared_ptr<LogHistory> history) : m_History(std::move(history)) {}

		void Draw(bool& isOpen, const Appearance& appearance);

		void DescribeOptions(VizEngine::FieldFile& file);  // Chapter 67c

		void Clear() { m_History->Clear(); }  // Chapter 71f

	private:
		std::shared_ptr<LogHistory> m_History;
		std::deque<LogLine> m_Lines;
		uint64_t m_Version = 0;

		// What the panel shows. Made again only if one of its reasons changes (Chapter 67c)
		void ChooseLines();
		std::vector<CountedLine> m_Shown;
		ConsoleOptions m_ShownOptions;

		ImGuiTextFilter m_Filter;  // Understands several words, and -word to leave something out
	};
}

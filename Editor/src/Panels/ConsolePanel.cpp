// Editor/src/Panels/ConsolePanel.cpp

#include "ConsolePanel.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace Editor
{
	static const char* const s_LevelNames[] = { "Everything", "Information", "Warnings", "Errors" };
	static const spdlog::level::level_enum s_Levels[] = { spdlog::level::trace, spdlog::level::info, spdlog::level::warn, spdlog::level::err };

	static glm::vec3 GetColor(const Theme& theme, spdlog::level::level_enum level)
	{
		if (level >= spdlog::level::err) return theme.Error;
		if (level == spdlog::level::warn) return theme.Warning;
		if (level == spdlog::level::info) return theme.Text;
		return theme.DimText;
	}

	void ConsolePanel::Draw(bool& isOpen, const Appearance& appearance)
	{
		if (!isOpen) return;
		if (!ImGui::Begin(Name, &isOpen))
		{
			ImGui::End();  // Also if Begin() says that nobody sees the panel
			return;
		}
		m_History->SetLimit(Options.MaxLines);
		const uint64_t oldVersion = m_Version;
		m_History->Read(m_Lines, m_Version);

		ImGui::SetNextItemWidth(9.0f * ImGui::GetFontSize());
		ImGui::Combo("##Level", &Options.Level, s_LevelNames, IM_ARRAYSIZE(s_LevelNames));
		ImGui::SameLine();
		const bool newFilter = m_Filter.Draw("Search", 16.0f * ImGui::GetFontSize());
		ImGui::SameLine();
		if (ImGui::Button("Clear"))
			m_History->Clear();
		ImGui::SameLine();
		const bool copy = ImGui::Button("Copy");

		if (newFilter || m_Version != oldVersion || Options != m_ShownOptions)
			ChooseLines();
		if (copy)
		{
			std::string text;
			for (const auto& [line, count] : m_Shown)
				text += line->Time + " [" + line->Logger + "] " + line->Text + (count > 1 ? " (" + std::to_string(count) + " times)\n" : "\n");
			ImGui::SetClipboardText(text.c_str());
		}

		ImGui::Separator();
		if (ImGui::BeginChild("Lines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
		{
			const Theme theme = appearance.GetTheme();
			ImGui::PushFont(appearance.GetCodeFont(), 0.0f);  // 0: the same size

			// A thousand lines, but only those that fit into the panel cost time
			const LogLine* hovered = nullptr;  // Chapter 72j
			ImGuiListClipper clipper;
			clipper.Begin(static_cast<int>(m_Shown.size()));
			while (clipper.Step())
			{
				for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
				{
					const auto& [line, count] = m_Shown[i];
					if (Options.ShowTime)
					{
						ImGui::TextDisabled("%s", line->Time.c_str());
						ImGui::SameLine();
					}
					if (Options.ShowLogger)
					{
						ImGui::TextDisabled("%s", line->Logger.c_str());
						ImGui::SameLine();
					}
					if (count > 1)
					{
						ImGui::TextDisabled("%dx", count);
						ImGui::SameLine();
					}
					// Not Text(): a message can contain a %
					const glm::vec3 color = GetColor(theme, line->Level);
					ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(color.x, color.y, color.z, 1.0f));
					ImGui::TextUnformatted(line->Text.c_str());
					ImGui::PopStyleColor();
					if (ImGui::IsItemHovered())
						hovered = line;
				}
			}

			ImGui::PopFont();
			if (hovered)
				OfferPlace(hovered->Text);

			// Follow the end, unless somebody has scrolled up to read
			if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
				ImGui::SetScrollHereY(1.0f);

			// Chapter 72j
			const std::string logger = std::exchange(m_ShowErrorOf, "");
			const auto error = std::find_if(m_Shown.begin(), m_Shown.end(), [&](const CountedLine& each) { return each.Line->Logger == logger && each.Line->Level >= spdlog::level::err; });
			if (error != m_Shown.end())
				ImGui::SetScrollY(static_cast<float>(error - m_Shown.begin()) * ImGui::GetTextLineHeightWithSpacing());
		}
		ImGui::EndChild();
		ImGui::End();
	}

	// Chapter 72j. Only for the line below the mouse, because looking for a place in all of them is slow
	void ConsolePanel::OfferPlace(const std::string& line)
	{
		const std::string place = FindPlace ? FindPlace(line) : "";
		if (place.empty()) return;
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetTooltip("Double click: open %s", place.c_str());
		if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			OpenPlace(line);
	}

	void ConsolePanel::ChooseLines()
	{
		m_ShownOptions = Options;
		m_Shown.clear();
		for (const LogLine& line : m_Lines)
		{
			if (line.Level >= s_Levels[Options.Level] && m_Filter.PassFilter(line.Text.c_str()))
				m_Shown.push_back({ &line });
		}
		if (Options.Merge)
			m_Shown = MergeEqual(m_Shown);
	}

	void ConsolePanel::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Console", Options)
			.Choice("Lowest Level", &ConsoleOptions::Level, { std::begin(s_LevelNames), std::end(s_LevelNames) }).Help("The list in the console changes it too")
			.Field("Merge Equal Lines", &ConsoleOptions::Merge).Help("Show only the last one of them, with their number")
			.Field("Show Time", &ConsoleOptions::ShowTime)
			.Field("Show Source", &ConsoleOptions::ShowLogger).Help("Who has written the line: the engine or the game")
			.Field("Lines", &ConsoleOptions::MaxLines, { 100.0f, 20000.0f }).Help("How many the console keeps. Warnings and errors stay longest");
	}
}

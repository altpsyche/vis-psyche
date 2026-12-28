// Editor/src/Panels/ConsolePanel.cpp

#include "ConsolePanel.h"

#include <string>
#include <vector>

namespace Editor
{
	static const char* const s_LevelNames[] = { "Everything", "Information", "Warnings", "Errors" };
	static const spdlog::level::level_enum s_Levels[] = { spdlog::level::trace, spdlog::level::info, spdlog::level::warn, spdlog::level::err };

	static ImVec4 GetColor(spdlog::level::level_enum level)
	{
		if (level >= spdlog::level::err) return { 1.0f, 0.4f, 0.35f, 1.0f };
		if (level == spdlog::level::warn) return { 1.0f, 0.8f, 0.3f, 1.0f };
		if (level == spdlog::level::info) return ImGui::GetStyleColorVec4(ImGuiCol_Text);
		return ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
	}

	void ConsolePanel::Draw(bool& isOpen)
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
			// A thousand lines, but only those that fit into the panel cost time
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
					ImGui::PushStyleColor(ImGuiCol_Text, GetColor(line->Level));
					ImGui::TextUnformatted(line->Text.c_str());
					ImGui::PopStyleColor();
				}
			}

			// Follow the end, unless somebody has scrolled up to read
			if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
				ImGui::SetScrollHereY(1.0f);
		}
		ImGui::EndChild();
		ImGui::End();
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

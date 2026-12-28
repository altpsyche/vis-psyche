// Editor/src/Panels/ConsolePanel.cpp

#include "ConsolePanel.h"

#include <string>
#include <vector>

namespace Editor
{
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
		m_History->Read(m_Lines, m_Version);

		static const char* const s_LevelNames[] = { "Everything", "Information", "Warnings", "Errors" };
		static const spdlog::level::level_enum s_Levels[] = { spdlog::level::trace, spdlog::level::info, spdlog::level::warn, spdlog::level::err };
		ImGui::SetNextItemWidth(9.0f * ImGui::GetFontSize());
		ImGui::Combo("##Level", &m_Level, s_LevelNames, IM_ARRAYSIZE(s_LevelNames));
		ImGui::SameLine();
		m_Filter.Draw("Search", 16.0f * ImGui::GetFontSize());
		ImGui::SameLine();
		if (ImGui::Button("Clear"))
			m_History->Clear();
		ImGui::SameLine();
		const bool copy = ImGui::Button("Copy");

		std::vector<const LogLine*> shown;
		for (const LogLine& line : m_Lines)
		{
			if (line.Level >= s_Levels[m_Level] && m_Filter.PassFilter(line.Text.c_str()))
				shown.push_back(&line);
		}
		if (copy)
		{
			std::string text;
			for (const LogLine* line : shown)
				text += line->Time + " [" + line->Logger + "] " + line->Text + "\n";
			ImGui::SetClipboardText(text.c_str());
		}

		ImGui::Separator();
		if (ImGui::BeginChild("Lines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
		{
			// A thousand lines, but only those that fit into the panel cost time
			ImGuiListClipper clipper;
			clipper.Begin(static_cast<int>(shown.size()));
			while (clipper.Step())
			{
				for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
				{
					ImGui::TextDisabled("%s", shown[i]->Time.c_str());
					ImGui::SameLine();
					// Not Text(): a message can contain a %
					ImGui::PushStyleColor(ImGuiCol_Text, GetColor(shown[i]->Level));
					ImGui::TextUnformatted(shown[i]->Text.c_str());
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
}

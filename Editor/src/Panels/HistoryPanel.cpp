// Editor/src/Panels/HistoryPanel.cpp

#include "HistoryPanel.h"
#include "Icons.h"

#include <VizEngine/Engine.h>
#include <VizEngine/GUI/Inspector.h>

#include <imgui.h>

#include <utility>

namespace Editor
{
	void HistoryPanel::Draw(bool& isOpen, SceneFiles& files)
	{
		if (!isOpen) return;
		if (!ImGui::Begin(Name, &isOpen))
		{
			ImGui::End();
			return;
		}
		const History& history = files.GetHistory();
		const size_t count = history.GetSteps().size();
		const float bottom = ImGui::GetFrameHeightWithSpacing();
		if (ImGui::BeginChild("Steps", ImVec2(0.0f, -bottom)))
		{
			// Line 0 is the scene as it was opened
			for (size_t i = 0; i <= count; i++)
				DrawLine(files, history.Options.NewestFirst ? count - i : i);
		}
		ImGui::EndChild();

		const size_t bytes = history.GetBytes();
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled("%zu of %zu steps, %zu KB", history.GetDone(), count, (bytes + 1023) / 1024);
		ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
		if (ImGui::Button(Icons::Options, ImVec2(ImGui::GetFrameHeight(), 0.0f)))
			ImGui::OpenPopup("Options");
		ImGui::SetItemTooltip("Options, also in the preferences");
		if (ImGui::BeginPopup("Options"))
		{
			VizEngine::FieldFile fields{ std::filesystem::path() };  // Only for the names, as in the hierarchy
			files.GetHistory().DescribeOptions(fields);
			for (const VizEngine::ComponentField& field : fields.GetGroups()[0].Type.Fields)
			{
				ImGui::SetNextItemWidth(8.0f * ImGui::GetFontSize());
				VizEngine::DrawField(VizEngine::Engine::Get().GetUIManager(), field, field.Get(&files.GetHistory().Options));
			}
			ImGui::EndPopup();
		}
		ImGui::End();
	}

	void HistoryPanel::DrawLine(SceneFiles& files, size_t count)
	{
		const History& history = files.GetHistory();
		const HistoryStep* step = count > 0 ? &history.GetSteps()[count - 1] : nullptr;
		const bool isCurrent = count == history.GetDone();
		std::string text = step ? step->Name : "Opened " + files.GetSceneName();
		if (step && history.Options.ShowTime) text = step->Time + "  " + text;

		// What was undone is gray, but a click brings it back
		ImGui::PushID(static_cast<int>(count));
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(count > history.GetDone() ? ImGuiCol_TextDisabled : ImGuiCol_Text));
		if (ImGui::Selectable(text.c_str(), isCurrent))
			files.GoTo(count);
		ImGui::PopStyleColor();
		if (isCurrent && std::exchange(m_Shown, count) != count)
			ImGui::SetScrollHereY();
		ImGui::PopID();
	}
}

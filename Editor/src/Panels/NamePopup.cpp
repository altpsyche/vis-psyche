// Editor/src/Panels/NamePopup.cpp

#include "NamePopup.h"

#include <VizEngine/Engine.h>
#include <VizEngine/GUI/UIManager.h>

#include <imgui.h>

namespace Editor
{
	bool NamePopup::Draw(const NamedFiles& files)
	{
		// Not in Open(): the menu that calls it closes at once, and the popup would go with it
		const bool isFirstFrame = m_IsNew;
		if (m_IsNew)
			ImGui::OpenPopup(m_Title);
		m_IsNew = false;

		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal(m_Title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return false;

		if (isFirstFrame)
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(20.0f * ImGui::GetFontSize());
		VizEngine::Engine::Get().GetUIManager().InputText("Name", m_Name);

		// The line has a place even without a fault, so that the buttons do not move
		const std::string fault = files.Check(m_Name);
		ImGui::TextDisabled("%s", fault.c_str());

		ImGui::BeginDisabled(!fault.empty());
		const bool isDone = ImGui::Button("Save") || (fault.empty() && ImGui::IsKeyPressed(ImGuiKey_Enter, false));
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (isDone || ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return isDone;
	}
}

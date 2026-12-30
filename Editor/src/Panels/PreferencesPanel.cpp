// Editor/src/Panels/PreferencesPanel.cpp

#include "PreferencesPanel.h"

#include <VizEngine/Engine.h>
#include <VizEngine/GUI/Inspector.h>
#include <VizEngine/Log.h>

#include <imgui_internal.h>  // GetKeyChordName()

#include <algorithm>

namespace Editor
{
	using VizEngine::ComponentField;
	using VizEngine::FieldFile;
	using VizEngine::FieldGroup;

	void PreferencesPanel::AddKeys(FieldFile& file, std::vector<Command>& commands)
	{
		m_Commands = &commands;
		m_Keys = &file.AddGroup("Keys", nullptr);
		for (Command& command : commands)
		{
			ComponentField field;
			field.Name = command.Menu + ": " + command.Name;
			field.Get = [&command](void*) { return &command.Keys; };  // Not in one struct, so without the object
			m_Keys->Type.Fields.push_back(field);
		}
	}

	void PreferencesPanel::CheckKeys(FieldFile& file)
	{
		for (size_t i = 0; i < m_Commands->size(); i++)
		{
			const std::string& keys = (*m_Commands)[i].Keys;
			if (keys.empty() || ToKeys(keys)) continue;
			VP_WARN("\"{}\" cannot be the keys for \"{}\"", keys, m_Keys->Type.Fields[i].Name);
			file.Reset(*m_Keys, i);
		}
	}

	void PreferencesPanel::Draw(bool& isOpen, FieldFile& file, const Theme& theme)
	{
		m_WarningColor = theme.Warning;
		m_HasFocus = false;
		if (!isOpen)
		{
			m_WaitingField = -1;
			return;
		}

		const float unit = ImGui::GetFontSize();
		const ImVec2 room = ImGui::GetMainViewport()->WorkSize;
		ImGui::SetNextWindowSize(ImVec2(std::min(54.0f * unit, room.x), std::min(30.0f * unit, room.y)), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
		if (!ImGui::Begin(m_Name.c_str(), &isOpen))
		{
			m_WaitingField = -1;
			ImGui::End();
			return;
		}
		m_HasFocus = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
		if (IsWaitingForKey())
			ReadKey();

		m_Search.Draw("Search", 16.0f * unit);
		const bool isSearch = m_Search.IsActive();

		if (ImGui::BeginChild("Pages", ImVec2(10.0f * unit, 0.0f), ImGuiChildFlags_Borders))
		{
			for (const FieldGroup& group : file.GetGroups())
			{
				if (!group.Type.InInspector) continue;
				if (m_Page.empty())
					m_Page = group.Type.Name;
				if (ImGui::Selectable(group.Type.Name.c_str(), !isSearch && m_Page == group.Type.Name))
				{
					m_Page = group.Type.Name;
					m_Search.Clear();
				}
			}
		}
		ImGui::EndChild();
		ImGui::SameLine();
		if (ImGui::BeginChild("Options", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
		{
			for (FieldGroup& group : file.GetGroups())
			{
				if (group.Type.InInspector && (isSearch || m_Page == group.Type.Name))
					DrawPage(file, group, isSearch);
			}
		}
		ImGui::EndChild();
		ImGui::End();

		file.Clamp();  // Ctrl and a click on a slider allow any number
	}

	void PreferencesPanel::DrawPage(FieldFile& file, FieldGroup& group, bool isSearch)
	{
		ImGui::PushID(group.Type.Name.c_str());
		bool hasTitle = false;
		bool canReset = false;
		for (size_t i = 0; i < group.Type.Fields.size(); i++)
		{
			const ComponentField& field = group.Type.Fields[i];
			if (field.Hidden)
			{
				canReset |= !file.IsDefault(group, i);  // The page shows it in another way (Chapter 67d)
				continue;
			}
			const std::string words = group.Type.Name + " " + field.Name + " " + field.Help;
			if (isSearch && !m_Search.PassFilter(words.c_str())) continue;
			if (!hasTitle)
				ImGui::SeparatorText(group.Type.Name.c_str());
			hasTitle = true;

			// The button for the default comes first. Without it, the place stays empty, so that nothing moves
			ImGui::PushID(static_cast<int>(i));
			const float size = ImGui::GetFrameHeight();
			if (file.IsDefault(group, i))
			{
				ImGui::Dummy(ImVec2(size, size));
			}
			else
			{
				canReset = true;
				if (ImGui::Button("x", ImVec2(size, size)))
					file.Reset(group, i);
				ImGui::SetItemTooltip("Back to the default");
			}
			ImGui::SameLine();

			ImGui::SetNextItemWidth(14.0f * ImGui::GetFontSize());
			if (&group == m_Keys)
				DrawKey(static_cast<int>(i));
			else if (!DrawOwn || !DrawOwn(field))
				VizEngine::DrawField(VizEngine::Engine::Get().GetUIManager(), field, field.Get(group.Object));
			ImGui::PopID();
		}

		// Chapter 67d
		for (const Part& part : m_Parts)
		{
			if (part.Page == group.Type.Name && (!isSearch || m_Search.PassFilter(part.Words.c_str())))
				part.Draw();
		}

		if (!isSearch && !group.Type.Fields.empty())  // Chapter 73b
		{
			ImGui::Spacing();
			ImGui::BeginDisabled(!canReset);
			if (ImGui::Button("Reset Page"))
			{
				for (size_t i = 0; i < group.Type.Fields.size(); i++)
					file.Reset(group, i);
			}
			ImGui::EndDisabled();
		}
		ImGui::PopID();
	}

	// =========================================================================
	// Keys
	// =========================================================================

	void PreferencesPanel::DrawKey(int field)
	{
		const std::string& keys = (*m_Commands)[field].Keys;
		const bool isWaiting = m_WaitingField == field;
		const char* label = isWaiting ? "Press the keys..." : keys.empty() ? "None" : keys.c_str();
		// All behind ### is the ID, which stays the same with another text
		if (ImGui::Button((std::string(label) + "###Keys").c_str(), ImVec2(14.0f * ImGui::GetFontSize(), 0.0f)))
			m_WaitingField = isWaiting ? -1 : field;
		ImGui::SetItemTooltip("Click, then press the new keys. Escape: leave them. Backspace: none");
		ImGui::SameLine();
		ImGui::TextUnformatted(m_Keys->Type.Fields[field].Name.c_str());

		for (size_t i = 0; i < m_Commands->size() && !keys.empty(); i++)
		{
			if (static_cast<int>(i) == field || ToKeys((*m_Commands)[i].Keys) != ToKeys(keys)) continue;
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(m_WarningColor.x, m_WarningColor.y, m_WarningColor.z, 1.0f), "also %s", (*m_Commands)[i].Name.c_str());
		}
	}

	void PreferencesPanel::ReadKey()
	{
		std::string& keys = (*m_Commands)[m_WaitingField].Keys;
		for (int i = ImGuiKey_NamedKey_BEGIN; i < ImGuiKey_GamepadStart; i++)
		{
			const ImGuiKey key = static_cast<ImGuiKey>(i);
			const bool isModifier = key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper;
			if (isModifier || !ImGui::IsKeyPressed(key, false)) continue;

			if (key == ImGuiKey_Backspace)
				keys.clear();
			else if (key != ImGuiKey_Escape)
				keys = ImGui::GetKeyChordName(ImGui::GetIO().KeyMods | key);
			m_WaitingField = -1;
			return;
		}
	}
}

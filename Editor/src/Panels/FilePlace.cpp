// Editor/src/Panels/FilePlace.cpp

#include "FilePlace.h"
#include "Core/NamedFiles.h"
#include "Core/SceneDocument.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/UIManager.h>

#include <imgui.h>

#include <algorithm>
#include <filesystem>

namespace Editor
{
	void FilePlace::Open(const std::string& folder, const std::string& name, const std::string& ending)
	{
		m_Folders = ListFolders();
		if (std::find(m_Folders.begin(), m_Folders.end(), folder) == m_Folders.end())
			m_Folders.push_back(folder);  // Saving makes it
		m_Folder = folder;
		m_Name = name;
		m_Ending = ending;
	}

	void FilePlace::Draw()
	{
		ImGui::SetNextItemWidth(24.0f * ImGui::GetFontSize());
		if (ImGui::BeginCombo("Folder", m_Folder.c_str()))
		{
			for (const std::string& folder : m_Folders)
			{
				if (ImGui::Selectable(folder.c_str(), folder == m_Folder))
					m_Folder = folder;
			}
			ImGui::EndCombo();
		}
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(24.0f * ImGui::GetFontSize());
		VizEngine::Engine::Get().GetUIManager().InputText("Name", m_Name);

		m_Fault = NamedFiles::CheckName(m_Name);
		std::error_code error;
		m_Exists = m_Fault.empty() && std::filesystem::exists(VizEngine::Paths::Resolve(GetPath()), error);
		ImGui::TextDisabled("%s", m_Exists ? "This file is there already" : m_Fault.c_str());
	}
}

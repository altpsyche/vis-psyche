// Editor/src/Layouts.cpp

#include "Layouts.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Log.h>

#include <imgui.h>
#include <imgui_internal.h>  // MarkIniSettingsDirty()

namespace Editor
{
	Layouts::Layouts() : m_Files(NamedFiles::GetUserFolder("layouts"), ".layout.json") {}

	void Layouts::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Layouts", Options)
			.NotInInspector()
			.Field("Current", &LayoutOptions::Current);
	}

	bool Layouts::DrawMenu(const OpenPanels& open)
	{
		bool wantsDefault = false;
		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("Window"))
			{
				ImGui::Separator();
				if (ImGui::BeginMenu("Layouts"))
				{
					const std::vector<std::string> names = m_Files.List();
					wantsDefault = ImGui::MenuItem("Default", nullptr, Options.Current.empty());
					for (const std::string& name : names)
					{
						if (!ImGui::MenuItem(name.c_str(), nullptr, name == Options.Current)) continue;
						Layout layout;
						if (ReadLayout(m_Files.Find(name), layout))
						{
							m_Next = layout;
							Options.Current = name;
						}
						else
							VP_WARN("The file of the layout \"{}\" is broken", name);
					}
					ImGui::Separator();
					if (!Options.Current.empty() && ImGui::MenuItem(("Save \"" + Options.Current + "\"").c_str()))
						Save(Options.Current, open);
					if (ImGui::MenuItem("Save As..."))
						m_SavePopup.Open("");
					if (ImGui::BeginMenu("Delete", !names.empty()))
					{
						for (const std::string& name : names)
						{
							if (ImGui::MenuItem(name.c_str()) && m_Files.Delete(name) && name == Options.Current)
								Options.Current.clear();
						}
						ImGui::EndMenu();
					}
					ImGui::EndMenu();
				}
				ImGui::EndMenu();
			}
			ImGui::EndMainMenuBar();
		}

		if (m_SavePopup.Draw(m_Files))
		{
			Options.Current = m_SavePopup.GetName();
			Save(Options.Current, open);
		}
		return wantsDefault;
	}

	void Layouts::Save(const std::string& name, const OpenPanels& open)
	{
		WriteLayout(m_Files.GetFile(name), { open, ImGui::SaveIniSettingsToMemory() });
	}

	void Layouts::ApplyNext(OpenPanels& open)
	{
		if (!m_Next) return;
		open = m_Next->Open;
		ImGui::LoadIniSettingsFromMemory(m_Next->Places.c_str(), m_Next->Places.size());
		ImGui::MarkIniSettingsDirty();  // Its own file has the old places
		m_Next.reset();
	}
}

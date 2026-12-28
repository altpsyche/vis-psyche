// Editor/src/Commands.cpp

#include "Commands.h"

#include <imgui_internal.h>  // GetKeyChordName()

namespace Editor
{
	void DrawMenuBar(const std::vector<Command>& commands)
	{
		if (!ImGui::BeginMainMenuBar()) return;

		// ImGui adds to a menu that is already there, so the commands of a menu do not have to be together
		for (const Command& command : commands)
		{
			if (!ImGui::BeginMenu(command.Menu.c_str())) continue;
			const char* keys = command.Keys ? ImGui::GetKeyChordName(command.Keys) : nullptr;
			if (ImGui::MenuItem(command.Name.c_str(), keys, command.IsOn && command.IsOn()))
				command.Run();
			ImGui::EndMenu();
		}
		ImGui::EndMainMenuBar();
	}

	void RunShortcuts(const std::vector<Command>& commands)
	{
		for (const Command& command : commands)
		{
			if (command.Keys && ImGui::Shortcut(command.Keys, ImGuiInputFlags_RouteGlobal))
				command.Run();
		}
	}
}

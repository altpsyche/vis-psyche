// Editor/src/Commands.h
// Chapter 67b: The Editor Program — everything that a menu or a key can start.

#pragma once

#include <imgui.h>

#include <functional>
#include <string>
#include <vector>

namespace Editor
{
	struct Command
	{
		std::string Menu;                // Such as "File". A new name makes a new menu
		std::string Name;
		ImGuiKeyChord Keys = 0;          // Such as ImGuiMod_Ctrl | ImGuiKey_Q. 0: only in the menu
		std::function<void()> Run;
		std::function<bool()> IsOn = {};  // For a switch, which gets a check mark
	};

	/** The menu bar, with the menus in the order of the list. */
	void DrawMenuBar(const std::vector<Command>& commands);

	/** Run the commands whose keys were pressed, whichever panel has the focus. */
	void RunShortcuts(const std::vector<Command>& commands);
}

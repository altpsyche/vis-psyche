// Editor/src/Commands.h
// Chapter 67b: The Editor Program — everything that a menu or a key can start.
// Chapter 67c: Preferences — keys as text, so that they can be changed and saved.
// Chapter 69b: Editing Entities — commands that are not always possible, and menus outside of the menu bar.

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
		std::string Keys;                // Such as "Ctrl+Q". Empty: only in the menu
		std::function<void()> Run;
		std::function<bool()> IsOn = {};  // For a switch, which gets a check mark
		std::function<bool()> IsPossible = {};  // Empty: always (Chapter 69b)
	};

	/** The keys for a text such as "Ctrl+Shift+S", or 0 if it makes no sense (Chapter 67c). */
	ImGuiKeyChord ToKeys(const std::string& text);

	/** The menu bar, with the menus in the order of the list. */
	void DrawMenuBar(const std::vector<Command>& commands);

	/** All commands of one menu, inside of a menu or popup that is open (Chapter 69b). */
	void DrawMenuItems(const std::vector<Command>& commands, const std::string& menu);

	/** Run the commands whose keys were pressed, whichever panel has the focus. */
	void RunShortcuts(const std::vector<Command>& commands);
}

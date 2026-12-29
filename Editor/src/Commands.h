// Editor/src/Commands.h
// Chapter 67b: The Editor Program — everything that a menu or a key can start.
// Chapter 67c: Preferences — keys as text, so that they can be changed and saved.
// Chapter 69b: Editing Entities — commands that are not always possible, and menus outside of the menu bar.
// Chapter 70e: Undo System — names that change, and commands that go on while the key is held.
// Chapter 71d: Gizmos — a menu can be a toolbar too.
// Chapter 71f: Play Mode — buttons that are not always possible.
// Chapter 71g: Game View — while the game has the keys, only a few commands listen.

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

		// Chapter 70e
		std::function<std::string()> Label = {};  // For the menu, instead of the name
		bool Repeats = false;             // While the keys are held. Never while the user holds something else

		std::function<std::string()> Icon = {};  // For the toolbar (Chapter 71d)
		bool WhileGameHasInput = false;   // All other keys belong to the game then (Chapter 71g)
	};

	/** The keys for a text such as "Ctrl+Shift+S", or 0 if it makes no sense (Chapter 67c). */
	ImGuiKeyChord ToKeys(const std::string& text);

	/** The menu bar, with the menus in the order of the list. */
	void DrawMenuBar(const std::vector<Command>& commands);

	/** All commands of one menu, inside of a menu or popup that is open (Chapter 69b). */
	void DrawMenuItems(const std::vector<Command>& commands, const std::string& menu);

	/** The commands of one menu that have an icon, as buttons in a row (Chapter 71d). */
	void DrawToolbar(const std::vector<Command>& commands, const std::string& menu);

	/**
	 * Run the commands whose keys were pressed, whichever panel has the focus.
	 * @param gameHasInput Only those with WhileGameHasInput (Chapter 71g)
	 */
	void RunShortcuts(const std::vector<Command>& commands, bool gameHasInput);
}

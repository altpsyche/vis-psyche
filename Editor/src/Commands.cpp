// Editor/src/Commands.cpp

#include "Commands.h"

#include <map>
#include <sstream>

namespace Editor
{
	ImGuiKeyChord ToKeys(const std::string& text)
	{
		// ImGui knows the name of each key, but not the key of a name
		static const std::map<std::string, ImGuiKeyChord> s_Keys = []
		{
			std::map<std::string, ImGuiKeyChord> keys = {
				{ "Ctrl", ImGuiMod_Ctrl }, { "Shift", ImGuiMod_Shift }, { "Alt", ImGuiMod_Alt }, { "Super", ImGuiMod_Super } };
			for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_GamepadStart; key++)  // The keyboard comes first
				keys.emplace(ImGui::GetKeyName(static_cast<ImGuiKey>(key)), key);
			return keys;
		}();

		ImGuiKeyChord result = 0;
		std::istringstream stream(text);
		std::string name;
		while (std::getline(stream, name, '+'))
		{
			const auto key = s_Keys.find(name);
			if (key == s_Keys.end()) return 0;
			if ((result & ~ImGuiMod_Mask_) && (key->second & ~ImGuiMod_Mask_)) return 0;  // Two keys
			result |= key->second;
		}
		return (result & ~ImGuiMod_Mask_) ? result : 0;  // Ctrl alone is no command
	}

	static void DrawMenuItem(const Command& command)
	{
		const std::string label = (command.Label ? command.Label() : command.Name) + "###" + command.Name;  // One item, whatever its text is
		if (ImGui::MenuItem(label.c_str(), command.Keys.c_str(), command.IsOn && command.IsOn(), !command.IsPossible || command.IsPossible()))
			command.Run();
	}

	void DrawMenuItems(const std::vector<Command>& commands, const std::string& menu)
	{
		for (const Command& command : commands)
		{
			if (command.Menu == menu)
				DrawMenuItem(command);
		}
	}

	void DrawMenuBar(const std::vector<Command>& commands)
	{
		if (!ImGui::BeginMainMenuBar()) return;

		// ImGui adds to a menu that is already there, so the commands of a menu do not have to be together
		for (const Command& command : commands)
		{
			if (!ImGui::BeginMenu(command.Menu.c_str())) continue;
			DrawMenuItem(command);
			ImGui::EndMenu();
		}
		ImGui::EndMainMenuBar();
	}

	void DrawToolbar(const std::vector<Command>& commands, const std::string& menu)
	{
		for (const Command& command : commands)
		{
			if (command.Menu != menu || !command.Icon) continue;
			const bool isOn = command.IsOn && command.IsOn();
			ImGui::PushStyleColor(ImGuiCol_Button, isOn ? ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive) : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
			ImGui::BeginDisabled(command.IsPossible && !command.IsPossible());  // Chapter 71f
			if (ImGui::Button((command.Icon() + "###" + command.Name).c_str()))
				command.Run();
			ImGui::EndDisabled();
			ImGui::PopStyleColor();
			const std::string name = command.Label ? command.Label() : command.Name;
			ImGui::SetItemTooltip("%s", (command.Keys.empty() ? name : name + " (" + command.Keys + ")").c_str());
			ImGui::SameLine(0.0f, 0.25f * ImGui::GetStyle().ItemSpacing.x);
		}
	}

	void RunShortcuts(const std::vector<Command>& commands, bool gameHasInput)
	{
		for (const Command& command : commands)
		{
			if (gameHasInput && !command.WhileGameHasInput) continue;  // Chapter 71g
			const ImGuiKeyChord keys = ToKeys(command.Keys);
			// In a text field, Delete belongs to the text. ImGui knows that only for keys that write something (Chapter 69b)
			if (!(keys & ImGuiMod_Mask_) && ImGui::GetIO().WantTextInput) continue;
			if (command.Repeats && ImGui::IsAnyItemActive()) continue;  // Half of a drag is no step (Chapter 70e)
			const ImGuiInputFlags flags = ImGuiInputFlags_RouteGlobal | (command.Repeats ? ImGuiInputFlags_Repeat : ImGuiInputFlags_None);
			if (keys && ImGui::Shortcut(keys, flags) && (!command.IsPossible || command.IsPossible()))
				command.Run();
		}
	}
}

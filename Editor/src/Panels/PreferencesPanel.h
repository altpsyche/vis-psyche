// Editor/src/Panels/PreferencesPanel.h
// Chapter 67c: Preferences — all options of the editor in one window.

#pragma once

#include "Commands.h"

#include <VizEngine/Core/FieldFile.h>

#include <imgui.h>

#include <string>
#include <vector>

namespace Editor
{
	/**
	 * A page for each group in the file. It knows no single option, so a new one appears by itself.
	 */
	class PreferencesPanel
	{
	public:
		static constexpr const char* Name = "Preferences";

		/** One more page, with the keys of all commands. The list must not grow after this. */
		void AddKeys(VizEngine::FieldFile& file, std::vector<Command>& commands);

		/** Keys that make no sense go back to their default. After loading. */
		void CheckKeys(VizEngine::FieldFile& file);

		void Draw(bool& isOpen, VizEngine::FieldFile& file);

		/** The next key belongs to this window. No command must run now. */
		bool IsWaitingForKey() const { return m_WaitingField >= 0; }

	private:
		void DrawPage(VizEngine::FieldFile& file, VizEngine::FieldGroup& group, bool isSearch);
		void DrawKey(int field);
		void ReadKey();

		std::vector<Command>* m_Commands = nullptr;
		VizEngine::FieldGroup* m_Keys = nullptr;
		int m_WaitingField = -1;  // Index of the command

		std::string m_Page;       // Name of the group. Empty: the first one
		ImGuiTextFilter m_Search;
	};
}

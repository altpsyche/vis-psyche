// Editor/src/Panels/PreferencesPanel.h
// Chapter 67c: Preferences — all options of the editor in one window.
// Chapter 67d: Themes and Layouts — a page can have a part that is no list of fields.
// Chapter 73: Project Settings — also for the options of a project, and a field can have a widget of its own.

#pragma once

#include "Commands.h"
#include "Core/Theme.h"

#include <VizEngine/Core/FieldFile.h>

#include <imgui.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Editor
{
	/**
	 * A page for each group in the file. It knows no single option, so a new one appears by itself.
	 */
	class PreferencesPanel
	{
	public:
		/** @param name The title of the window */
		explicit PreferencesPanel(std::string name) : m_Name(std::move(name)) {}

		/** Draws the widget and the name of a field. @return False: draw the usual one (Chapter 73) */
		std::function<bool(const VizEngine::ComponentField& field)> DrawOwn;

		/** One more page, with the keys of all commands. The list must not grow after this. */
		void AddKeys(VizEngine::FieldFile& file, std::vector<Command>& commands);

		/** Keys that make no sense go back to their default. After loading. */
		void CheckKeys(VizEngine::FieldFile& file);

		/** Something below the fields of a page (Chapter 67d). The search looks for the words. */
		void AddPart(const std::string& page, const std::string& words, std::function<void()> draw) { m_Parts.push_back({ page, words, std::move(draw) }); }

		void Draw(bool& isOpen, VizEngine::FieldFile& file, const Theme& theme);

		/** The next key belongs to this window. No command must run now. */
		bool IsWaitingForKey() const { return m_WaitingField >= 0; }

		bool HasFocus() const { return m_HasFocus; }  // Chapter 73

	private:
		void DrawPage(VizEngine::FieldFile& file, VizEngine::FieldGroup& group, bool isSearch);
		void DrawKey(int field);
		void ReadKey();

		struct Part
		{
			std::string Page;
			std::string Words;
			std::function<void()> Draw;
		};
		std::string m_Name;
		bool m_HasFocus = false;
		std::vector<Part> m_Parts;
		glm::vec3 m_WarningColor{ 1.0f };

		std::vector<Command>* m_Commands = nullptr;
		VizEngine::FieldGroup* m_Keys = nullptr;
		int m_WaitingField = -1;  // Index of the command

		std::string m_Page;       // Name of the group. Empty: the first one
		ImGuiTextFilter m_Search;
	};
}

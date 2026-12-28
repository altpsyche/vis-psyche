// Editor/src/Layouts.h
// Chapter 67d: Themes and Layouts — arrangements of the panels, with names.

#pragma once

#include "Core/Layout.h"
#include "Core/NamedFiles.h"
#include "Panels/NamePopup.h"

#include <VizEngine/Core/FieldFile.h>

#include <optional>
#include <string>

namespace Editor
{
	/**
	 * A saved layout changes only when the user saves it again. ImGui keeps the panels as they are now
	 * in its own file, as before.
	 */
	class Layouts
	{
	public:
		struct LayoutOptions
		{
			std::string Current;  // The last one that was chosen. Empty: the default one
		} Options;

		Layouts();
		void DescribeOptions(VizEngine::FieldFile& file);

		/** Adds to the menu "Window". @return True if the user wants the default layout */
		bool DrawMenu(const OpenPanels& open);

		/** Between two frames: ImGui builds its windows again. */
		void ApplyNext(OpenPanels& open);

	private:
		void Save(const std::string& name, const OpenPanels& open);

		NamedFiles m_Files;
		NamePopup m_SavePopup{ "Save Layout" };
		std::optional<Layout> m_Next;
	};
}

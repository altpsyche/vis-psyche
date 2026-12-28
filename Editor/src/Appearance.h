// Editor/src/Appearance.h
// Chapter 67d: Themes and Layouts — the theme, the fonts and the sizes of the editor.
// Chapter 69: Scene Hierarchy — a font with icons.

#pragma once

#include "Core/NamedFiles.h"
#include "Core/Style.h"
#include "Core/Theme.h"
#include "Panels/NamePopup.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/FileWatch.h>

#include <string>
#include <vector>

namespace Editor
{
	struct AppearanceOptions : StyleOptions
	{
		std::string Theme = "dark";
		bool OwnAccent = false;
		glm::vec3 Accent{ 0.69f, 0.561f, 0.753f };
	};

	class Appearance
	{
	public:
		AppearanceOptions Options;

		Appearance();

		void LoadFonts();  // Before the first frame
		void DescribeOptions(VizEngine::FieldFile& file);

		/** In each frame. Notices another theme, a changed file and a color that was changed here. */
		void Update();

		/** Between two frames: the sizes must not change while ImGui places something. */
		void ApplyStyle();

		/** List of the themes and their colors, for the preferences. */
		void DrawTheme();

		/** With the accent of the user, if there is one. */
		Theme GetTheme() const;

		/** All characters have the same width. nullptr if there is no such font, which leaves the font as it is. */
		ImFont* GetCodeFont() const { return m_CodeFont; }

	private:
		void LoadTheme();

		NamedFiles m_Files;
		std::vector<std::string> m_Names;
		NamePopup m_CopyPopup{ "Copy Theme" };

		std::string m_Loaded;            // Name of the theme that we have tried to read
		std::filesystem::path m_File;
		bool m_CanChange = false;        // It is one of the user, and it could be read
		Theme m_Theme;
		Theme m_Saved;                   // The same as in the file
		VizEngine::FileWatch m_Watch;
		double m_NextLook = 0.0;

		StyleOptions m_Sizes;            // Those in use
		ImFont* m_CodeFont = nullptr;
	};
}

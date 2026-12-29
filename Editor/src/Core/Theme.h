// Editor/src/Core/Theme.h
// Chapter 67d: Themes and Layouts — the colors of the editor, by what they mean.
// Chapter 71: Selecting in the Viewport — the outlines.
// Chapter 71b: Viewport Helpers — the grid.
// Chapter 71d: Gizmos — the axes.
// Chapter 71f: Play Mode — the frame while the game plays.

#pragma once

#include <glm.hpp>

#include <filesystem>

namespace VizEngine { class FieldFile; }

namespace Editor
{
	/** Without a file, these are the colors of "dark". */
	struct Theme
	{
		glm::vec3 Background{ 0.055f, 0.055f, 0.063f };  // Behind the panels: menu bar, titles, tabs
		glm::vec3 Panel{ 0.094f, 0.094f, 0.106f };
		glm::vec3 Popup{ 0.118f, 0.118f, 0.133f };       // Menus and help
		glm::vec3 Field{ 0.153f, 0.153f, 0.169f };       // Where a value can be changed
		glm::vec3 Button{ 0.196f, 0.196f, 0.216f };
		glm::vec3 Line{ 0.196f, 0.196f, 0.216f };
		glm::vec3 Text{ 0.894f, 0.886f, 0.902f };
		glm::vec3 DimText{ 0.604f, 0.588f, 0.631f };
		glm::vec3 Accent{ 0.69f, 0.561f, 0.753f };       // What is selected, switched on or moved
		glm::vec3 Warning{ 1.0f, 0.8f, 0.302f };
		glm::vec3 Error{ 1.0f, 0.4f, 0.349f };
		glm::vec3 Outline{ 1.0f, 0.6f, 0.0f };           // Around what is selected in the viewport (Chapter 71)
		glm::vec3 Pointed{ 1.0f, 1.0f, 1.0f };           // Around what is below the mouse
		glm::vec3 Grid{ 0.75f, 0.75f, 0.75f };             // On the ground (Chapter 71b)
		glm::vec3 AxisX{ 0.93f, 0.27f, 0.32f };          // Handles (Chapter 71d)
		glm::vec3 AxisY{ 0.47f, 0.78f, 0.25f };
		glm::vec3 AxisZ{ 0.27f, 0.53f, 0.96f };
		glm::vec3 Playing{ 0.25f, 0.65f, 0.42f };        // Around the game (Chapter 71f)

		bool operator==(const Theme&) const = default;
	};

	void DescribeTheme(VizEngine::FieldFile& file, Theme& theme);

	/** A color that the file does not have is the one of "dark". If the file is broken, the theme stays as it was. */
	bool ReadTheme(const std::filesystem::path& file, Theme& theme);
	void WriteTheme(const std::filesystem::path& file, Theme theme);

	/** From 1, the same brightness, to 21, black on white. Text needs 4.5 (WCAG 2). */
	float GetContrast(const glm::vec3& a, const glm::vec3& b);

	/** The first color, or black or white if nobody could read it on this background. */
	glm::vec3 MakeReadable(const glm::vec3& color, const glm::vec3& background);
}

// Editor/src/Core/Style.h
// Chapter 67d: Themes and Layouts — everything that ImGui wants to know about the look.

#pragma once

#include "Theme.h"

#include <imgui.h>

namespace Editor
{
	/** The sizes. They are options of the user and stay the same in each theme. */
	struct StyleOptions
	{
		float FontSize = 15.0f;
		float Scale = 1.0f;     // Of the whole interface
		float Corners = 3.0f;   // Radius
		float Spacing = 1.0f;   // Factor
		bool Borders = false;   // Around fields and buttons
	};

	/** A new style each time, so a change never adds to the one before. Needs no window. */
	ImGuiStyle MakeStyle(const Theme& theme, const StyleOptions& options, float displayScale);
}

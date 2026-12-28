// Editor/src/Core/Style.cpp

#include "Style.h"

#include <algorithm>
#include <initializer_list>

namespace Editor
{
	static void SetColors(ImGuiStyle& style, const Theme& theme)
	{
		// What nobody sets is pink. ImGui gets new colors now and then, and a test looks for this one
		std::fill(std::begin(style.Colors), std::end(style.Colors), ImVec4(1.0f, 0.0f, 1.0f, 1.0f));

		const auto set = [&style](const glm::vec3& color, float alpha, std::initializer_list<ImGuiCol> places)
		{
			for (ImGuiCol place : places)
				style.Colors[place] = ImVec4(color.x, color.y, color.z, alpha);
		};
		const auto accent = [&theme](float part) { return glm::mix(theme.Panel, theme.Accent, part); };
		const glm::vec3 black(0.0f);

		set(theme.Background, 1.0f, { ImGuiCol_MenuBarBg, ImGuiCol_DockingEmptyBg, ImGuiCol_TitleBg, ImGuiCol_TitleBgActive,
			ImGuiCol_TitleBgCollapsed, ImGuiCol_Tab, ImGuiCol_TabDimmed });
		set(theme.Panel, 1.0f, { ImGuiCol_WindowBg, ImGuiCol_TabSelected, ImGuiCol_TabDimmedSelected });
		set(theme.Popup, 1.0f, { ImGuiCol_PopupBg });
		set(theme.Field, 1.0f, { ImGuiCol_FrameBg });
		set(glm::mix(theme.Field, theme.Text, 0.08f), 1.0f, { ImGuiCol_FrameBgHovered });
		set(glm::mix(theme.Field, theme.Text, 0.15f), 1.0f, { ImGuiCol_FrameBgActive });
		set(theme.Button, 1.0f, { ImGuiCol_Button, ImGuiCol_TableHeaderBg });
		set(glm::mix(theme.Button, theme.Accent, 0.3f), 1.0f, { ImGuiCol_ButtonHovered, ImGuiCol_TabHovered });
		set(glm::mix(theme.Button, theme.Accent, 0.4f), 1.0f, { ImGuiCol_ButtonActive });

		set(theme.Text, 1.0f, { ImGuiCol_Text, ImGuiCol_InputTextCursor, ImGuiCol_UnsavedMarker });
		set(theme.DimText, 1.0f, { ImGuiCol_TextDisabled });
		set(theme.Text, 0.04f, { ImGuiCol_TableRowBgAlt });

		set(theme.Line, 1.0f, { ImGuiCol_Border, ImGuiCol_Separator, ImGuiCol_TableBorderStrong, ImGuiCol_TreeLines });
		set(theme.Line, 0.5f, { ImGuiCol_TableBorderLight });
		set(glm::mix(theme.Panel, theme.Text, 0.25f), 1.0f, { ImGuiCol_ScrollbarGrab, ImGuiCol_ResizeGrip });

		// From a selected row to the handle of a slider, the accent becomes stronger
		set(accent(0.33f), 1.0f, { ImGuiCol_Header });
		set(accent(0.39f), 1.0f, { ImGuiCol_HeaderHovered });
		set(accent(0.45f), 1.0f, { ImGuiCol_HeaderActive, ImGuiCol_CheckboxSelectedBg });
		set(accent(0.64f), 1.0f, { ImGuiCol_SliderGrab, ImGuiCol_ScrollbarGrabHovered, ImGuiCol_SeparatorHovered,
			ImGuiCol_ResizeGripHovered, ImGuiCol_PlotHistogram });
		set(theme.Accent, 1.0f, { ImGuiCol_SliderGrabActive, ImGuiCol_ScrollbarGrabActive, ImGuiCol_SeparatorActive,
			ImGuiCol_ResizeGripActive, ImGuiCol_TabSelectedOverline, ImGuiCol_PlotLines, ImGuiCol_PlotLinesHovered,
			ImGuiCol_PlotHistogramHovered, ImGuiCol_TextLink, ImGuiCol_DragDropTarget, ImGuiCol_NavCursor, ImGuiCol_NavWindowingHighlight });
		set(theme.Accent, 0.4f, { ImGuiCol_TextSelectedBg, ImGuiCol_DockingPreview });
		set(theme.Accent, 0.15f, { ImGuiCol_DragDropTargetBg });
		set(MakeReadable(theme.Text, accent(0.45f)), 1.0f, { ImGuiCol_CheckMark });

		set(black, 0.5f, { ImGuiCol_NavWindowingDimBg, ImGuiCol_ModalWindowDimBg });
		set(black, 0.0f, { ImGuiCol_ChildBg, ImGuiCol_BorderShadow, ImGuiCol_TableRowBg, ImGuiCol_ScrollbarBg, ImGuiCol_TabDimmedSelectedOverline });
	}

	ImGuiStyle MakeStyle(const Theme& theme, const StyleOptions& options, float displayScale)
	{
		ImGuiStyle style;
		SetColors(style, theme);

		style.WindowRounding = style.ChildRounding = style.PopupRounding = options.Corners;
		style.FrameRounding = style.GrabRounding = style.TabRounding = style.ScrollbarRounding = options.Corners;
		style.FrameBorderSize = options.Borders ? 1.0f : 0.0f;

		for (ImVec2* space : { &style.WindowPadding, &style.FramePadding, &style.CellPadding, &style.ItemSpacing, &style.ItemInnerSpacing })
			*space = ImVec2(space->x * options.Spacing, space->y * options.Spacing);

		// ImGui makes the letters again in each size, so they stay sharp
		const float scale = displayScale * options.Scale;
		style.ScaleAllSizes(scale);
		style.FontSizeBase = options.FontSize;
		style.FontScaleDpi = scale;
		return style;
	}
}

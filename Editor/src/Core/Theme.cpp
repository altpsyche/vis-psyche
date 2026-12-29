// Editor/src/Core/Theme.cpp

#include "Theme.h"

#include <VizEngine/Core/FieldFile.h>

#include <cmath>
#include <utility>

namespace Editor
{
	void DescribeTheme(VizEngine::FieldFile& file, Theme& theme)
	{
		file.AddGroup("Colors", theme)
			.Color("Background", &Theme::Background).Help("Menu bar, titles and tabs")
			.Color("Panel", &Theme::Panel)
			.Color("Popup", &Theme::Popup).Help("Menus and help")
			.Color("Field", &Theme::Field).Help("Where a value can be changed")
			.Color("Button", &Theme::Button)
			.Color("Line", &Theme::Line)
			.Color("Text", &Theme::Text)
			.Color("Dim Text", &Theme::DimText)
			.Color("Accent", &Theme::Accent).Help("What is selected, switched on or moved. The shades of it are calculated")
			.Color("Warning", &Theme::Warning)
			.Color("Error", &Theme::Error)
			.Color("Outline", &Theme::Outline).Help("Around what is selected in the viewport")
			.Color("Pointed", &Theme::Pointed).Help("Around what is below the mouse in the viewport")
			.Color("Grid", &Theme::Grid).Help("On the ground in the viewport")
			.Color("X Axis", &Theme::AxisX).Help("Of the handles in the viewport")
			.Color("Y Axis", &Theme::AxisY)
			.Color("Z Axis", &Theme::AxisZ)
			.Color("Playing", &Theme::Playing).Help("Around the viewport and in the menu bar while the game plays. Held: the color of a warning, after an error: that of an error");
	}

	bool ReadTheme(const std::filesystem::path& file, Theme& theme)
	{
		Theme read;
		VizEngine::FieldFile fields(file);
		DescribeTheme(fields, read);
		if (!fields.Read()) return false;
		theme = read;
		return true;
	}

	void WriteTheme(const std::filesystem::path& file, Theme theme)
	{
		VizEngine::FieldFile fields(file);
		DescribeTheme(fields, theme);
		fields.Save();
	}

	// How bright a color looks. The numbers of a color are not proportional to its light (Chapter 38)
	static float GetLuminance(const glm::vec3& color)
	{
		glm::vec3 light;
		for (int i = 0; i < 3; i++)
			light[i] = color[i] <= 0.04045f ? color[i] / 12.92f : std::pow((color[i] + 0.055f) / 1.055f, 2.4f);
		return glm::dot(light, glm::vec3(0.2126f, 0.7152f, 0.0722f));
	}

	float GetContrast(const glm::vec3& a, const glm::vec3& b)
	{
		float light = GetLuminance(a), dark = GetLuminance(b);
		if (light < dark)
			std::swap(light, dark);
		return (light + 0.05f) / (dark + 0.05f);
	}

	glm::vec3 MakeReadable(const glm::vec3& color, const glm::vec3& background)
	{
		if (GetContrast(color, background) >= 4.5f) return color;
		const glm::vec3 black(0.0f), white(1.0f);
		return GetContrast(black, background) > GetContrast(white, background) ? black : white;
	}
}

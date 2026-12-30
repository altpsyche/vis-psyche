// Editor/src/Core/GameScreen.h
// Chapter 71g: Game View — the shape and the size of the picture that the players see.

#pragma once

#include <glm.hpp>

#include <string>
#include <vector>

namespace Editor
{
	struct GameScreen
	{
		std::string Name;
		int Width = 0;              // With IsExact, in pixels. Otherwise only the shape. 0: as the panel is
		int Height = 0;
		bool IsExact = false;

		float GetRatio() const { return Width > 0 ? static_cast<float>(Width) / Height : 16.0f / 9.0f; }
	};

	/** The last one has no size here. It is the window that the project settings ask for (Chapter 73). */
	inline constexpr const char* ProjectScreen = "Window of the Project";
	const std::vector<GameScreen>& GetGameScreens();

	/** Where the picture is in its panel, and how many pixels it has. */
	struct ScreenPlace
	{
		glm::vec2 Corner = glm::vec2(0.0f);  // In the units of ImGui
		glm::vec2 Size = glm::vec2(0.0f);
		glm::ivec2 Pixels = glm::ivec2(0);
	};

	/** @param pixels How many pixels one unit of ImGui has */
	ScreenPlace PlaceScreen(const GameScreen& screen, const glm::vec2& corner, const glm::vec2& size, const glm::vec2& pixels);
}

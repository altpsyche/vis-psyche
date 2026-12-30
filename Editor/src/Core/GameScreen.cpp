// Editor/src/Core/GameScreen.cpp

#include "GameScreen.h"

#include <algorithm>

namespace Editor
{
	const std::vector<GameScreen>& GetGameScreens()
	{
		static const std::vector<GameScreen> s_Screens = {
			{ "Free" },
			{ "16:9", 16, 9 },
			{ "16:10", 16, 10 },
			{ "21:9", 21, 9 },
			{ "4:3", 4, 3 },
			{ "1280 x 720", 1280, 720, true },
			{ "1920 x 1080", 1920, 1080, true },
			{ "2560 x 1440", 2560, 1440, true },
			{ "3840 x 2160", 3840, 2160, true },
			{ ProjectScreen } };
		return s_Screens;
	}

	ScreenPlace PlaceScreen(const GameScreen& screen, const glm::vec2& corner, const glm::vec2& size, const glm::vec2& pixels)
	{
		if (size.x <= 0.0f || size.y <= 0.0f) return {};
		glm::vec2 fitted = size;
		if (screen.Width > 0)
		{
			// As large as possible. There are bars at two sides
			const float ratio = screen.GetRatio();
			fitted = { std::min(size.x, size.y * ratio), std::min(size.y, size.x / ratio) };
		}

		// On whole pixels, or a picture that fits would be blurred
		const glm::ivec2 shown = glm::round(fitted * pixels);
		fitted = glm::vec2(shown) / pixels;
		const glm::vec2 place = glm::floor((corner + 0.5f * (size - fitted)) * pixels) / pixels;
		return { place, fitted, screen.IsExact ? glm::ivec2(screen.Width, screen.Height) : shown };
	}
}

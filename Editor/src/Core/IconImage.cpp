// Editor/src/Core/IconImage.cpp

#include "IconImage.h"

// ImGui brings this library along, and keeps its own copy to itself. So do we
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4505)  // Functions that nobody calls
#endif
#include <imstb_truetype.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <algorithm>
#include <fstream>
#include <iterator>

namespace Editor
{
	// Each letter gets a square, and a border around it in which the distance goes down to 0
	static constexpr int s_Letter = 48;
	static constexpr int s_Border = 8;
	static constexpr int s_Cell = s_Letter + 2 * s_Border;

	// The number of the letter in Unicode. All icons are in a range that takes three bytes in UTF-8
	static int GetCode(const std::string& letter)
	{
		if (letter.size() != 3) return 0;
		return (letter[0] & 0x0F) << 12 | (letter[1] & 0x3F) << 6 | (letter[2] & 0x3F);
	}

	IconImage MakeIconImage(const std::filesystem::path& font, const std::set<std::string>& letters)
	{
		std::ifstream stream(font, std::ios::binary);
		const std::vector<unsigned char> bytes{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
		stbtt_fontinfo info;
		if (letters.empty() || bytes.empty() || !stbtt_InitFont(&info, bytes.data(), 0)) return {};

		IconImage image;
		image.Width = s_Cell * static_cast<int>(letters.size());
		image.Height = s_Cell;
		image.Pixels.resize(static_cast<size_t>(image.Width) * image.Height);
		int left = 0;
		for (const std::string& letter : letters)
		{
			const int glyph = stbtt_FindGlyphIndex(&info, GetCode(letter));
			int x0, y0, x1, y1;
			if (glyph == 0 || !stbtt_GetGlyphBox(&info, glyph, &x0, &y0, &x1, &y1)) continue;

			// A wide letter such as the camera should not be larger than the others
			const float scale = static_cast<float>(s_Letter) / std::max(x1 - x0, y1 - y0);
			int width, height, offsetX, offsetY;
			unsigned char* field = stbtt_GetGlyphSDF(&info, scale, glyph, s_Border, 128, 128.0f / s_Border,
				&width, &height, &offsetX, &offsetY);
			if (!field) continue;
			const int shownWidth = std::min(width, s_Cell), shownHeight = std::min(height, s_Cell);
			const int x = left + (s_Cell - shownWidth) / 2, y = (s_Cell - shownHeight) / 2;
			for (int row = 0; row < shownHeight; row++)
				std::copy_n(field + row * width, shownWidth, image.Pixels.begin() + (y + row) * image.Width + x);
			stbtt_FreeSDF(field, nullptr);

			image.Areas[letter] = glm::vec4(static_cast<float>(left) / image.Width, 0.0f,
				static_cast<float>(left + s_Cell) / image.Width, 1.0f);
			left += s_Cell;
		}
		return image;
	}
}

// Editor/src/Core/IconImage.h
// Chapter 71b: Viewport Helpers — letters of the icon font as an image for IconPass.

#pragma once

#include <glm.hpp>

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	struct IconImage
	{
		int Width = 0;
		int Height = 0;
		// One byte for each pixel: how far it is from the edge of the letter. 128 is the edge, inside is more.
		// Unlike a picture of the letter, it can be drawn in any size and stays sharp
		std::vector<unsigned char> Pixels;
		std::map<std::string, glm::vec4> Areas;  // As in ViewIcon. A letter that the font does not have is missing
	};

	/** Empty if the font cannot be read. */
	IconImage MakeIconImage(const std::filesystem::path& font, const std::set<std::string>& letters);
}

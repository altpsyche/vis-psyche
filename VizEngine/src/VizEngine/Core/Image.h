// VizEngine/src/VizEngine/Core/Image.h
// Chapter 72c: Thumbnails — pixels in memory: read from a file, made smaller, written as PNG. Without OpenGL.

#pragma once

#include "VizEngine/Core.h"

#include "glm.hpp"

#include <filesystem>
#include <vector>

namespace VizEngine
{
	/** Different threads can work on different images, because nothing here needs the GPU. */
	struct VizEngine_API Image
	{
		int Width = 0;
		int Height = 0;
		std::vector<unsigned char> Pixels;  // Red, green, blue and alpha. The highest row comes first, as in a file

		bool IsEmpty() const { return Pixels.empty(); }

		/**
		 * An HDR file gets a brightness that shows its colors.
		 * @param maxSize The longer side is not longer than this. 0: as it is
		 * @return An empty image if the file cannot be read
		 */
		static Image Read(const std::filesystem::path& file, int maxSize = 0);

		/** Width and height, only from the beginning of the file. 0 if it cannot be read. */
		static glm::ivec2 ReadSize(const std::filesystem::path& file);

		bool Write(const std::filesystem::path& file) const;  // As PNG

		void Shrink(int maxSize);
		void Flip();  // OpenGL has the lowest row first
	};
}

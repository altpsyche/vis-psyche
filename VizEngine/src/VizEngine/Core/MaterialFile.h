// VizEngine/src/VizEngine/Core/MaterialFile.h
// Chapter 56b: Shared Materials — a material as a small JSON file.
// Most code asks Assets for a material. These functions are the part that knows the file.

#pragma once

#include "VizEngine/Core.h"
#include <filesystem>

namespace VizEngine
{
	struct Material;

	/**
	 * Read a file. A value that is missing or makes no sense keeps its default, and the log says why.
	 * @return False if there is no such file, or if it is not valid JSON. Then the material is unchanged
	 */
	VizEngine_API bool LoadMaterial(const std::filesystem::path& file, Material& material);

	/**
	 * Write a file, and its folder if necessary. Textures are saved as their asset IDs.
	 * @return False if that is not possible
	 */
	VizEngine_API bool SaveMaterial(const std::filesystem::path& file, const Material& material);
}

// Editor/src/Core/PictureFolder.h
// Chapter 72c: Thumbnails — pictures of assets in a folder of the user. All functions can run in any thread.

#pragma once

#include <VizEngine/Core/Image.h>

#include <cstdint>
#include <filesystem>
#include <string>

namespace Editor
{
	/**
	 * The name is made from everything that the picture depends on. So a picture that is too old has another name,
	 * and nobody finds it any more.
	 * @param stamp What the asset was like
	 */
	std::filesystem::path GetPictureFile(const std::filesystem::path& folder, const std::string& id, const std::string& stamp);

	/** Also notes that somebody needs it, for ShrinkFolder(). A file that is broken goes away. */
	VizEngine::Image ReadPicture(const std::filesystem::path& file);

	void WritePicture(const std::filesystem::path& file, const VizEngine::Image& picture);

	/** Deletes the pictures that nobody has needed for the longest time. @param size In bytes, of all pictures that may stay */
	void ShrinkFolder(const std::filesystem::path& folder, std::uintmax_t size);
}

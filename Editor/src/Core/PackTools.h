// Editor/src/Core/PackTools.h
// Chapter 73d: Pack Files — a pack out of a folder, and files out of a pack.

#pragma once

#include <VizEngine/Core/PackFile.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Editor
{
	/**
	 * For the packs that replace a part of a game, such as Gems.1.pack.
	 * @param folder Has a folder "assets" or "engine" in it, like an exported game
	 * @return What went wrong, or an empty text
	 */
	std::string PackFolder(const std::filesystem::path& folder, const std::filesystem::path& file);

	/** False if this name leads out of the folder that somebody has chosen for it. */
	bool IsSafeName(const std::string& name);

	/** With their folders. Files that are there already stay. @return What went wrong, or an empty text */
	std::string TakeOut(const VizEngine::PackFile& pack, const std::vector<VizEngine::PackEntry>& entries, const std::filesystem::path& folder);
}

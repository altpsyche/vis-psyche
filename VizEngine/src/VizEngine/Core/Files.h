// VizEngine/src/VizEngine/Core/Files.h
// Chapter 73d: Pack Files — the one place that knows if a file is on the disk or in a pack.

#pragma once

#include "VizEngine/Core.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace VizEngine
{
	/**
	 * Reads what Paths::Resolve() returns. In a finished game, that is a path such as "Gems.pack/assets/story.txt",
	 * and std::ifstream cannot open it. All functions can run in any thread.
	 */
	class VizEngine_API Files
	{
	public:
		/** The whole file, byte for byte. @return Nothing if it does not exist or is damaged */
		static std::optional<std::string> Read(const std::filesystem::path& file);

		/** Is there such a file or folder? */
		static bool Exists(const std::filesystem::path& path);

		/** The names of the files in this folder, without those in the folders below. */
		static std::vector<std::string> List(const std::filesystem::path& folder);

		/** Why the pack with this file cannot be used. Empty if all is well, or if it is in no pack. */
		static std::string GetFault(const std::filesystem::path& path);

		/** The next call reads the lists of all packs again. */
		static void ForgetPacks();
	};
}

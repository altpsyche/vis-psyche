// Editor/src/Core/AssetFiles.h
// Chapter 72c: Thumbnails — which files an asset is made from, without loading it.

#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Editor
{
	/** A material is not only its own file. It looks different too when one of its textures changes. */
	struct FilesBehind
	{
		std::vector<std::string> Files;  // The asset itself comes first
		std::string Stamp;               // Time and size of each of them. Another text means that something has changed
		std::filesystem::file_time_type Newest = std::filesystem::file_time_type::min();
	};

	/** Reads the text of the files, and remembers it. Only for one thread at a time. */
	class AssetFiles
	{
	public:
		/** Everything that this asset uses, and what those files use. For a part of a model, the files of the whole model. */
		FilesBehind Look(const std::string& id);

	private:
		struct File
		{
			std::filesystem::file_time_type Time = std::filesystem::file_time_type::min();
			std::uintmax_t Size = 0;
			std::vector<std::string> Uses;
		};
		const File& Read(const std::string& path);

		std::map<std::string, File> m_Known;
	};
}

// Editor/src/Core/AssetFiles.h
// Chapter 72c: Thumbnails — which files an asset is made from, without loading it.
// Chapter 72d: Changing Files — GetUses, and other names in the text of a file.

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

		/** Only what this file names itself (Chapter 72d). */
		const std::vector<std::string>& GetUses(const std::string& path) { return Read(path).Uses; }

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

	// ----- Other names (Chapter 72d) -----

	/** The new path by the old one. A folder takes everything inside along. */
	using NewNames = std::map<std::string, std::string>;

	/** For a file, a folder or a part such as "assets/a.glb#mesh/0". The same ID if it does not change. */
	std::string GetNewName(const std::string& id, const NewNames& names);

	/** In a text of ours: a scene, a prefab, a material, or a step of the history. Everything else stays as it is. */
	std::string ReplaceNames(const std::string& text, const NewNames& names);

	/** The same for a .gltf or .glb file. It names its files relative to its own folder, which can change too. */
	std::string ReplaceNamesInModel(const std::string& text, const std::string& path, const NewNames& names, bool isMoved);

	/** Can this file name others? */
	bool HasNames(const std::string& path);

	/** All paths that a text of ours names, without parts. */
	std::vector<std::string> FindNames(const std::string& text);
}

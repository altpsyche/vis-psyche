// Editor/src/Core/ImportSources.h
// Chapter 72f: File Dialog — where the files of the project came from.

#pragma once

#include "AssetFiles.h"

#include <filesystem>
#include <map>
#include <string>

namespace Editor
{
	/** Kept for the user, not in the project: the path of one computer means nothing on another one. */
	class ImportSources
	{
	public:
		/** @param file Has the sources of all projects */
		explicit ImportSources(std::filesystem::path file) : m_File(std::move(file)) {}

		void Load();

		/** @param sources Each file of the project, and where it came from */
		void Add(const std::map<std::string, std::string>& sources);

		/** Empty if nobody knows it. */
		std::string Get(const std::string& path) const;
		const std::map<std::string, std::string>& GetAll() const { return m_Sources; }

		void Rename(const NewNames& names);

	private:
		void Save();

		std::filesystem::path m_File;
		std::map<std::string, std::string> m_Sources;
	};
}

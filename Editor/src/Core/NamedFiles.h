// Editor/src/Core/NamedFiles.h
// Chapter 67d: Themes and Layouts — files in a folder that the user gives names to.
// Chapter 67e: Scene Documents — CheckName is public, scenes follow the same rules.
// Chapter 72d: Changing Files — IsDeviceName, because files in the project follow the rule as well.

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	/** Windows keeps these names for devices, with any ending, such as "con" (Chapter 72d). */
	bool IsDeviceName(const std::string& name);

	class NamedFiles
	{
	public:
		/**
		 * @param folder For the files of the user. Empty: there are none
		 * @param ending Such as ".theme.json". The name is what comes before
		 * @param supplied A folder with files that belong to the editor. Nobody changes or deletes them
		 */
		NamedFiles(std::filesystem::path folder, std::string ending, std::filesystem::path supplied = {})
			: m_Folder(std::move(folder)), m_Ending(std::move(ending)), m_Supplied(std::move(supplied)) {}

		/** A folder next to the preferences. Empty if there is no place for files of the user. */
		static std::filesystem::path GetUserFolder(const std::string& name);

		/** First the supplied ones, each part in the order of the alphabet. Reads the folders again. */
		std::vector<std::string> List() const;

		/** Where the file is. Empty if there is none with this name. */
		std::filesystem::path Find(const std::string& name) const;
		bool IsSupplied(const std::string& name) const;

		/** Works as a file on every system? @return What is wrong with it, or an empty text */
		static std::string CheckName(const std::string& name);

		/** For a new name. @return What is wrong with it, or an empty text */
		std::string Check(const std::string& name) const;

		/** Where a new file goes. Only for a name without a fault. */
		std::filesystem::path GetFile(const std::string& name) const { return m_Folder / (name + m_Ending); }

		bool Delete(const std::string& name) const;

	private:
		std::vector<std::string> ListFolder(const std::filesystem::path& folder) const;

		std::filesystem::path m_Folder;
		std::string m_Ending;
		std::filesystem::path m_Supplied;
	};
}

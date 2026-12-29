// Editor/src/Core/FolderList.h
// Chapter 72f: File Dialog — what is in a folder of the computer, and where people keep their files.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	struct FolderEntry
	{
		std::string Name;
		std::string Path;  // Complete, with / on every system
		bool IsFolder = false;
		bool IsHidden = false;
		std::uintmax_t Size = 0;
		std::filesystem::file_time_type Time;
	};

	struct FolderContents
	{
		std::string Folder;
		std::string Fault;  // Why it cannot be read
		std::vector<FolderEntry> Entries;
	};

	/** Can run in any thread. A folder of another computer can take seconds. */
	FolderContents ReadFolder(const std::string& folder);

	enum class FolderOrder { Name, Size, Time };

	/** Folders come first. */
	void SortEntries(std::vector<FolderEntry>& entries, FolderOrder order, bool isBackwards);

	/** Such as "12 KB". */
	std::string FormatSize(std::uintmax_t size);

	struct FolderPlace
	{
		std::string Name;
		std::string Path;
	};

	/** Home, the folders of the user, and the drives. */
	std::vector<FolderPlace> ListPlaces();

	/** Such as XDG_DOWNLOAD_DIR="$HOME/Downloads". On Linux, the folders have names in the language of the user. */
	std::vector<std::string> ReadUserFolders(const std::string& text, const std::string& home);
}

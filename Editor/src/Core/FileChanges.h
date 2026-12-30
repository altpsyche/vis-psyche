// Editor/src/Core/FileChanges.h
// Chapter 72d: Changing Files — gives files another name, and repairs everything that names them.
// Chapter 73: Project Settings — WriteText is public, and the icon of the project follows too.

#pragma once

#include "AssetFiles.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	/** Everything that will happen, before anything happens. */
	struct FileChange
	{
		NewNames Names;
		bool IsMove = true;  // Otherwise the files stay, and only those that name them change

		std::string Fault;   // Why it is not possible. Empty: it is
		struct Text
		{
			std::string User;            // Such as "assets/scenes/street.scene", as it is called before the change
			std::filesystem::path File;  // Where it is after the change
			std::string New;
		};
		std::vector<Text> Texts;  // All files that get another text
	};

	/** Reads all files of the project that can name others. */
	FileChange PlanChange(const NewNames& names, bool isMove);

	/**
	 * First moves the files, then writes the texts.
	 * @param fault What went wrong. It can also be there after a change that was made, if a file could not be written
	 * @return False if nothing has changed
	 */
	bool CarryOut(const FileChange& change, std::string& fault);

	/** First under another name, so that the old file is still there if this fails halfway. @return False: nothing has changed */
	bool WriteText(const std::filesystem::path& file, const std::string& text);

	/** For a file or a folder, without the path. @return What is wrong with it, or an empty text */
	std::string CheckFileName(const std::string& name);

	/** "assets/brick_2.material" if there is an "assets/brick.material". */
	std::string FindFreeName(const std::string& path);
}

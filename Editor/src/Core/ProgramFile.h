// Editor/src/Core/ProgramFile.h
// Chapter 73c: Export — changes in a program that is already built, and what it needs from the system.

#pragma once

#include <VizEngine/Core/Image.h>

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	/**
	 * A program for Windows opens no console any more. Works on every system.
	 * @return False if this is no such program
	 */
	bool RemoveConsole(const std::filesystem::path& program);

	/** One size of an icon, as Windows wants it inside of a program. The picture gets transparent edges if it is not square. */
	std::vector<unsigned char> MakeIcon(VizEngine::Image picture, int size);

	/** For the file manager. Only possible on Windows, elsewhere it does nothing. @return False if it has failed */
	bool SetIcon(const std::filesystem::path& program, const VizEngine::Image& picture);

	/**
	 * A program for Linux runs on systems with the same version of the C and C++ libraries, or a newer one.
	 * @return Such as "GLIBC 2.38 and GLIBCXX 3.4.31". Empty for other files
	 */
	std::string GetNeededLibraries(const std::vector<std::filesystem::path>& files);
}

// Editor/src/Core/Trash.h
// Chapter 72d: Changing Files — a file that somebody deletes can still be found in the trash of the system.

#pragma once

#include <filesystem>

namespace Editor
{
	/** Also for a folder with everything inside. @return False if the file is still in its place */
	bool MoveToTrash(const std::filesystem::path& path);
}

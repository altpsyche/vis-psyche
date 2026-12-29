// Editor/src/Core/Trash.cpp

#include "Trash.h"

#include <VizEngine/Core/Paths.h>

#ifdef _WIN32
	#include <windows.h>
	#include <shellapi.h>
#else
	#include <cctype>
	#include <cstdlib>
	#include <ctime>
	#include <fstream>
	#include <string>
#endif

namespace fs = std::filesystem;

namespace Editor
{
#ifdef _WIN32
	bool MoveToTrash(const fs::path& path)
	{
		// A list of paths, so another zero comes after the last one
		std::wstring paths = fs::path(path).make_preferred().wstring();
		paths.push_back(L'\0');
		SHFILEOPSTRUCTW operation = {};
		operation.wFunc = FO_DELETE;
		operation.pFrom = paths.c_str();
		operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
		return SHFileOperationW(&operation) == 0 && !operation.fAnyOperationsAborted;
	}
#else
	using VizEngine::Paths;

	// As in an address: everything except for these letters becomes %20 and so on
	static std::string Encode(const std::string& path)
	{
		static constexpr const char* digits = "0123456789ABCDEF";
		std::string text;
		for (const char letter : path)
		{
			const unsigned char byte = static_cast<unsigned char>(letter);
			if (byte < 128 && (std::isalnum(byte) || std::string("/-_.~").find(letter) != std::string::npos)) text += letter;
			else text += { '%', digits[byte / 16], digits[byte % 16] };
		}
		return text;
	}

	// The trash of all desktops on Linux: https://specifications.freedesktop.org/trash-spec/latest/
	bool MoveToTrash(const fs::path& path)
	{
		const char* data = std::getenv("XDG_DATA_HOME");
		const char* home = std::getenv("HOME");
		if (!(data && *data) && !(home && *home)) return false;
		const fs::path trash = (data && *data ? fs::path(data) : fs::path(home) / ".local/share") / "Trash";
		std::error_code error;
		if (!fs::exists(fs::symlink_status(path, error))) return true;
		fs::create_directories(trash / "files", error);
		fs::create_directories(trash / "info", error);

		// Two files can have the same name, so the second one gets a number
		std::string name = Paths::ToUtf8(path.filename());
		for (int i = 2; fs::exists(trash / "files" / name, error) || fs::exists(trash / "info" / (name + ".trashinfo"), error); i++)
			name = Paths::ToUtf8(path.stem()) + "." + std::to_string(i) + Paths::ToUtf8(path.extension());

		// This text tells the file manager where the file was. It has to be there first
		const fs::path info = trash / "info" / (name + ".trashinfo");
		const std::time_t now = std::time(nullptr);
		char date[32] = "";
		std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", std::localtime(&now));
		std::ofstream(info) << "[Trash Info]\nPath=" << Encode(Paths::ToUtf8(fs::absolute(path, error))) << "\nDeletionDate=" << date << "\n";

		fs::rename(path, trash / "files" / name, error);
		if (error)
		{
			// The trash is on another drive
			error.clear();
			fs::copy(path, trash / "files" / name, fs::copy_options::recursive | fs::copy_options::copy_symlinks, error);
			if (!error)
			{
				fs::remove_all(path, error);
				return !error;
			}
			std::error_code ignored;
			fs::remove_all(trash / "files" / name, ignored);  // Not half of a folder
		}
		if (!error) return true;
		fs::remove(info, error);
		return false;
	}
#endif
}

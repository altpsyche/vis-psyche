// Editor/src/Core/FolderList.cpp

#include "FolderList.h"

#include <VizEngine/Core/Paths.h>

#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

#ifdef _WIN32
	#include <windows.h>
	#include <shlobj.h>
#else
	#include <fstream>
	#include <iterator>
#endif

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	FolderContents ReadFolder(const std::string& folder)
	{
		FolderContents contents{ folder, "", {} };
		std::error_code error;
		for (fs::directory_iterator i(Paths::Resolve(folder), error), end; !error && i != end; i.increment(error))
		{
			std::error_code unknown;
			FolderEntry entry;
			entry.Name = Paths::ToUtf8(i->path().filename());
			entry.Path = Paths::Clean(Paths::ToUtf8(i->path()));
			entry.IsFolder = i->is_directory(unknown);
			if (!entry.IsFolder && !i->is_regular_file(unknown)) continue;
			if (!entry.IsFolder) entry.Size = i->file_size(unknown);
			entry.Time = i->last_write_time(unknown);
			entry.IsHidden = entry.Name.starts_with('.');
#ifdef _WIN32
			const DWORD attributes = GetFileAttributesW(i->path().c_str());
			entry.IsHidden |= attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN);
#endif
			contents.Entries.push_back(std::move(entry));
		}
		if (error) contents.Fault = error.message();
		return contents;
	}

	void SortEntries(std::vector<FolderEntry>& entries, FolderOrder order, bool isBackwards)
	{
		const auto isNameBefore = [](const FolderEntry& a, const FolderEntry& b)
		{
			return std::lexicographical_compare(a.Name.begin(), a.Name.end(), b.Name.begin(), b.Name.end(),
				[](unsigned char x, unsigned char y) { return std::tolower(x) < std::tolower(y); });
		};
		std::sort(entries.begin(), entries.end(), isNameBefore);
		std::stable_sort(entries.begin(), entries.end(), [&](const FolderEntry& a, const FolderEntry& b)
		{
			if (a.IsFolder != b.IsFolder) return a.IsFolder;
			const FolderEntry& first = isBackwards ? b : a;
			const FolderEntry& second = isBackwards ? a : b;
			return order == FolderOrder::Size ? first.Size < second.Size : order == FolderOrder::Time ? first.Time < second.Time : isNameBefore(first, second);
		});
	}

	std::string FormatSize(std::uintmax_t size)
	{
		const double kilobytes = static_cast<double>(size) / 1024.0;
		return kilobytes < 1024.0 ? fmt::format("{:.0f} KB", std::max(kilobytes, 1.0)) : fmt::format("{:.1f} MB", kilobytes / 1024.0);
	}

	std::vector<std::string> ReadUserFolders(const std::string& text, const std::string& home)
	{
		std::vector<std::string> folders;
		for (const char* name : { "DESKTOP", "DOWNLOAD", "DOCUMENTS", "PICTURES" })
		{
			const std::string begin = "\nXDG_" + std::string(name) + "_DIR=\"";
			const size_t place = ("\n" + text).find(begin);
			if (place == std::string::npos) continue;
			const size_t first = place + begin.size() - 1;  // Without the line break that we have added
			std::string folder = text.substr(first, text.find('"', first) - first);
			if (folder.starts_with("$HOME")) folder = home + folder.substr(5);
			while (folder.size() > 1 && folder.ends_with('/')) folder.pop_back();
			if (folder != home) folders.push_back(folder);  // The name of a folder that does not exist is the home folder
		}
		return folders;
	}

	std::vector<FolderPlace> ListPlaces()
	{
		std::vector<FolderPlace> places;
		const auto add = [&](const std::string& path, const std::string& name = "")
		{
			std::error_code error;
			const std::string clean = Paths::Clean(path);
			if (!clean.empty() && fs::is_directory(Paths::Resolve(clean), error))
				places.push_back({ !name.empty() ? name : clean.substr(clean.rfind('/') + 1), clean });
		};
#ifdef _WIN32
		for (const KNOWNFOLDERID& id : { FOLDERID_Profile, FOLDERID_Desktop, FOLDERID_Downloads, FOLDERID_Documents, FOLDERID_Pictures })
		{
			PWSTR path = nullptr;
			if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path))) add(Paths::ToUtf8(path), id == FOLDERID_Profile ? "Home" : "");
			CoTaskMemFree(path);
		}
		const DWORD drives = GetLogicalDrives();
		for (int i = 0; i < 26; i++)
			if (const std::string drive = { static_cast<char>('A' + i), ':', '/' }; drives & (1u << i)) add(drive, drive);
#else
		const char* variable = std::getenv("HOME");
		const std::string home = variable ? variable : "";
		if (!home.empty())
		{
			add(home, "Home");
			const char* config = std::getenv("XDG_CONFIG_HOME");
			std::ifstream stream((config && *config ? std::string(config) : home + "/.config") + "/user-dirs.dirs");
			for (const std::string& folder : ReadUserFolders(std::string(std::istreambuf_iterator<char>(stream), {}), home)) add(folder);
		}
		add("/", "Computer");
		// Other drives, such as a USB stick
		const char* user = std::getenv("USER");
		for (const std::string& media : { std::string("/run/media/") + (user ? user : ""), std::string("/media/") + (user ? user : "") })
			for (const FolderEntry& entry : ReadFolder(media).Entries)
				if (entry.IsFolder && user) add(entry.Path);
#endif
		return places;
	}
}

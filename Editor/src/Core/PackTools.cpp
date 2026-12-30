// Editor/src/Core/PackTools.cpp

#include "PackTools.h"
#include "FileChanges.h"

#include <VizEngine/Core/Paths.h>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static fs::path ToPath(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

	std::string PackFolder(const fs::path& folder, const fs::path& file)
	{
		std::error_code error;
		if (!fs::is_directory(folder / "assets", error) && !fs::is_directory(folder / "engine", error))
			return Paths::ToUtf8(folder) + " needs a folder \"assets\" or \"engine\" in it, or the game would never look for its files";

		std::vector<VizEngine::PackSource> sources;
		for (fs::recursive_directory_iterator i(folder, error), end; !error && i != end; i.increment(error))
		{
			const std::u8string name = i->path().lexically_relative(folder).generic_u8string();
			std::error_code ignored;
			if (i->is_regular_file(ignored) && !fs::equivalent(i->path(), file, ignored)) sources.push_back({ std::string(name.begin(), name.end()), i->path() });
		}
		if (error) return Paths::ToUtf8(folder) + ": " + error.message();
		return VizEngine::PackFile::Write(file, sources);
	}

	bool IsSafeName(const std::string& name)
	{
		const fs::path path = ToPath(name);
		if (name.empty() || path.has_root_path() || name.find('\\') != std::string::npos) return false;
		for (const fs::path& part : path)
			if (part == "..") return false;
		return true;
	}

	std::string TakeOut(const VizEngine::PackFile& pack, const std::vector<VizEngine::PackEntry>& entries, const fs::path& folder)
	{
		size_t kept = 0;
		std::string damaged;
		for (const VizEngine::PackEntry& entry : entries)
		{
			// Somebody could have made a pack that writes into the start of our system
			if (!IsSafeName(entry.Name)) return "The name \"" + entry.Name + "\" leads out of the folder. This pack was not made by our editor";
			const fs::path file = folder / ToPath(entry.Name);
			std::error_code error;
			if (fs::exists(file, error))
			{
				kept++;
				continue;
			}
			const std::optional<std::string> data = pack.Read(entry);
			if (!data)  // The others can still be saved
			{
				damaged += (damaged.empty() ? "" : ", ") + entry.Name;
				continue;
			}
			fs::create_directories(file.parent_path(), error);
			if (!WriteText(file, *data)) return Paths::ToUtf8(file) + " cannot be written";
		}
		if (!damaged.empty()) return "Damaged, and left out: " + damaged;
		return kept == 0 ? "" : std::to_string(kept) + (kept == 1 ? " file was" : " files were") + " there already, and nothing was replaced";
	}
}

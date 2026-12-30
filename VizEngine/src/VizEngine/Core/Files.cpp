// VizEngine/src/VizEngine/Core/Files.cpp

#include "Files.h"
#include "PackFile.h"
#include "Paths.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

namespace fs = std::filesystem;

namespace VizEngine
{
	// A pack, together with those that replace a part of it
	struct PackSet
	{
		std::deque<PackFile> Packs;  // Its elements never move, so the pointers below stay good
		std::map<std::string, std::pair<const PackFile*, const PackEntry*>> Entries;
		std::string Fault;
	};

	static std::mutex s_Mutex;
	static std::map<fs::path, std::shared_ptr<const PackSet>> s_Sets;

	static std::string ToName(const fs::path& path)
	{
		const std::u8string text = path.generic_u8string();
		return std::string(text.begin(), text.end());
	}

	// Gems.pack, and then Gems.1.pack, Gems.2.pack and so on
	static std::vector<fs::path> FindPacks(const fs::path& first)
	{
		std::map<int, fs::path> found;
		const std::string begin = ToName(first.stem()) + ".";
		std::error_code error;
		for (const auto& entry : fs::directory_iterator(first.parent_path(), error))
		{
			const std::string name = ToName(entry.path().filename());
			if (!name.starts_with(begin) || !name.ends_with(".pack") || name.size() <= begin.size() + 5) continue;
			const std::string number = name.substr(begin.size(), name.size() - begin.size() - 5);
			if (number.size() < 9 && std::all_of(number.begin(), number.end(), [](char c) { return c >= '0' && c <= '9'; }))
				found[std::stoi(number)] = entry.path();
		}
		std::vector<fs::path> packs = { first };
		for (const auto& [number, pack] : found) packs.push_back(pack);
		return packs;
	}

	static std::shared_ptr<const PackSet> GetSet(const fs::path& first)
	{
		const std::lock_guard lock(s_Mutex);
		std::shared_ptr<const PackSet>& known = s_Sets[first];
		if (known) return known;

		const auto set = std::make_shared<PackSet>();
		for (const fs::path& file : FindPacks(first))
		{
			PackFile& pack = set->Packs.emplace_back();
			set->Fault = pack.Open(file);
			if (!set->Fault.empty()) break;
			for (const PackEntry& entry : pack.GetEntries()) set->Entries[entry.Name] = { &pack, &entry };  // The last one wins
		}
		return known = set;
	}

	// The pack in this path, and the name behind it. Nothing if the path is on the disk
	static std::shared_ptr<const PackSet> FindSet(const fs::path& path, std::string& name)
	{
		fs::path pack;
		for (auto part = path.begin(); part != path.end(); ++part)
		{
			pack /= *part;
			std::error_code error;
			if (part->extension() != ".pack" || !fs::is_regular_file(pack, error)) continue;
			name = path == pack ? "" : ToName(path.lexically_relative(pack));
			return GetSet(pack);
		}
		return nullptr;
	}

	std::optional<std::string> Files::Read(const fs::path& file)
	{
		std::string name;
		if (const auto set = FindSet(file, name))
		{
			const auto found = set->Entries.find(name);
			if (found == set->Entries.end()) return {};
			std::optional<std::string> data = found->second.first->Read(*found->second.second);
			if (!data) VP_CORE_ERROR("{} is damaged, or was replaced while the game was running. {} cannot be read", Paths::ToUtf8(found->second.first->GetFile()), name);
			return data;
		}

		std::error_code error;
		if (!fs::is_regular_file(file, error)) return {};  // A folder can be opened too, on Linux
		const std::uintmax_t size = fs::file_size(file, error);
		std::ifstream stream(file, std::ios::binary);
		if (error || !stream) return {};
		std::string data(size, '\0');
		stream.read(data.data(), static_cast<std::streamsize>(size));
		data.resize(static_cast<size_t>(stream.gcount()));  // Another program can have made it shorter
		return data;
	}

	bool Files::Exists(const fs::path& path)
	{
		std::string name;
		const auto set = FindSet(path, name);
		std::error_code error;
		if (!set) return fs::exists(path, error);
		if (name.empty() || set->Entries.contains(name)) return true;

		// A pack has no folders, only names with a slash in them
		const auto next = set->Entries.lower_bound(name + "/");
		return next != set->Entries.end() && next->first.starts_with(name + "/");
	}

	std::vector<std::string> Files::List(const fs::path& folder)
	{
		std::vector<std::string> names;
		std::string begin;
		if (const auto set = FindSet(folder, begin))
		{
			if (!begin.empty()) begin += "/";
			for (auto entry = set->Entries.lower_bound(begin); entry != set->Entries.end() && entry->first.starts_with(begin); ++entry)
				if (entry->first.find('/', begin.size()) == std::string::npos) names.push_back(entry->first.substr(begin.size()));
			return names;
		}

		std::error_code error;
		for (const auto& entry : fs::directory_iterator(folder, error))
			if (entry.is_regular_file(error)) names.push_back(ToName(entry.path().filename()));
		std::sort(names.begin(), names.end());  // The disk has no order, or one of its own
		return names;
	}

	std::string Files::GetFault(const fs::path& path)
	{
		std::string name;
		const auto set = FindSet(path, name);
		return set ? set->Fault : "";
	}

	void Files::ForgetPacks()
	{
		const std::lock_guard lock(s_Mutex);
		s_Sets.clear();
	}
}

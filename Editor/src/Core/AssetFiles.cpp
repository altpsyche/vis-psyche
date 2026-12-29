// Editor/src/Core/AssetFiles.cpp

#include "AssetFiles.h"
#include "AssetList.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	// A glTF file writes a space as %20
	static std::string Decode(const std::string& address)
	{
		std::string text;
		for (size_t i = 0; i < address.size(); i++)
		{
			const bool isCode = address[i] == '%' && i + 2 < address.size();
			text += isCode ? static_cast<char>(std::strtol(address.substr(i + 1, 2).c_str(), nullptr, 16)) : address[i];
			if (isCode) i += 2;
		}
		return text;
	}

	static bool IsPath(const std::string& text)
	{
		return text.starts_with("assets/") || text.starts_with("resources/");
	}

	// All paths in our own files begin with "assets" or "resources", and every string of a JSON file is between two quotes.
	// So nobody has to know what the fields mean
	static std::vector<std::string> FindPaths(const std::string& path)
	{
		const bool isModel = path.ends_with(".gltf");
		if (!isModel && !path.ends_with(".material") && !path.ends_with(".prefab") && !path.ends_with(".scene")) return {};

		std::ifstream stream(Paths::Resolve(path), std::ios::binary);
		const std::string text{ std::istreambuf_iterator<char>(stream), {} };
		std::vector<std::string> paths;
		std::string last;
		for (size_t begin = text.find('"'); begin != std::string::npos; begin = text.find('"', begin))
		{
			size_t end = ++begin;
			while (end < text.size() && text[end] != '"')
				end += text[end] == '\\' ? 2 : 1;  // A name can contain \"
			if (end >= text.size()) break;
			const bool isAddress = isModel && last == "uri" && text.compare(begin, 5, "data:") != 0;  // Its files are next to it
			last = text.substr(begin, std::min<size_t>(end - begin, 512));
			begin = end + 1;
			const std::string found = isAddress ? GetFolder(path) + "/" + Decode(last) : !isModel && IsPath(last) ? GetFile(last) : "";
			if (const std::string clean = found.empty() ? "" : Paths::Clean(found); !clean.empty())
				paths.push_back(clean);
		}
		std::sort(paths.begin(), paths.end());
		paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
		return paths;
	}

	const AssetFiles::File& AssetFiles::Read(const std::string& path)
	{
		std::error_code error;
		File file;
		const fs::path place = Paths::Resolve(path);
		if (const auto time = fs::last_write_time(place, error); !error)
		{
			file.Time = time;
			file.Size = fs::file_size(place, error);
		}
		File& known = m_Known[path];
		if (known.Time != file.Time || known.Size != file.Size)
		{
			file.Uses = FindPaths(path);
			known = std::move(file);
		}
		return known;
	}

	FilesBehind AssetFiles::Look(const std::string& id)
	{
		// The list grows while we go through it. Nothing gets into it twice, so a circle ends
		FilesBehind result{ { GetFile(id) }, "", fs::file_time_type::min() };
		for (size_t i = 0; i < result.Files.size(); i++)
		{
			const File& file = Read(result.Files[i]);
			result.Stamp += result.Files[i] + " " + std::to_string(file.Time.time_since_epoch().count()) + " " + std::to_string(file.Size) + "\n";
			result.Newest = std::max(result.Newest, file.Time);
			for (const std::string& path : file.Uses)
				if (std::find(result.Files.begin(), result.Files.end(), path) == result.Files.end())
					result.Files.push_back(path);
		}
		return result;
	}
}

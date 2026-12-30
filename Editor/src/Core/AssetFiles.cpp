// Editor/src/Core/AssetFiles.cpp

#include "AssetFiles.h"
#include "AssetList.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <functional>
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

	// What stands between two quotes in a text, and where
	struct Quoted
	{
		size_t Begin = 0;
		std::string Text;
		bool IsAddress = false;  // Comes after "uri"
	};

	// Every string of a JSON file is between two quotes. So nobody has to know what the fields mean
	static std::vector<Quoted> FindQuoted(const std::string& text)
	{
		std::vector<Quoted> all;
		bool isAddress = false;
		for (size_t begin = text.find('"'); begin != std::string::npos; begin = text.find('"', begin))
		{
			size_t end = ++begin;
			while (end < text.size() && text[end] != '"')
				end += text[end] == '\\' ? 2 : 1;  // A name can contain \"
			if (end >= text.size()) break;
			if (end - begin <= 512)  // Not the contents of a file
				all.push_back({ begin, text.substr(begin, end - begin), isAddress && text.compare(begin, 5, "data:") != 0 });
			isAddress = end - begin == 3 && text.compare(begin, 3, "uri") == 0;
			begin = end + 1;
		}
		return all;
	}

	static void SortOnce(std::vector<std::string>& paths)
	{
		std::sort(paths.begin(), paths.end());
		paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	}

	static bool IsModel(const std::string& path) { return path.ends_with(".gltf") || path.ends_with(".glb"); }

	// A .glb file is the text of a .gltf file with its data behind it. It begins with five numbers of 4 bytes:
	// "glTF", the version, the size of the file, the size of the text, "JSON"
	constexpr size_t s_TextBegin = 20;

	static bool IsBinary(const std::string& bytes)
	{
		return bytes.size() >= s_TextBegin && bytes.starts_with("glTF") && bytes.compare(16, 4, "JSON") == 0;
	}

	static size_t GetNumber(const std::string& bytes, size_t place)
	{
		size_t number = 0;
		for (size_t i = 4; i-- > 0;) number = number * 256 + static_cast<unsigned char>(bytes[place + i]);  // The last byte counts most
		return number;
	}

	static std::string ToBytes(size_t number)
	{
		std::string bytes;
		for (int i = 0; i < 4; i++, number /= 256) bytes += static_cast<char>(number % 256);
		return bytes;
	}

	bool HasNames(const std::string& path)
	{
		return IsModel(path) || path.ends_with(".material") || path.ends_with(".prefab") || path.ends_with(".scene") || path.ends_with(".json");
	}

	std::vector<std::string> FindNames(const std::string& text)
	{
		std::vector<std::string> paths;
		for (const Quoted& quoted : FindQuoted(text))
			if (IsPath(quoted.Text)) paths.push_back(Paths::Clean(GetFile(quoted.Text)));
		SortOnce(paths);
		return paths;
	}

	static std::vector<std::string> ReadNames(const std::string& path)
	{
		if (!HasNames(path)) return {};
		std::error_code error;
		std::ifstream stream(Paths::Resolve(path), std::ios::binary);
		std::string text(path.ends_with(".glb") ? s_TextBegin : 0, ' ');
		stream.read(text.data(), static_cast<std::streamsize>(text.size()));
		if (IsBinary(text))  // Only its text. The data can be large
		{
			text.resize(std::min<std::uintmax_t>(GetNumber(text, 12), fs::file_size(Paths::Resolve(path), error)));
			stream.read(text.data(), static_cast<std::streamsize>(text.size()));
		}
		else
			text.append(std::istreambuf_iterator<char>(stream), {});
		if (!IsModel(path)) return FindNames(text);

		std::vector<std::string> paths;
		for (const Quoted& quoted : FindQuoted(text))
			if (const std::string file = quoted.IsAddress ? Paths::Clean(GetFolder(path) + "/" + Decode(quoted.Text)) : ""; !file.empty())
				paths.push_back(file);
		SortOnce(paths);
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
			file.Uses = ReadNames(path);
			known = std::move(file);
		}
		return known;
	}

	FilesBehind AssetFiles::Look(const std::string& id)
	{
		if (id.starts_with("builtin/")) return { {}, "The engine makes it", fs::file_time_type::min() };  // Chapter 72g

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

	// ----- Other names (Chapter 72d) -----

	std::string GetNewName(const std::string& id, const NewNames& names)
	{
		// First the file, then each folder above it
		const std::string file = GetFile(id);
		for (size_t end = file.size(); end != std::string::npos && end > 0; end = file.rfind('/', end - 1))
			if (const auto found = names.find(file.substr(0, end)); found != names.end()) return found->second + id.substr(end);
		return id;
	}

	// From back to front, so that the places before a change stay right
	static std::string Replace(std::string text, const std::vector<Quoted>& all, const std::function<std::string(const Quoted&)>& getNew)
	{
		for (size_t i = all.size(); i-- > 0;)
			if (const std::string other = getNew(all[i]); other != all[i].Text) text.replace(all[i].Begin, all[i].Text.size(), other);
		return text;
	}

	std::string ReplaceNames(const std::string& text, const NewNames& names)
	{
		return Replace(text, FindQuoted(text), [&](const Quoted& quoted) { return IsPath(quoted.Text) ? GetNewName(quoted.Text, names) : quoted.Text; });
	}

	static fs::path ToPath(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

	static std::string Encode(const std::string& path)
	{
		std::string address;
		for (const char letter : path)
		{
			if (letter == ' ') address += "%20";
			else if (letter == '%') address += "%25";
			else if (letter == '#') address += "%23";
			else address += letter;
		}
		return address;
	}

	std::string ReplaceNamesInModel(const std::string& text, const std::string& path, const NewNames& names, bool isMoved)
	{
		if (IsBinary(text))
		{
			const size_t size = GetNumber(text, 12);
			if (size > text.size() - s_TextBegin) return text;  // The file is not complete
			const std::string old = text.substr(s_TextBegin, size), data = text.substr(s_TextBegin + size);
			std::string other = ReplaceNamesInModel(old, path, names, isMoved);
			if (other == old) return text;
			other.erase(other.find_last_not_of(' ') + 1);  // The filling of the old text
			while (other.size() % 4 != 0) other += ' ';  // The data has to begin at a multiple of 4
			return text.substr(0, 8) + ToBytes(s_TextBegin + other.size() + data.size()) + ToBytes(other.size()) + "JSON" + other + data;
		}

		const std::string before = GetFolder(path), after = isMoved ? GetFolder(GetNewName(path, names)) : before;
		return Replace(text, FindQuoted(text), [&](const Quoted& quoted)
		{
			const std::string file = quoted.IsAddress ? Paths::Clean(before + "/" + Decode(quoted.Text)) : "";
			if (file.empty()) return quoted.Text;

			// If the whole folder moves, the way from the model to its file stays the same
			const auto getWay = [](const std::string& to, const std::string& from) { return ToPath(to).lexically_relative(ToPath(from)); };
			const fs::path way = getWay(GetNewName(file, names), after);
			if (way == getWay(file, before)) return quoted.Text;
			const std::u8string name = way.generic_u8string();
			return Encode(std::string(name.begin(), name.end()));
		});
	}
}

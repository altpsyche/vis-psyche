// VizEngine/src/VizEngine/Core/PackFile.cpp

#include "PackFile.h"
#include "Files.h"
#include "Paths.h"

#include <algorithm>
#include <fstream>

namespace fs = std::filesystem;

namespace VizEngine
{
	static const std::string s_Mark = "VIZPACK\n";  // The first bytes
	static constexpr uint64_t s_Version = 1;
	static constexpr uint64_t s_HeadSize = 8 + 4 * 8;  // Mark, version, number of files, size of the list, its check

	// Little endian on every computer
	static void Append(std::string& data, uint64_t value)
	{
		for (int i = 0; i < 8; i++) data += static_cast<char>(value >> (8 * i));
	}

	// Takes one number from the text. False if it ends before that
	static bool Take(const std::string& data, size_t& place, uint64_t& value)
	{
		if (data.size() - place < 8) return false;
		value = 0;
		for (int i = 0; i < 8; i++) value |= static_cast<uint64_t>(static_cast<unsigned char>(data[place++])) << (8 * i);
		return true;
	}

	uint64_t PackFile::GetCheck(const std::string& data)
	{
		uint64_t check = 14695981039346656037ull;  // FNV-1a
		for (const char byte : data) check = (check ^ static_cast<unsigned char>(byte)) * 1099511628211ull;
		return check;
	}

	std::string PackFile::Write(const fs::path& file, const std::vector<PackSource>& sources, const std::function<bool(float)>& onProgress)
	{
		std::vector<const PackSource*> sorted;
		uint64_t listSize = 0;
		for (const PackSource& source : sources)
		{
			sorted.push_back(&source);
			listSize += 4 * 8 + source.Name.size();
		}
		std::sort(sorted.begin(), sorted.end(), [](const PackSource* a, const PackSource* b) { return a->Name < b->Name; });

		// The list comes first, but the checks are only known after reading. So we leave some space for it
		std::ofstream stream(file, std::ios::binary);
		stream << std::string(s_HeadSize + listSize, '\0');
		std::string list;
		uint64_t place = s_HeadSize + listSize;
		for (size_t i = 0; i < sorted.size(); i++)
		{
			const PackSource& source = *sorted[i];
			const std::optional<std::string> data = source.File.empty() ? source.Text : Files::Read(source.File);
			if (!data) return Paths::ToUtf8(source.File) + " cannot be read";
			stream << *data;

			Append(list, source.Name.size());
			list += source.Name;
			Append(list, place);
			Append(list, data->size());
			Append(list, GetCheck(*data));
			place += data->size();
			if (onProgress && !onProgress(static_cast<float>(i + 1) / static_cast<float>(sorted.size()))) return "It was stopped";
		}

		std::string head = s_Mark;
		Append(head, s_Version);
		Append(head, sorted.size());
		Append(head, list.size());
		Append(head, GetCheck(list));
		stream.seekp(0);
		stream << head << list;
		stream.close();
		return stream ? "" : Paths::ToUtf8(file) + " cannot be written";
	}

	std::string PackFile::Open(const fs::path& file)
	{
		m_File = file;
		m_Entries.clear();
		const std::string name = Paths::ToUtf8(file);

		std::error_code error;
		const uint64_t fileSize = fs::file_size(file, error);
		std::ifstream stream(file, std::ios::binary);
		std::string head(s_HeadSize, '\0');
		if (error || !stream) return name + " cannot be read";
		if (!stream.read(head.data(), static_cast<std::streamsize>(head.size())) || !head.starts_with(s_Mark)) return name + " is not a pack file";

		size_t place = s_Mark.size();
		uint64_t version = 0, count = 0, listSize = 0, check = 0;
		Take(head, place, version);
		Take(head, place, count);
		Take(head, place, listSize);
		Take(head, place, check);
		if (version != s_Version) return name + " has version " + std::to_string(version) + ", and this program can only read version " + std::to_string(s_Version);

		// Nobody knows who has made this pack. So no number is believed before it was compared with the size of the file
		const std::string damaged = name + " is damaged";
		if (listSize > fileSize - s_HeadSize) return damaged;
		std::string list(listSize, '\0');
		if (!stream.read(list.data(), static_cast<std::streamsize>(listSize)) || GetCheck(list) != check) return damaged;

		std::vector<PackEntry> entries;
		place = 0;
		for (uint64_t i = 0; i < count; i++)
		{
			PackEntry entry;
			uint64_t length = 0;
			if (!Take(list, place, length) || length > list.size() - place) return damaged;
			entry.Name = list.substr(place, length);
			place += length;
			if (!Take(list, place, entry.Place) || !Take(list, place, entry.Size) || !Take(list, place, entry.Check)) return damaged;
			if (entry.Place > fileSize || entry.Size > fileSize - entry.Place) return damaged;  // Such as a download that has ended too early
			entries.push_back(std::move(entry));
		}
		m_Entries = std::move(entries);
		return "";
	}

	std::optional<std::string> PackFile::Read(const PackEntry& entry) const
	{
		std::ifstream stream(m_File, std::ios::binary);  // One for each call, because of the threads
		stream.seekg(static_cast<std::streamoff>(entry.Place));
		std::string data(entry.Size, '\0');
		if (!stream.read(data.data(), static_cast<std::streamsize>(data.size())) || GetCheck(data) != entry.Check) return {};
		return data;
	}
}

// VizEngine/src/VizEngine/Core/PackFile.h
// Chapter 73d: Pack Files — many files in one: a list of names and places, then the files as they are.

#pragma once

#include "VizEngine/Core.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace VizEngine
{
	/** What goes into a pack. */
	struct PackSource
	{
		std::string Name;            // Such as "assets/duck.png"
		std::filesystem::path File;  // Empty: the text is the contents
		std::string Text = {};
	};

	struct PackEntry
	{
		std::string Name;
		uint64_t Place = 0;  // Where the file begins, in bytes
		uint64_t Size = 0;
		uint64_t Check = 0;  // See GetCheck()
	};

	class VizEngine_API PackFile
	{
	public:
		/**
		 * @param onProgress Gets a number from 0 to 1. False stops the work
		 * @return What went wrong, or an empty text. Then the pack is complete
		 */
		static std::string Write(const std::filesystem::path& file, const std::vector<PackSource>& sources, const std::function<bool(float progress)>& onProgress = {});

		/**
		 * Reads the list, and none of the files.
		 * @return What is wrong with the pack, or an empty text
		 */
		std::string Open(const std::filesystem::path& file);

		const std::filesystem::path& GetFile() const { return m_File; }
		const std::vector<PackEntry>& GetEntries() const { return m_Entries; }  // In the order of their names

		/** Several threads can read at the same time. @return Nothing if the file is damaged */
		std::optional<std::string> Read(const PackEntry& entry) const;

		/** A number that is different if a byte is different. Only against accidents: everybody can calculate it. */
		static uint64_t GetCheck(const std::string& data);

	private:
		std::filesystem::path m_File;
		std::vector<PackEntry> m_Entries;
	};
}

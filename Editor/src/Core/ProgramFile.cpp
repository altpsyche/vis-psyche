// Editor/src/Core/ProgramFile.cpp

#include "ProgramFile.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>

#ifdef _WIN32
	#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace Editor
{
	// Little endian, as in all files of Windows
	static void Append(std::vector<unsigned char>& data, uint32_t value, int bytes)
	{
		for (int i = 0; i < bytes; i++) data.push_back(static_cast<unsigned char>(value >> (8 * i)));
	}

	static uint32_t ReadNumber(std::fstream& file, std::streamoff place, int bytes)
	{
		unsigned char data[4] = {};
		file.seekg(place);
		file.read(reinterpret_cast<char*>(data), bytes);
		return data[0] | data[1] << 8 | data[2] << 16 | static_cast<uint32_t>(data[3]) << 24;
	}

	bool RemoveConsole(const fs::path& program)
	{
		std::fstream file(program, std::ios::in | std::ios::out | std::ios::binary);
		if (!file || ReadNumber(file, 0, 2) != 0x5A4D) return false;  // "MZ"
		const std::streamoff header = ReadNumber(file, 60, 4);
		if (ReadNumber(file, header, 4) != 0x4550) return false;      // "PE"

		// After "PE" and 20 bytes about the file comes the part for the loader. Its byte 68 is the kind of program
		const std::streamoff place = header + 24 + 68;
		constexpr char window = 2;  // 3: with a console
		file.seekp(place);
		file.write(&window, 1);
		return file.good();
	}

	std::vector<unsigned char> MakeIcon(VizEngine::Image picture, int size)
	{
		picture.Shrink(size);
		const int left = (size - picture.Width) / 2, top = (size - picture.Height) / 2;

		// A header, the colors, and a mask that nobody needs since pictures have an alpha channel
		std::vector<unsigned char> data;
		Append(data, 40, 4);
		Append(data, size, 4);
		Append(data, 2 * size, 4);  // With the mask
		Append(data, 1, 2);
		Append(data, 32, 2);        // Bits of a pixel
		data.resize(40);
		for (int y = size - 1; y >= 0; y--)  // The lowest row comes first
		{
			for (int x = 0; x < size; x++)
			{
				const int column = x - left, row = y - top;
				const bool isInside = column >= 0 && column < picture.Width && row >= 0 && row < picture.Height;
				const unsigned char* pixel = isInside ? &picture.Pixels[4 * (static_cast<size_t>(row) * picture.Width + column)] : nullptr;
				for (const int channel : { 2, 1, 0, 3 }) data.push_back(pixel ? pixel[channel] : 0);  // Blue is the first one
			}
		}
		data.resize(data.size() + static_cast<size_t>((size + 31) / 32 * 4) * size);
		return data;
	}

	bool SetIcon([[maybe_unused]] const fs::path& program, [[maybe_unused]] const VizEngine::Image& picture)
	{
#ifdef _WIN32
		const HANDLE update = BeginUpdateResourceW(program.c_str(), FALSE);
		if (!update) return false;
		const WORD language = MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL);

		// The sizes, and a list of them. Windows takes the one that fits best
		std::vector<unsigned char> list;
		const std::vector<int> sizes = { 16, 24, 32, 48, 64, 128, 256 };
		Append(list, 0, 2);
		Append(list, 1, 2);  // Icons, and not cursors
		Append(list, static_cast<uint32_t>(sizes.size()), 2);
		bool isGood = true;
		for (size_t i = 0; i < sizes.size(); i++)
		{
			std::vector<unsigned char> icon = MakeIcon(picture, sizes[i]);
			const WORD number = static_cast<WORD>(i + 1);
			isGood &= UpdateResourceW(update, MAKEINTRESOURCEW(3), MAKEINTRESOURCEW(number), language, icon.data(), static_cast<DWORD>(icon.size())) != 0;  // RT_ICON
			Append(list, sizes[i] % 256, 1);  // 256 does not fit into a byte, and is written as 0
			Append(list, sizes[i] % 256, 1);
			Append(list, 0, 2);
			Append(list, 1, 2);
			Append(list, 32, 2);
			Append(list, static_cast<uint32_t>(icon.size()), 4);
			Append(list, number, 2);
		}
		isGood &= UpdateResourceW(update, MAKEINTRESOURCEW(14), MAKEINTRESOURCEW(1), language, list.data(), static_cast<DWORD>(list.size())) != 0;  // RT_GROUP_ICON
		return EndUpdateResourceW(update, !isGood) && isGood;
#else
		return true;
#endif
	}

	// ----- Linux -----

	// The names of all versions that a program uses stand in it as text, such as GLIBC_2.38
	static std::vector<int> FindNewest(const std::string& data, const std::string& name)
	{
		std::vector<int> newest;
		for (size_t place = data.find(name); place != std::string::npos; place = data.find(name, place))
		{
			place += name.size();
			std::vector<int> version;
			for (const char* text = data.c_str() + place; *text >= '0' && *text <= '9';)
			{
				char* end = nullptr;
				version.push_back(static_cast<int>(std::strtol(text, &end, 10)));
				text = *end == '.' ? end + 1 : end;
			}
			newest = std::max(newest, version);
		}
		return newest;
	}

	std::string GetNeededLibraries(const std::vector<fs::path>& files)
	{
		std::string result;
		for (const std::string name : { "GLIBC", "GLIBCXX" })
		{
			std::vector<int> newest;
			for (const fs::path& path : files)
			{
				std::ifstream stream(path, std::ios::binary);
				const std::string data{ std::istreambuf_iterator<char>(stream), {} };
				if (data.starts_with("\x7F" "ELF")) newest = std::max(newest, FindNewest(data, name + "_"));
			}
			if (newest.empty()) continue;
			result += (result.empty() ? "" : " and ") + name + " ";
			for (size_t i = 0; i < newest.size(); i++) result += (i > 0 ? "." : "") + std::to_string(newest[i]);
		}
		return result;
	}
}

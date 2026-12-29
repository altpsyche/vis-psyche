// Editor/src/Core/PictureFolder.cpp

#include "PictureFolder.h"
#include "AssetList.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cstdio>
#include <random>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Image;
	using VizEngine::Paths;

	static constexpr const char* s_Version = "1";  // Another number when we make the pictures in another way

	fs::path GetPictureFile(const fs::path& folder, const std::string& id, const std::string& stamp)
	{
		// All projects share the folder, so the whole path counts. FNV-1a, because std::hash can be different in each program
		const std::string file = GetFile(id);
		const std::string whole = id.starts_with("builtin/") ? id : Paths::ToUtf8(Paths::Resolve(file)) + id.substr(file.size());  // Chapter 72g
		uint64_t hash = 14695981039346656037ull;
		for (const char letter : whole + "\n" + s_Version + "\n" + stamp)
			hash = (hash ^ static_cast<unsigned char>(letter)) * 1099511628211ull;
		char name[32];
		std::snprintf(name, sizeof(name), "%016llx.png", static_cast<unsigned long long>(hash));
		return folder / name;
	}

	Image ReadPicture(const fs::path& file)
	{
		Image picture = Image::Read(file);
		std::error_code error;
		if (picture.IsEmpty())
			fs::remove(file, error);
		else
			fs::last_write_time(file, fs::file_time_type::clock::now(), error);
		return picture;
	}

	void WritePicture(const fs::path& file, const Image& picture)
	{
		// A second editor can write the same one. Under its own name first, so that nobody reads one half of it
		std::error_code error;
		fs::create_directories(file.parent_path(), error);
		const fs::path temporary = file.parent_path() / (std::to_string(std::random_device{}()) + ".tmp");
		if (picture.Write(temporary))
			fs::rename(temporary, file, error);
		if (fs::exists(temporary, error))
			fs::remove(temporary, error);
	}

	void ShrinkFolder(const fs::path& folder, std::uintmax_t size)
	{
		std::error_code error;
		std::vector<std::pair<fs::file_time_type, fs::path>> files;
		for (fs::directory_iterator i(folder, error), end; !error && i != end; i.increment(error))
		{
			std::error_code gone;  // Another editor can be faster
			if (const auto time = i->last_write_time(gone); !gone)
				files.emplace_back(time, i->path());
		}
		std::sort(files.rbegin(), files.rend());

		// The newest ones first. From where the size is reached, all others go
		std::uintmax_t sum = 0;
		for (const auto& [time, file] : files)
		{
			if (const std::uintmax_t bytes = fs::file_size(file, error); !error)
				sum += bytes;
			if (sum > size)
				fs::remove(file, error);
		}
	}
}

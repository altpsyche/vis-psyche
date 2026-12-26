#include "FileWatch.h"

namespace fs = std::filesystem;

namespace VizEngine
{
	void FileWatch::Add(const fs::path& file)
	{
		std::error_code ignored;  // A missing file has the earliest possible time
		const auto time = fs::last_write_time(file, ignored);
		m_Files.push_back({ file, time, time });
	}

	bool FileWatch::HasChanged()
	{
		bool changed = false;
		for (File& file : m_Files)
		{
			// Some editors delete a file and write a new one, so a missing file is not a change
			std::error_code error;
			const auto time = fs::last_write_time(file.Path, error);
			if (error) continue;

			// Not "newer": an old version can come back, for example with git
			if (time != file.Loaded && time == file.Seen)
			{
				file.Loaded = time;
				changed = true;
			}
			file.Seen = time;
		}
		return changed;
	}
}

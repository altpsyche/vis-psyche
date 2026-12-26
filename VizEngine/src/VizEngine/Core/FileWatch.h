// VizEngine/src/VizEngine/Core/FileWatch.h
// Chapter 57: Hot Reload — notices when somebody has saved a file.

#pragma once

#include "VizEngine/Core.h"
#include <filesystem>
#include <vector>

namespace VizEngine
{
	class VizEngine_API FileWatch
	{
	public:
		/**
		 * Call it before you read the file, so that a change while you read is noticed later.
		 * The file does not have to exist yet.
		 */
		void Add(const std::filesystem::path& file);

		/**
		 * True once after a file was written, as soon as its time is the same in two calls. A program
		 * may still be writing a file that has just changed. Call it a few times per second.
		 */
		bool HasChanged();

	private:
		struct File
		{
			std::filesystem::path Path;
			std::filesystem::file_time_type Loaded;  // When we read it
			std::filesystem::file_time_type Seen;    // In the last call
		};
		std::vector<File> m_Files;
	};
}

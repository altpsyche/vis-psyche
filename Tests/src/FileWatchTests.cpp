// Tests/src/FileWatchTests.cpp
// Chapter 57: Hot Reload — a change is reported once, and only when the file is complete.

#include <doctest.h>

#include <VizEngine/Core/FileWatch.h>

#include <chrono>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace VizEngine;

struct WatchTestFolder
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheWatchTests";
	fs::path File = Folder / "a.shader";

	WatchTestFolder() { fs::remove_all(Folder); fs::create_directories(Folder); Write(File, 0); }
	~WatchTestFolder() { fs::remove_all(Folder); }

	// The tests do not wait, they set the time of the file
	static void Write(const fs::path& file, int seconds)
	{
		static const auto start = fs::file_time_type::clock::now();
		std::ofstream(file) << seconds;
		fs::last_write_time(file, start + std::chrono::seconds(seconds));
	}
};

TEST_CASE("A change is reported once, when the file is quiet")
{
	WatchTestFolder test;
	FileWatch watch;
	watch.Add(test.File);
	CHECK_FALSE(watch.HasChanged());

	test.Write(test.File, 1);
	CHECK_FALSE(watch.HasChanged());  // Perhaps still being written
	test.Write(test.File, 2);
	CHECK_FALSE(watch.HasChanged());  // It was
	CHECK(watch.HasChanged());
	CHECK_FALSE(watch.HasChanged());
}

TEST_CASE("An older version is a change too")
{
	WatchTestFolder test;
	FileWatch watch;
	watch.Add(test.File);

	test.Write(test.File, -100);
	watch.HasChanged();
	CHECK(watch.HasChanged());
}

TEST_CASE("A deleted file is not a change, a new one in its place is")
{
	WatchTestFolder test;
	FileWatch watch;
	watch.Add(test.File);

	fs::remove(test.File);
	CHECK_FALSE(watch.HasChanged());
	CHECK_FALSE(watch.HasChanged());

	// Many editors write a second file and rename it
	test.Write(test.Folder / "a.tmp", 1);
	fs::rename(test.Folder / "a.tmp", test.File);
	watch.HasChanged();
	CHECK(watch.HasChanged());
}

TEST_CASE("One of several files is enough, also one that was missing")
{
	WatchTestFolder test;
	FileWatch watch;
	watch.Add(test.File);
	watch.Add(test.Folder / "included.glsl");
	CHECK_FALSE(watch.HasChanged());

	test.Write(test.Folder / "included.glsl", 1);
	watch.HasChanged();
	CHECK(watch.HasChanged());
	CHECK_FALSE(watch.HasChanged());
}

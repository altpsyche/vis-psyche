// Tests/src/PackTests.cpp
// Chapter 73d: Pack Files — the format, damaged packs, extra packs, and loading out of a pack.

#include <doctest.h>

#include <Core/PackTools.h>

#include <VizEngine/Core/Files.h>
#include <VizEngine/Core/Image.h>
#include <VizEngine/Core/InputActions.h>
#include <VizEngine/Core/Material.h>
#include <VizEngine/Core/MaterialFile.h>
#include <VizEngine/Core/PackFile.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Core/SceneFile.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

struct PackFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsychePackTests";
	fs::path File = Folder / "Gems.pack";

	PackFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder);
		Files::ForgetPacks();
	}
	~PackFixture()
	{
		Files::ForgetPacks();
		fs::remove_all(Folder);
	}

	void Write(const fs::path& path, const std::string& text) const
	{
		fs::create_directories((Folder / path).parent_path());
		std::ofstream(Folder / path, std::ios::binary) << text;
	}
	static std::string Read(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	static std::vector<PackSource> GetSources()
	{
		return { { "b/two.txt", {}, "Two" }, { "a.txt", {}, std::string("O\0ne\r\n", 6) }, { "b/deep/three.txt", {}, "" }, { "b.txt", {}, "B" } };
	}
};

// ----- The format -----

TEST_CASE_FIXTURE(PackFixture, "A pack gives back what was written")
{
	Write("disk.txt", "From the disk");
	std::vector<PackSource> sources = GetSources();
	sources.push_back({ "c/disk.txt", Folder / "disk.txt" });
	REQUIRE(PackFile::Write(File, sources) == "");

	PackFile pack;
	REQUIRE(pack.Open(File) == "");
	std::vector<std::string> names;
	for (const PackEntry& entry : pack.GetEntries()) names.push_back(entry.Name);
	CHECK(names == std::vector<std::string>{ "a.txt", "b.txt", "b/deep/three.txt", "b/two.txt", "c/disk.txt" });
	CHECK(pack.Read(pack.GetEntries()[0]) == std::string("O\0ne\r\n", 6));
	CHECK(pack.Read(pack.GetEntries()[2]) == "");
	CHECK(pack.Read(pack.GetEntries()[4]) == "From the disk");
}

TEST_CASE_FIXTURE(PackFixture, "The format is the same on all computers")
{
	REQUIRE(PackFile::Write(File, { { "a", {}, "xyz" } }) == "");
	const std::string data = Read(File);
	REQUIRE(data.size() == 40 + 33 + 3);
	CHECK(data.substr(0, 8) == "VIZPACK\n");
	CHECK(data[8] == 1);                  // Version
	CHECK(data[16] == 1);                 // Files
	CHECK(data[24] == 33);                // Size of the list
	CHECK(data[40] == 1);                 // Length of the name
	CHECK(data[48] == 'a');
	CHECK(data[49] == 40 + 33);           // Place
	CHECK(data[57] == 3);                 // Size
	CHECK(data.substr(73) == "xyz");
	CHECK(PackFile::GetCheck("") == 0xcbf29ce484222325ull);  // Known values of FNV-1a
	CHECK(PackFile::GetCheck("a") == 0xaf63dc4c8601ec8cull);
}

TEST_CASE_FIXTURE(PackFixture, "Writing a pack can fail or be stopped")
{
	CHECK(PackFile::Write(File, { { "a", Folder / "gone.txt" } }).find("gone.txt") != std::string::npos);
	CHECK(PackFile::Write(Folder / "no folder/a.pack", GetSources()) != "");
	int calls = 0;
	CHECK(PackFile::Write(File, GetSources(), [&](float) { return ++calls < 2; }) != "");
	CHECK(calls == 2);
}

TEST_CASE_FIXTURE(PackFixture, "A damaged pack is refused, and never crashes")
{
	REQUIRE(PackFile::Write(File, GetSources()) == "");
	const std::string good = Read(File);
	PackFile pack;
	for (size_t size = 0; size < good.size(); size++)  // A download that has ended too early
	{
		CAPTURE(size);
		Write("Gems.pack", good.substr(0, size));
		CHECK(pack.Open(File) != "");
		CHECK(pack.GetEntries().empty());
	}
	for (size_t place = 0; place < good.size(); place++)
	{
		CAPTURE(place);
		std::string bad = good;
		bad[place] = static_cast<char>(bad[place] ^ 0x81);
		Write("Gems.pack", bad);
		bool isFound = pack.Open(File) != "";
		for (const PackEntry& entry : pack.GetEntries()) isFound |= !pack.Read(entry);
		CHECK(isFound);
	}

	std::string later = good;
	later[8] = 2;
	Write("Gems.pack", later);
	CHECK(pack.Open(File).find("version 2") != std::string::npos);
	CHECK(pack.Open(Folder / "gone.pack") != "");
	CHECK(pack.Open(Folder) != "");
}

// ----- Files -----

TEST_CASE_FIXTURE(PackFixture, "Files are read from the disk and from a pack in the same way")
{
	for (const PackSource& source : GetSources()) Write("disk" / fs::path(source.Name), source.Text);
	REQUIRE(PackFile::Write(File, GetSources()) == "");
	for (const fs::path& root : { Folder / "disk", File })
	{
		CAPTURE(root);
		CHECK(Files::Read(root / "a.txt") == std::string("O\0ne\r\n", 6));
		CHECK(Files::Read(root / "b/deep/three.txt") == "");
		CHECK_FALSE(Files::Read(root / "gone.txt"));
		CHECK_FALSE(Files::Read(root / "b"));
		CHECK(Files::Exists(root));
		CHECK(Files::Exists(root / "a.txt"));
		CHECK(Files::Exists(root / "b"));
		CHECK(Files::Exists(root / "b/deep"));
		CHECK_FALSE(Files::Exists(root / "b/de"));
		CHECK(Files::List(root) == std::vector<std::string>{ "a.txt", "b.txt" });
		CHECK(Files::List(root / "b") == std::vector<std::string>{ "two.txt" });
		CHECK(Files::List(root / "gone").empty());
	}
}

TEST_CASE_FIXTURE(PackFixture, "A folder can have the ending of a pack")
{
	Write("Old.pack/a.txt", "A");
	CHECK(Files::Read(Folder / "Old.pack/a.txt") == "A");
	CHECK(Files::GetFault(Folder / "Old.pack") == "");
}

TEST_CASE_FIXTURE(PackFixture, "The extra pack with the highest number wins")
{
	const auto write = [&](const char* file, const std::string& text, const char* extra) { REQUIRE(PackFile::Write(Folder / file, { { "same.txt", {}, text }, { extra, {}, text } }) == ""); };
	write("Gems.pack", "0", "zero.txt");
	write("Gems.2.pack", "2", "two.txt");
	write("Gems.10.pack", "10", "ten.txt");
	write("Gems.x.pack", "x", "x.txt");
	write("Other.11.pack", "11", "eleven.txt");
	CHECK(Files::Read(File / "same.txt") == "10");
	CHECK(Files::List(File) == std::vector<std::string>{ "same.txt", "ten.txt", "two.txt", "zero.txt" });

	Write("Gems.11.pack", "This is not a pack");
	CHECK(Files::GetFault(File) == "");  // The lists are read once
	Files::ForgetPacks();
	CHECK(Files::GetFault(File).find("Gems.11.pack") != std::string::npos);
}

TEST_CASE_FIXTURE(PackFixture, "Several threads can read from one pack")
{
	std::vector<PackSource> sources;
	for (int i = 0; i < 50; i++) sources.push_back({ std::to_string(i), {}, std::string(1000 + i, static_cast<char>('a' + i % 26)) });
	REQUIRE(PackFile::Write(File, sources) == "");
	std::atomic<int> good = 0;
	std::vector<std::thread> threads;
	for (int i = 0; i < 4; i++)
		threads.emplace_back([&] { for (const PackSource& source : sources) if (Files::Read(File / source.Name) == source.Text) good++; });
	for (std::thread& thread : threads) thread.join();
	CHECK(good == 200);
}

// ----- A game in a pack -----

TEST_CASE_FIXTURE(PackFixture, "A project is opened from a pack")
{
	const std::string bitmap("P6 2 1 255 \x01\x02\x03\x04\x05\x06", 17);
	REQUIRE(PackFile::Write(File, {
		{ "engine/shaders/a.shader", {}, "" },
		{ "Gems.vizproject", {}, R"({ "name": "Gems", "assets": "assets", "startScene": "assets/main.scene" })" },
		{ "assets/main.scene", {}, R"({ "Version": 1, "Entities": [ { "ID": "0000000000000001", "Components": { "Name": "Duck" } } ] })" },
		{ "assets/a.material", {}, R"({ "roughness": 0.25 })" },
		{ "assets/input.json", {}, R"({ "Jump": [ "Space" ] })" },
		{ "assets/a.ppm", {}, bitmap } }) == "");
	Write("Gems.paths.json", R"({ "engine": "Gems.pack/engine", "project": "Gems.pack/Gems.vizproject", "library": "Gems.so", "export": "Test" })");
	REQUIRE(Paths::Init(Folder / "Gems.paths.json") == "");
	CHECK(Paths::GetProjectName() == "Gems");
	CHECK(Files::Exists(Paths::Resolve(Paths::GetStartScene())));

	Material material;
	CHECK(LoadMaterial(Paths::Resolve("assets/a.material"), material));
	CHECK(material.Roughness == 0.25f);
	const Image image = Image::Read(Paths::Resolve("assets/a.ppm"), 8);
	CHECK(image.Width == 2);
	CHECK(image.Pixels == std::vector<unsigned char>{ 1, 2, 3, 255, 4, 5, 6, 255 });

	// An extra pack changes a part of the game
	REQUIRE(PackFile::Write(Folder / "Gems.1.pack", { { "assets/a.material", {}, R"({ "roughness": 0.75 })" } }) == "");
	REQUIRE(Paths::Init(Folder / "Gems.paths.json") == "");
	CHECK(LoadMaterial(Paths::Resolve("assets/a.material"), material));
	CHECK(material.Roughness == 0.75f);

	Write("Gems.1.pack", "broken");
	CHECK(Paths::Init(Folder / "Gems.paths.json").find("Gems.1.pack") != std::string::npos);
}

// ----- Tools of the editor -----

TEST_CASE_FIXTURE(PackFixture, "A pack can be made from a folder, and taken apart again")
{
	Write("mod/assets/a.txt", "A");
	Write("mod/assets/sub/b.txt", "B");
	REQUIRE(PackFolder(Folder / "mod", File) == "");
	CHECK(PackFolder(Folder / "mod/assets", Folder / "wrong.pack") != "");  // Its files would have the wrong names
	CHECK(PackFolder(Folder / "gone", Folder / "wrong.pack") != "");
	CHECK_FALSE(fs::exists(Folder / "wrong.pack"));

	PackFile pack;
	REQUIRE(pack.Open(File) == "");
	Write("out/assets/a.txt", "Mine");
	CHECK(TakeOut(pack, pack.GetEntries(), Folder / "out").starts_with("1 file was"));
	CHECK(Read(Folder / "out/assets/a.txt") == "Mine");
	CHECK(Read(Folder / "out/assets/sub/b.txt") == "B");
	CHECK(TakeOut(pack, pack.GetEntries(), Folder / "new") == "");

	// One damaged file does not hold back the others
	std::string data = Read(File);
	data[pack.GetEntries()[0].Place] = 'X';
	Write("Gems.pack", data);
	CHECK(TakeOut(pack, pack.GetEntries(), Folder / "rescue").find("assets/a.txt") != std::string::npos);
	CHECK_FALSE(fs::exists(Folder / "rescue/assets/a.txt"));
	CHECK(Read(Folder / "rescue/assets/sub/b.txt") == "B");
}

TEST_CASE_FIXTURE(PackFixture, "No file is written outside of the chosen folder")
{
	for (const char* name : { "a.txt", "a/b.txt", "a..b", "...", ".hidden" }) CHECK(IsSafeName(name));
	for (const char* name : { "", "../a", "a/../../b", "/a", "a\\..\\b", ".." }) CHECK_FALSE(IsSafeName(name));
	REQUIRE(PackFile::Write(File, { { "../evil.txt", {}, "" } }) == "");
	PackFile pack;
	REQUIRE(pack.Open(File) == "");
	CHECK(TakeOut(pack, pack.GetEntries(), Folder / "out") != "");
	CHECK_FALSE(fs::exists(Folder / "evil.txt"));
}

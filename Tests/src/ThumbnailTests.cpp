// Tests/src/ThumbnailTests.cpp
// Chapter 72c: Thumbnails — images without OpenGL, the files behind an asset, and the folder with the pictures.

#include <doctest.h>

#include <Core/AssetFiles.h>
#include <Core/PictureFolder.h>

#include <VizEngine/Core/Image.h>
#include <VizEngine/Core/Paths.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

struct ThumbnailFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheThumbnailTests";
	ThumbnailFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "assets/my models");
		fs::create_directories(Folder / "resources/shaders");
		Write("Game.vizproject", R"({ "name": "VizPsyche Tests", "assets": "assets" })");
		Write("paths.json", R"({ "engine": "resources", "project": "Game.vizproject" })");
		REQUIRE(Paths::Init(Folder / "paths.json").empty());
	}
	~ThumbnailFixture() { fs::remove_all(Folder); }

	void Write(const std::string& path, const std::string& text) const
	{
		std::ofstream(Folder / fs::path(std::u8string(path.begin(), path.end())), std::ios::binary) << text;
	}
	void SetAge(const fs::path& file, int minutes) const
	{
		fs::last_write_time(file, fs::file_time_type::clock::now() - std::chrono::minutes(minutes));
	}
};

using Texts = std::vector<std::string>;

// ----- Images -----

static Image MakeImage(int width, int height)
{
	Image image{ width, height, {} };
	for (int i = 0; i < width * height; i++)
		image.Pixels.insert(image.Pixels.end(), { static_cast<unsigned char>(10 * i), 0, 200, 255 });
	return image;
}

TEST_CASE_FIXTURE(ThumbnailFixture, "An image comes back from its file, also with a name that is not English")
{
	const std::u8string name = u8"Größe.png";
	const Image image = MakeImage(3, 2);
	REQUIRE(image.Write(Folder / name));
	CHECK(Image::ReadSize(Folder / name) == glm::ivec2(3, 2));
	const Image read = Image::Read(Folder / name);
	CHECK(read.Width == 3);
	CHECK(read.Height == 2);
	CHECK(read.Pixels == image.Pixels);

	CHECK(Image::Read(Folder / "none.png").IsEmpty());
	CHECK(Image::ReadSize(Folder / "none.png") == glm::ivec2(0));
	CHECK_FALSE(Image().Write(Folder / "empty.png"));
}

TEST_CASE("A smaller image has the average of the old pixels, and the same shape")
{
	Image image = MakeImage(4, 2);  // 0 10 20 30, then 40 50 60 70
	image.Shrink(2);
	CHECK(image.Width == 2);
	CHECK(image.Height == 1);
	CHECK(image.Pixels == std::vector<unsigned char>{ 25, 0, 200, 255, 45, 0, 200, 255 });

	Image narrow = MakeImage(1, 25);
	narrow.Shrink(5);
	CHECK(narrow.Width == 1);  // Never 0
	CHECK(narrow.Height == 5);

	Image small = MakeImage(4, 2);
	small.Shrink(100);
	CHECK(small.Width == 4);
}

TEST_CASE("Flipping changes the order of the rows, and nothing in them")
{
	Image image = MakeImage(1, 3);
	image.Flip();
	CHECK(image.Pixels[0] == 20);
	CHECK(image.Pixels[4] == 10);
	CHECK(image.Pixels[8] == 0);
}

TEST_CASE_FIXTURE(ThumbnailFixture, "A dark sky and a bright one are both visible")
{
	// Four numbers for each pixel: red, green, blue and an exponent for all three. 128 is 1, and each step doubles the light
	const auto write = [&](const char* name, char exponent)
	{
		std::string text = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 4\n";
		for (const int light : { 64, 128, 128, 192 })
			text += std::string(3, static_cast<char>(light)) + exponent;
		Write(name, text);
	};
	write("night.hdr", 118);
	write("day.hdr", static_cast<char>(138));
	const Image night = Image::Read(Folder / "night.hdr"), day = Image::Read(Folder / "day.hdr");
	REQUIRE(night.Width == 4);
	CHECK(night.Pixels == day.Pixels);
	CHECK(night.Pixels[4] > 100);
	CHECK(night.Pixels[4] < 160);
	CHECK(night.Pixels[0] < night.Pixels[4]);
	CHECK(night.Pixels[12] > night.Pixels[4]);
	CHECK(night.Pixels[3] == 255);
}

// ----- What an asset is made from -----

TEST_CASE_FIXTURE(ThumbnailFixture, "The files behind an asset, and behind those")
{
	Write("assets/a.png", "1");
	Write("assets/wall.material", R"({ "Name": "5\" wide", "baseColorTexture": "assets/a.png" })");
	Write("assets/my models/box.gltf", R"({ "buffers": [{ "uri": "box%20data.bin" }], "images": [{ "uri" : "data:image/png;base64,AAAA" }, { "uri": "../a.png" }] })");
	Write("assets/my models/box data.bin", "1");
	Write("assets/house.prefab", R"({ "Mesh": "assets/my models/box.gltf#mesh/0", "Material": "assets/wall.material", "Name": "no/path.png" })");

	AssetFiles files;
	CHECK(files.Look("assets/a.png").Files == Texts{ "assets/a.png" });
	CHECK(files.Look("assets/wall.material").Files == Texts{ "assets/wall.material", "assets/a.png" });
	const Texts model = { "assets/my models/box.gltf", "assets/a.png", "assets/my models/box data.bin" };
	CHECK(files.Look("assets/my models/box.gltf").Files == model);
	CHECK(files.Look("assets/my models/box.gltf#mesh/0").Files == model);
	CHECK(files.Look("assets/house.prefab").Files == Texts{ "assets/house.prefab", "assets/my models/box.gltf", "assets/wall.material", "assets/a.png", "assets/my models/box data.bin" });
}

TEST_CASE_FIXTURE(ThumbnailFixture, "Two files that use each other do not keep us busy forever")
{
	Write("assets/a.prefab", R"({ "Prefab": "assets/b.prefab" })");
	Write("assets/b.prefab", R"({ "Prefab": "assets/a.prefab" })");
	CHECK(AssetFiles().Look("assets/a.prefab").Files == Texts{ "assets/a.prefab", "assets/b.prefab" });
}

TEST_CASE_FIXTURE(ThumbnailFixture, "The stamp changes with every file behind the asset")
{
	Write("assets/a.png", "1");
	Write("assets/b.png", "1");
	Write("assets/wall.material", R"({ "baseColorTexture": "assets/a.png" })");
	SetAge(Folder / "assets/wall.material", 20);
	SetAge(Folder / "assets/a.png", 10);

	AssetFiles files;
	const FilesBehind first = files.Look("assets/wall.material");
	CHECK(files.Look("assets/wall.material").Stamp == first.Stamp);
	CHECK(first.Newest == fs::last_write_time(Folder / "assets/a.png"));

	SetAge(Folder / "assets/a.png", 5);
	const FilesBehind second = files.Look("assets/wall.material");
	CHECK(second.Stamp != first.Stamp);

	// Another text, although we have read the file before
	Write("assets/wall.material", R"({ "baseColorTexture": "assets/b.png", "a": 1 })");
	CHECK(files.Look("assets/wall.material").Files.back() == "assets/b.png");

	// A missing file has a stamp too, so that we notice when it comes
	fs::remove(Folder / "assets/b.png");
	const std::string missing = files.Look("assets/wall.material").Stamp;
	Write("assets/b.png", "1");
	CHECK(files.Look("assets/wall.material").Stamp != missing);
}

// ----- The folder -----

TEST_CASE_FIXTURE(ThumbnailFixture, "A picture has another name when anything is different")
{
	const fs::path file = GetPictureFile(Folder, "assets/a.glb#mesh/1", "1");
	CHECK(file.parent_path() == Folder);
	CHECK(file == GetPictureFile(Folder, "assets/a.glb#mesh/1", "1"));
	CHECK(file == GetPictureFile(Folder, "assets/other/../a.glb#mesh/1", "1"));
	CHECK(file != GetPictureFile(Folder, "assets/a.glb#mesh/2", "1"));
	CHECK(file != GetPictureFile(Folder, "assets/a.glb#mesh/1", "2"));

	CHECK(GetPictureFile(Folder, "builtin/cube", "1") != GetPictureFile(Folder, "builtin/plane/2/1", "1"));  // Chapter 72g

	// Another project has other files with the same IDs
	fs::create_directories(Folder / "second");
	Write("Second.vizproject", R"({ "name": "Second", "assets": "second" })");
	Write("second.json", R"({ "engine": "resources", "project": "Second.vizproject" })");
	REQUIRE(Paths::Init(Folder / "second.json").empty());
	CHECK(file != GetPictureFile(Folder, "assets/a.glb#mesh/1", "1"));
}

TEST_CASE_FIXTURE(ThumbnailFixture, "Pictures come back from the folder, and broken ones leave it")
{
	const fs::path file = Folder / "pictures/a.png";
	WritePicture(file, MakeImage(2, 2));
	WritePicture(file, MakeImage(3, 3));
	CHECK(std::distance(fs::directory_iterator(Folder / "pictures"), fs::directory_iterator()) == 1);
	SetAge(file, 60);
	CHECK(ReadPicture(file).Width == 3);
	CHECK(fs::last_write_time(file) > fs::file_time_type::clock::now() - std::chrono::minutes(1));

	Write("pictures/b.png", "no picture");
	CHECK(ReadPicture(Folder / "pictures/b.png").IsEmpty());
	CHECK_FALSE(fs::exists(Folder / "pictures/b.png"));
}

TEST_CASE_FIXTURE(ThumbnailFixture, "What nobody has needed for the longest time goes first")
{
	fs::create_directories(Folder / "pictures");
	for (int i = 1; i <= 4; i++)
	{
		const std::string name = "pictures/" + std::to_string(i);
		Write(name, std::string(100, ' '));
		SetAge(Folder / name, i == 1 ? 0 : 10 - i);  // 1, 4, 3, 2
	}
	const auto count = [&] { return std::distance(fs::directory_iterator(Folder / "pictures"), fs::directory_iterator()); };
	ShrinkFolder(Folder / "pictures", 400);
	CHECK(count() == 4);
	ShrinkFolder(Folder / "pictures", 250);
	CHECK(count() == 2);
	CHECK(fs::exists(Folder / "pictures/1"));
	CHECK(fs::exists(Folder / "pictures/4"));
	ShrinkFolder(Folder / "pictures", 0);
	CHECK(count() == 0);
	ShrinkFolder(Folder / "none", 0);  // Before the first picture
}

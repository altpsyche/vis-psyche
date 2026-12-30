// Tests/src/FileImportTests.cpp
// Chapter 72e: Importing Files — what belongs to a file, files with the same name, other projects, and copying.
// Chapter 72f: File Dialog — the contents of a folder, the places of the user, and where files came from.

#include <doctest.h>

#include <Core/FileImport.h>
#include <Core/FolderList.h>
#include <Core/ImportSources.h>

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

using List = std::vector<std::string>;

struct FileImportFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheFileImportTests";
	std::string Downloads = Paths::ToUtf8(Folder.generic_u8string()) + "/downloads";
	std::string Other = Paths::ToUtf8(Folder.generic_u8string()) + "/other/assets";
	std::atomic<bool> IsStopped = false;

	FileImportFixture()
	{
		fs::remove_all(Folder);
		for (const char* folder : { "assets/models", "resources/shaders", "downloads/chair/textures", "other/assets/walls" })
			fs::create_directories(Folder / folder);
		Write("Game.vizproject", R"({ "name": "VizPsyche Tests", "assets": "assets" })");
		Write("paths.json", R"({ "engine": "resources", "project": "Game.vizproject" })");
		REQUIRE(Paths::Init(Folder / "paths.json").empty());
		Write("downloads/chair/chair.gltf", R"({ "images": [ { "uri": "textures/my%20wood.png" }, { "uri": "../metal.JPG" }, { "uri": "gone.png" } ], "buffers": [ { "uri": "chair.bin" } ] })");
		Write("downloads/chair/chair.bin", "bin");
		Write("downloads/chair/textures/my wood.png", "wood");
		Write("downloads/metal.JPG", "metal");
		Write("downloads/chair/read me.txt", "text");
		Write("other/assets/house.prefab", R"({ "Surface": "assets/walls/brick.material", "Shader": "resources/shaders/a.shader" })");
		Write("other/assets/walls/brick.material", R"({ "baseColorTexture": "assets/walls/brick.png" })");
		Write("other/assets/walls/brick.png", "red");
#ifndef _WIN32
		setenv("XDG_DATA_HOME", (Folder / "home").c_str(), 1);  // Not the trash of whoever runs the tests
#endif
	}
	~FileImportFixture() { fs::remove_all(Folder); }

	void Write(const std::string& path, const std::string& text) const
	{
		fs::create_directories((Folder / path).parent_path());
		std::ofstream(Folder / path, std::ios::binary) << text;
	}
	std::string Read(const std::string& path) const
	{
		std::ifstream stream(Folder / path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	ImportPlan Plan(const List& paths, const std::string& folder = "assets/models", bool ownFolder = true) const { return PlanImport({ paths, folder, ownFolder, {}, {} }, IsStopped); }

	static ImportFile& Find(ImportPlan& plan, const std::string& to)
	{
		const auto file = std::find_if(plan.Files.begin(), plan.Files.end(), [&](const ImportFile& each) { return each.To == to; });
		REQUIRE_MESSAGE(file != plan.Files.end(), to);
		return *file;
	}
	static std::string Copy(const ImportPlan& plan)
	{
		ImportCopy copy;
		copy.Start(plan);
		return copy.Finish();
	}
	List GetFiles() const
	{
		List files;
		for (const auto& entry : fs::recursive_directory_iterator(Folder / "assets"))
			if (entry.is_regular_file()) files.push_back(entry.path().lexically_relative(Folder).generic_string());
		std::sort(files.begin(), files.end());
		return files;
	}
};

TEST_CASE_FIXTURE(FileImportFixture, "A model brings its files along, into a folder of its own")
{
	ImportPlan plan = Plan({ Downloads + "/chair/chair.bin", Downloads + "/chair/chair.gltf" });
	CHECK(plan.Files.size() == 5);
	CHECK(Find(plan, "assets/models/chair/chair.gltf").IsDropped);
	CHECK(Find(plan, "assets/models/chair/gone.png").State == ImportState::Missing);
	REQUIRE(Copy(plan).empty());
	CHECK(GetFiles() == List{ "assets/models/chair/chair.bin", "assets/models/chair/chair.gltf", "assets/models/chair/metal.jpg", "assets/models/chair/textures/my wood.png" });
	// Only the name that has changed is written again
	CHECK(Read("assets/models/chair/chair.gltf") == R"({ "images": [ { "uri": "textures/my%20wood.png" }, { "uri": "metal.jpg" }, { "uri": "gone.png" } ], "buffers": [ { "uri": "chair.bin" } ] })");

	// The second time, there is nothing to do
	plan = Plan({ Downloads + "/chair/chair.gltf" });
	CHECK(plan.Count(ImportState::Same) == 4);
	CHECK(plan.Count(ImportState::Other) == 0);
	ImportCopy copy;
	copy.Start(plan);
	CHECK(copy.Finish().empty());
	CHECK(copy.GetDropped() == List{ "assets/models/chair/chair.gltf" });
	Find(plan = Plan({ Downloads + "/chair/chair.gltf" }, "assets/models", false), "assets/models/textures/my wood.png");
	Find(plan = Plan({ Downloads + "/chair/chair.gltf" }, "assets/models/chair"), "assets/models/chair/textures/my wood.png");
}

TEST_CASE_FIXTURE(FileImportFixture, "A .glb file brings its texture along too")
{
	const std::string text = R"({"images":[{"uri":"Textures/color map.png"}]}   )";  // 48 letters
	Write("downloads/box.glb", std::string("glTF\2\0\0\0\x44\0\0\0\x30\0\0\0JSON", 20) + text);
	Write("downloads/Textures/color map.png", "colors");
	REQUIRE(Copy(Plan({ Downloads + "/box.glb" })).empty());
	CHECK(GetFiles() == List{ "assets/models/box/Textures/color map.png", "assets/models/box/box.glb" });
	CHECK(Read("assets/models/box/box.glb") == Read("downloads/box.glb"));
}

TEST_CASE_FIXTURE(FileImportFixture, "A file with the same name is replaced, stays, or gets a neighbor")
{
	Write("assets/models/chair/textures/my wood.png", "old wood");
	Write("assets/models/chair/chair.bin", "bin");
	ImportPlan plan = Plan({ Downloads + "/chair/chair.gltf" });
	CHECK(Find(plan, "assets/models/chair/chair.bin").State == ImportState::Same);
	ImportFile& wood = Find(plan, "assets/models/chair/textures/my wood.png");
	CHECK(wood.State == ImportState::Other);

	SUBCASE("Skip")
	{
		wood.Choice = ImportChoice::Skip;
		REQUIRE(Copy(plan).empty());
		CHECK(Read("assets/models/chair/textures/my wood.png") == "old wood");
	}
	SUBCASE("Keep both, and the model finds the new one")
	{
		wood.Choice = ImportChoice::KeepBoth;
		REQUIRE(Copy(plan).empty());
		CHECK(Read("assets/models/chair/textures/my wood.png") == "old wood");
		CHECK(Read("assets/models/chair/textures/my wood_2.png") == "wood");
		CHECK(Read("assets/models/chair/chair.gltf").find("textures/my%20wood_2.png") != std::string::npos);
	}
#ifndef _WIN32  // There, it would really go into the trash
	SUBCASE("Replace, and the old one is in the trash")
	{
		REQUIRE(Copy(plan).empty());
		CHECK(Read("assets/models/chair/textures/my wood.png") == "wood");
		CHECK(Read("home/Trash/files/my wood.png") == "old wood");
	}
#endif
}

TEST_CASE_FIXTURE(FileImportFixture, "A prefab of another project brings everything along, to the same places")
{
	ImportPlan plan = Plan({ Other + "/house.prefab" });
	REQUIRE(plan.Files.size() == 3);
	REQUIRE(Copy(plan).empty());
	CHECK(GetFiles() == List{ "assets/house.prefab", "assets/walls/brick.material", "assets/walls/brick.png" });

	// This project has another brick
	Write("assets/walls/brick.png", "blue");
	plan = Plan({ Other + "/house.prefab" });
	CHECK(plan.Count(ImportState::Same) == 2);
	Find(plan, "assets/walls/brick.png").Choice = ImportChoice::KeepBoth;
	Find(plan, "assets/walls/brick.material").Choice = ImportChoice::Import;
	ImportCopy copy;
	copy.Start(plan);
#ifndef _WIN32
	REQUIRE(copy.Finish().empty());
	CHECK(Read("assets/walls/brick.material") == R"({ "baseColorTexture": "assets/walls/brick_2.png" })");
	CHECK(Read("assets/walls/brick.png") == "blue");
#else
	copy.Stop();
#endif
}

TEST_CASE_FIXTURE(FileImportFixture, "A prefab without its project says what is missing")
{
	Write("downloads/house.prefab", Read("other/assets/house.prefab"));
	ImportPlan plan = Plan({ Downloads + "/house.prefab" });
	CHECK(plan.Files.size() == 2);
	CHECK(Find(plan, "assets/walls/brick.material").State == ImportState::Missing);
	Write("assets/walls/brick.material", "{}");
	CHECK(Plan({ Downloads + "/house.prefab" }).Files.size() == 1);
}

TEST_CASE_FIXTURE(FileImportFixture, "A folder keeps its order, and only what the engine knows is chosen")
{
	ImportPlan plan = Plan({ Downloads });
	CHECK(plan.Files.size() == 6);
	CHECK(Find(plan, "assets/models/downloads/chair/read me.txt").Choice == ImportChoice::Skip);
	CHECK(Find(plan, "assets/models/downloads/chair/chair.bin").Choice == ImportChoice::Import);
	REQUIRE(Copy(plan).empty());
	CHECK(Read("assets/models/downloads/chair/chair.gltf").find("../metal.jpg") != std::string::npos);
}

TEST_CASE_FIXTURE(FileImportFixture, "Two files with the same name find different places, and bad names become good ones")
{
	Write("downloads/a/wall.png", "a");
	Write("downloads/b/Wall.png", "b");
	Write("downloads/.hidden.png", "c");
	const ImportPlan plan = Plan({ Downloads + "/a/wall.png", Downloads + "/b/Wall.png", Downloads + "/.hidden.png" }, "assets");
	REQUIRE(plan.Files.size() == 3);
	CHECK(plan.Files[0].To == "assets/wall.png");
	CHECK(plan.Files[1].To == "assets/Wall_2.png");
	CHECK(plan.Files[2].To == "assets/hidden.png");
	CHECK(plan.Files[2].IsRenamed);
}

TEST_CASE_FIXTURE(FileImportFixture, "A stopped or broken import leaves nothing behind")
{
	ImportPlan plan = Plan({ Downloads + "/chair/chair.gltf" });
	{
		ImportCopy copy;
		copy.Start(plan);
		copy.Stop();
	}
	CHECK(GetFiles().empty());
	CHECK_FALSE(fs::exists(Folder / "assets/models/chair"));

	fs::remove(Folder / "downloads/chair/textures/my wood.png");  // After the plan
	CHECK(Copy(plan).starts_with("my wood.png cannot be copied"));
	CHECK(GetFiles().empty());
	CHECK_FALSE(fs::exists(Folder / "assets/models/chair"));
}

TEST_CASE_FIXTURE(FileImportFixture, "A file of this project is known")
{
	Write("assets/models/a.glb", "");
	CHECK(GetProjectPath(Paths::ToUtf8(Folder / "assets/models/a.glb")) == "assets/models/a.glb");
	CHECK(GetProjectPath(Downloads + "/metal.JPG").empty());
}

// ----- Chapter 72f -----

TEST_CASE_FIXTURE(FileImportFixture, "An import knows where its files went, also after they got other names")
{
	REQUIRE(Copy(Plan({ Downloads + "/chair/chair.gltf" })).empty());
	fs::create_directories(Folder / "assets/images");
	fs::rename(Folder / "assets/models/chair/textures/my wood.png", Folder / "assets/images/oak.png");
	Write("assets/models/chair/chair.gltf", "old");
	Write("downloads/chair/textures/my wood.png", "new wood");

	ImportRequest request{ { Downloads + "/chair/chair.gltf" }, "assets", true, {}, {} };
	request.Places = { { Downloads + "/chair/chair.gltf", "assets/models/chair/chair.gltf" }, { Downloads + "/chair/textures/my wood.png", "assets/images/oak.png" } };
	ImportPlan plan = PlanImport(request, IsStopped);
	CHECK(Find(plan, "assets/images/oak.png").State == ImportState::Other);
	CHECK(Find(plan, "assets/models/chair/chair.bin").State == ImportState::Same);
#ifndef _WIN32  // There, the old ones would really go into the trash
	REQUIRE(Copy(plan).empty());
	CHECK(Read("assets/images/oak.png") == "new wood");
	CHECK(Read("assets/models/chair/chair.gltf").find("../../images/oak.png") != std::string::npos);
	CHECK(PlanImport(request, IsStopped).Count(ImportState::Other) == 0);
#endif
}

TEST_CASE_FIXTURE(FileImportFixture, "The sources stay for the next start, and follow new names")
{
	Write("assets/a.png", "");
	Write("assets/b.png", "");
	{
		ImportSources sources(Folder / "imports.json");
		sources.Load();
		sources.Add({ { "assets/a.png", "/x/a.png" }, { "assets/b.png", "/x/b.png" }, { "assets/gone.png", "/x/gone.png" } });
		fs::rename(Folder / "assets/a.png", Folder / "assets/c.png");
		sources.Rename({ { "assets/a.png", "assets/c.png" } });
	}
	ImportSources sources(Folder / "imports.json");
	sources.Load();
	CHECK(sources.Get("assets/c.png") == "/x/a.png");
	CHECK(sources.Get("assets/b.png") == "/x/b.png");
	CHECK(sources.Get("assets/a.png").empty());
	CHECK(sources.GetAll().size() == 2);
}

TEST_CASE_FIXTURE(FileImportFixture, "A folder is read and sorted")
{
	Write("downloads/Apple.png", "12345");
	Write("downloads/.secret", "");
	FolderContents contents = ReadFolder(Downloads);
	REQUIRE(contents.Fault.empty());
	const auto names = [&]
	{
		List result;
		for (const FolderEntry& entry : contents.Entries) result.push_back(entry.Name);
		return result;
	};
	Write("downloads/zebra.png", "1");
	contents = ReadFolder(Downloads);
	SortEntries(contents.Entries, FolderOrder::Name, false);
	CHECK(names() == List{ "chair", ".secret", "Apple.png", "metal.JPG", "zebra.png" });
	CHECK(contents.Entries[0].IsFolder);
	CHECK(contents.Entries[0].Path == Downloads + "/chair");
	CHECK(contents.Entries[1].IsHidden);
	CHECK(contents.Entries[2].Size == 5);
	SortEntries(contents.Entries, FolderOrder::Name, true);
	CHECK(names() == List{ "chair", "zebra.png", "metal.JPG", "Apple.png", ".secret" });
	SortEntries(contents.Entries, FolderOrder::Size, false);
	CHECK(names() == List{ "chair", ".secret", "zebra.png", "Apple.png", "metal.JPG" });
	CHECK_FALSE(ReadFolder(Downloads + "/nowhere").Fault.empty());
}

TEST_CASE("The folders of the user have names in their own language")
{
	const std::string text = "# A comment\nXDG_DESKTOP_DIR=\"$HOME/Schreibtisch\"\nXDG_DOWNLOAD_DIR=\"/data/Downloads/\"\n#XDG_PICTURES_DIR=\"$HOME/No\"\nXDG_DOCUMENTS_DIR=\"$HOME/\"\n";
	CHECK(ReadUserFolders(text, "/home/me") == List{ "/home/me/Schreibtisch", "/data/Downloads" });
	CHECK(ReadUserFolders("", "/home/me").empty());
	CHECK(ReadUserFolders("XDG_DOWNLOAD_DIR=\"$HOME/D\"", "/home/me") == List{ "/home/me/D" });
	CHECK(FormatSize(10) == "1 KB");
	CHECK(FormatSize(3 * 1024 * 1024) == "3.0 MB");
}

// Tests/src/PathsTests.cpp
// Chapter 55: Projects and Paths — every path must lead to the right folder, or to an error.
// Chapter 67b: The Editor Program — a user folder without a project.

#include <doctest.h>

#include <VizEngine/Core/Paths.h>

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using VizEngine::Paths;

// An engine and a project in a folder of their own. The folder is deleted at the end of each test
struct TestFolder
{
	fs::path Root = fs::temp_directory_path() / "VizPsycheTests";

	TestFolder()
	{
		fs::remove_all(Root);
		fs::create_directories(Root / "engine/shaders");
		fs::create_directories(Root / "game");
		Write("paths.json", R"({ "engine": "engine", "project": "game/Game.vizproject" })");
		Write("game/Game.vizproject", R"({ "name": "VizPsyche Tests", "assets": "art" })");
	}
	~TestFolder() { fs::remove_all(Root); }

	void Write(const fs::path& file, const std::string& text) { std::ofstream(Root / file) << text; }
	std::string Init() { return Paths::Init(Root / "paths.json"); }
};

TEST_CASE("The first folder of a path says who owns the file")
{
	TestFolder folder;
	REQUIRE(folder.Init() == "");

	CHECK(Paths::GetProjectName() == "VizPsyche Tests");
	CHECK(Paths::GetStartScene() == "");  // Not every project has one (Chapter 65)
	CHECK(Paths::Resolve("resources/shaders/ssr.shader") == folder.Root / "engine/shaders/ssr.shader");
	CHECK(Paths::Resolve("assets/Duck.glb") == folder.Root / "game/art/Duck.glb");
	CHECK(Paths::Resolve("./assets//Duck.glb") == folder.Root / "game/art/Duck.glb");
}

TEST_CASE("An absolute path stays as it is")
{
	const fs::path file = fs::temp_directory_path() / "Duck.glb";
	CHECK(Paths::Resolve(Paths::ToUtf8(file)) == file);
}

TEST_CASE("A path without a known first folder is refused")
{
	TestFolder folder;
	REQUIRE(folder.Init() == "");

	for (const char* path : { "", "Duck.glb", "assetsfolder/Duck.glb", "../assets/Duck.glb", "assets/../../Duck.glb" })
	{
		CAPTURE(path);
		CHECK(Paths::Resolve(path).empty());
	}
}

TEST_CASE("A name with other characters survives")
{
	TestFolder folder;
	folder.Write("game/Game.vizproject", R"({ "name": "Spiel für Jörg", "assets": "größe" })");
	REQUIRE(folder.Init() == "");

	CHECK(Paths::GetProjectName() == "Spiel für Jörg");
	CHECK(Paths::ToUtf8(Paths::Resolve("assets/ö.png").filename()) == "ö.png");
	CHECK(Paths::ToUtf8(Paths::Resolve("assets/ö.png").parent_path().filename()) == "größe");
}

TEST_CASE("A broken file gives a message")
{
	TestFolder folder;

	SUBCASE("No paths file") { fs::remove(folder.Root / "paths.json"); }
	SUBCASE("No JSON") { folder.Write("paths.json", "{ engine: "); }
	SUBCASE("JSON, but no object") { folder.Write("paths.json", "[1, 2]"); }
	SUBCASE("No engine") { fs::remove_all(folder.Root / "engine"); }
	SUBCASE("A number instead of a text") { folder.Write("paths.json", R"({ "engine": "engine", "project": 5 })"); }
	SUBCASE("No project file") { fs::remove(folder.Root / "game/Game.vizproject"); }
	SUBCASE("Project without a name") { folder.Write("game/Game.vizproject", "{}"); }
	SUBCASE("The name is another folder") { folder.Write("game/Game.vizproject", R"({ "name": ".." })"); }
	SUBCASE("The name is a path") { folder.Write("game/Game.vizproject", R"({ "name": "a/b" })"); }

	CHECK(folder.Init() != "");
}

TEST_CASE("The project file can name the first scene")  // Chapter 65
{
	TestFolder folder;
	folder.Write("game/Game.vizproject", R"({ "name": "VizPsyche Tests", "assets": "art", "startScene": "assets/scenes/first.scene" })");
	REQUIRE(folder.Init() == "");
	CHECK(Paths::GetStartScene() == "assets/scenes/first.scene");
}

TEST_CASE("The paths file can name the library of a game")  // Chapter 66d
{
	TestFolder folder;
	folder.Write("paths.json", R"({ "engine": "engine", "project": "game/Game.vizproject", "library": "game/Spiel für Jörg.so" })");
	REQUIRE(folder.Init() == "");
	CHECK(Paths::ToUtf8(Paths::GetGameLibrary().filename()) == "Spiel für Jörg.so");
	CHECK(Paths::GetGameLibrary().parent_path() == folder.Root / "game");

	folder.Write("paths.json", R"({ "engine": "engine", "project": "game/Game.vizproject", "library": "" })");
	REQUIRE(folder.Init() == "");
	CHECK(Paths::GetGameLibrary().empty());
}

TEST_CASE("A program can have a user folder of its own")
{
	TestFolder folder;
	Paths::SetUserFolder("VizPsyche Tests Program");
	const fs::path file = Paths::GetUserFile(".log");  // Before Init()
	REQUIRE(folder.Init() == "");
	const fs::path same = Paths::GetUserFile(".log");
	Paths::SetUserFolder("");
	const fs::path project = Paths::GetUserFile(".log");

	CHECK(file.parent_path().filename() == "VizPsyche Tests Program");
	CHECK(same.parent_path() == file.parent_path());
	CHECK(project.parent_path().filename() == "VizPsyche Tests");
	fs::remove(file.parent_path());
	fs::remove(project.parent_path());
}

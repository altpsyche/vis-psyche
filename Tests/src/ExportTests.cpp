// Tests/src/ExportTests.cpp
// Chapter 73c: Export — what goes along, what may be deleted, and a finished folder.
// Chapter 73d: Pack Files — an export with a pack, and names with wrong letters.

#include <doctest.h>

#include <Core/AssetUsers.h>
#include <Core/ExportCommand.h>
#include <Core/ExportFiles.h>
#include <Core/GameExport.h>
#include <Core/ProgramFile.h>
#include <Core/ProjectDocument.h>
#include <Core/TextHistory.h>

#include <VizEngine/Core/Files.h>
#include <VizEngine/Core/PackFile.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

struct ExportFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheExportTests";
	fs::path Project = Folder / "my pond";
	ExportOptions Options;

	ExportFixture()
	{
		fs::remove_all(Folder);
		// A package without a compiler: its game is an empty file (Chapter 72j)
		Write("engine/lib/cmake/VizPsyche/VizPsycheConfig.cmake", R"(
			function(vizpsyche_add_game target project)
				if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/broken")
					message(FATAL_ERROR "It does not work")
				endif()
				set(out "${CMAKE_CURRENT_BINARY_DIR}")
				file(WRITE "${out}/${target}.so" "${CMAKE_BUILD_TYPE}")
				file(WRITE "${out}/${target}.so.stamp" "")
				file(WRITE "${out}/${target}.paths.json" "{ \"project\": \"${CMAKE_CURRENT_SOURCE_DIR}/${project}\", \"library\": \"${out}/${target}.so\" }")
			endfunction()
		)");
		Write("engine/lib/libVizEngine.so", "");  // On Windows, the one next to the tests is taken
		Write("resources/shaders/a.shader", "shader");
		Write("resources/editor/big.ttf", "not for players");
		Write("resources/licenses.txt", "The engine");
		Write("my pond/CMakeLists.txt", "cmake_minimum_required(VERSION 3.21)\nproject(Pond LANGUAGES NONE)\nfind_package(VizPsyche REQUIRED)\nvizpsyche_add_game(Pond Pond.vizproject)\n");
		Write("my pond/src/Game.cpp", "Open(\"assets/two.scene\");\nLoad(\"assets/levels/\" + name);\nLoad(\"assets/gone.png\");");
		Write("my pond/art/main.scene", R"({ "model": "assets/duck/duck.gltf#mesh/0", "other": "assets/a.material", "shape": "builtin/cube" })");
		Write("my pond/art/two.scene", R"({ "next": "assets/main.scene" })");
		Write("my pond/art/a.material", R"({ "texture": "assets/a.png" })");
		Write("my pond/art/a.png", "12345");
		Write("my pond/art/icon.png", "");
		Write("my pond/art/input.json", "{}");
		Write("my pond/art/duck/duck.gltf", R"({ "buffers": [ { "uri": "the%20duck.bin" } ] })");
		Write("my pond/art/duck/the duck.bin", "");
		Write("my pond/art/duck/LICENSE.md", "The duck");
		Write("my pond/art/levels/one.scene", "{}");
		Write("my pond/art/music/song.ogg", "");
		Write("my pond/art/unused.material", R"({ "texture": "assets/unused.png" })");
		Write("my pond/art/unused.png", "");
		Write("my pond/art/unused/LICENSE", "Nobody");
		WriteProject("");
		REQUIRE(Paths::OpenProject(Project / "Pond.vizproject", Folder / "resources") == "");
	}
	~ExportFixture() { fs::remove_all(Folder); }

	void WriteProject(const std::string& more) const
	{
		Write("my pond/Pond.vizproject", R"({ "name": "My Pond", "assets": "art", "startScene": "assets/main.scene", "icon": "assets/icon.png")" + more + " }");
	}
	void Write(const std::string& path, const std::string& text) const
	{
		fs::create_directories((Folder / path).parent_path());
		std::ofstream(Folder / path, std::ios::binary) << text;
	}
	static std::string Read(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	static std::vector<std::string> GetPaths(const std::vector<ExportFile>& files)
	{
		std::vector<std::string> paths;
		for (const ExportFile& file : files) paths.push_back(file.Path + (file.IsMissing ? "?" : ""));
		return paths;
	}
	ExportState Run(GameExport& game) const
	{
		game.Start(Options, {});
		for (int i = 0; i < 6000 && game.IsWorking(); i++)
		{
			game.Update();
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return game.GetState();
	}
};

// ----- What goes along -----

TEST_CASE_FIXTURE(ExportFixture, "An export follows all names from the first scene and the code")
{
	const std::vector<ExportFile> files = ListExport({});
	CHECK(GetPaths(files) == std::vector<std::string>{ "assets/a.material", "assets/a.png", "assets/duck/duck.gltf", "assets/duck/the duck.bin", "assets/gone.png?",
		"assets/icon.png", "assets/input.json", "assets/levels/one.scene", "assets/main.scene", "assets/two.scene" });
	const auto getReason = [&](const std::string& path) { return std::find_if(files.begin(), files.end(), [&](const ExportFile& file) { return file.Path == path; })->Reason; };
	CHECK(getReason("assets/main.scene") == "First scene");
	CHECK(getReason("assets/a.png") == "assets/a.material");
	CHECK(getReason("assets/two.scene") == "src/Game.cpp:1");
	CHECK(getReason("assets/levels/one.scene") == "src/Game.cpp:2");
	CHECK(files[1].Size == 5);
}

TEST_CASE_FIXTURE(ExportFixture, "Files and folders can always go along, with everything that they name")
{
	const std::vector<std::string> paths = GetPaths(ListExport({ "assets/music", "assets/unused.material", "assets/lost" }));
	for (const char* path : { "assets/music/song.ogg", "assets/unused.material", "assets/unused.png", "assets/lost?" })
	{
		CAPTURE(path);
		CHECK(std::find(paths.begin(), paths.end(), path) != paths.end());
	}
}

TEST_CASE_FIXTURE(ExportFixture, "Only licenses of assets that go along are found")
{
	const std::vector<fs::path> licenses = FindLicenses(ListExport({}));
	REQUIRE(licenses.size() == 1);
	CHECK(licenses[0].filename() == "LICENSE.md");
}

TEST_CASE_FIXTURE(ExportFixture, "The settings are in the project file, and the rest of it stays")
{
	CHECK(ReadExportSettings() == ExportSettings());
	CHECK(ExportSettings().GetProgram() == "MyPond");
	TextHistory history;
	ProjectDocument document(Project / "Pond.vizproject", history);
	const std::string before = Read(Project / "Pond.vizproject");
	const ExportSettings settings{ "Pond", { "assets/music" } };
	WriteExportSettings(settings);
	document.TakeChange();
	CHECK(ReadExportSettings() == settings);
	CHECK(settings.GetProgram() == "Pond");
	CHECK(Paths::GetProjectName() == "My Pond");

	// The project settings keep the entry, and their undo reaches it
	document.Settings.Window.Width = 900;
	CHECK(document.Save() == "");
	CHECK(ReadExportSettings() == settings);
	CHECK(history.Undo() == "");
	CHECK(history.Undo() == "");
	CHECK(Read(Project / "Pond.vizproject") == before);
}

TEST_CASE_FIXTURE(ExportFixture, "What always goes along is not unused")
{
	const ProjectFiles files = ListProject();
	CHECK(FindUnused(files, UserSearch().Look(files, {})) == std::vector<std::string>{ "assets/unused.material" });
	WriteExportSettings({ "", { "assets/unused.material" } });
	CHECK(FindUnused(files, UserSearch().Look(files, {})).empty());
}

// ----- Changes in a program -----

TEST_CASE_FIXTURE(ExportFixture, "The kind of a Windows program is one number in its header")
{
	std::string program(400, '\0');
	program[0] = 'M', program[1] = 'Z', program[60] = static_cast<char>(200);
	program[200] = 'P', program[201] = 'E';
	program[200 + 24 + 68] = 3;
	Write("a.exe", program);
	CHECK(RemoveConsole(Folder / "a.exe"));
	program[200 + 24 + 68] = 2;
	CHECK(Read(Folder / "a.exe") == program);

	Write("b.exe", "MZ");
	CHECK_FALSE(RemoveConsole(Folder / "b.exe"));
	CHECK(Read(Folder / "b.exe") == "MZ");
	CHECK_FALSE(RemoveConsole(Folder / "gone.exe"));
}

TEST_CASE("An icon is square, begins with the lowest row, and with blue")
{
	const Image picture{ 2, 1, { 1, 2, 3, 4, 5, 6, 7, 8 } };
	const std::vector<unsigned char> icon = MakeIcon(picture, 2);
	REQUIRE(icon.size() == 40 + 16 + 8);  // Header, pixels, mask
	CHECK(icon[4] == 2);
	CHECK(icon[8] == 4);
	CHECK(std::vector<unsigned char>(icon.begin() + 40, icon.begin() + 56) == std::vector<unsigned char>{ 0, 0, 0, 0, 0, 0, 0, 0, 3, 2, 1, 4, 7, 6, 5, 8 });
	CHECK(MakeIcon({ 4, 4, std::vector<unsigned char>(64, 9) }, 2).size() == 64);
}

TEST_CASE_FIXTURE(ExportFixture, "The newest version of a library counts")
{
	Write("a", std::string("\x7F" "ELF GLIBC_2.4\0GLIBC_2.38\0GLIBCXX_3.4.9\0GLIBC_PRIVATE\0", 52));
	Write("b", std::string("\x7F" "ELF GLIBC_2.5\0GLIBCXX_3.4.31\0", 30));
	Write("c", "GLIBC_9.9");
	CHECK(GetNeededLibraries({ Folder / "a", Folder / "b", Folder / "c", Folder / "gone" }) == "GLIBC 2.38 and GLIBCXX 3.4.31");
	CHECK(GetNeededLibraries({ Folder / "c" }).empty());
}

// ----- The folder -----

TEST_CASE_FIXTURE(ExportFixture, "Only an empty folder or an older export may be replaced")
{
	CHECK(CheckExportFolder(Folder / "new") == "");
	CHECK(CheckExportFolder(Project) != "");
	CHECK(CheckExportFolder(Project / "Pond.vizproject") != "");
	fs::create_directories(Folder / "empty");
	CHECK(CheckExportFolder(Folder / "empty") == "");
	Write("built/Pond.paths.json", R"({ "engine": "", "project": "", "library": "" })");  // One from CMake
	CHECK(CheckExportFolder(Folder / "built") != "");
	Write("built/Pond.paths.json", R"({ "export": "Test" })");
	CHECK(CheckExportFolder(Folder / "built") == "");
}

TEST_CASE_FIXTURE(ExportFixture, "An export contains everything that the game needs, and nothing else")
{
	GameExport game(Folder / "engine");
	REQUIRE(game.CheckProject() == "");
	Options.Kind = ExportOptions::Test;
	Options.Zip = true;
	Options.Pack = false;  // Chapter 73d
	REQUIRE(Run(game) == ExportState::Done);

	const fs::path folder = Project / "build/export/Test/MyPond";
	CHECK(game.GetResult().Folder == folder);
	CHECK(game.GetResult().Warnings.front().find("gone.png") != std::string::npos);
	CHECK(fs::file_size(folder.parent_path() / "MyPond.zip") > 0);
	CHECK(fs::exists(game.GetResult().Program));
	CHECK(Read(folder / "Pond.so") == "RelWithDebInfo");
	CHECK(fs::exists(folder / "engine/shaders/a.shader"));
	CHECK_FALSE(fs::exists(folder / "engine/editor"));
	CHECK(fs::exists(folder / "assets/duck/the duck.bin"));
	CHECK_FALSE(fs::exists(folder / "assets/unused.png"));
	CHECK(Read(folder / "LICENSES.txt").find("The engine") == 0);
	CHECK(Read(folder / "LICENSES.txt").find("The duck") != std::string::npos);
	for (const char* file : { "MyPond.paths.json", "MyPond.vizproject" })
		CHECK(Read(folder / file).find(Paths::ToUtf8(Folder)) == std::string::npos);

	// As the player reads it, in another place
	fs::rename(folder, Folder / "moved");
	REQUIRE(Paths::Init(Folder / "moved/MyPond.paths.json") == "");
	CHECK(Paths::GetExport() == "Test");
	CHECK(Paths::GetProjectName() == "My Pond");
	CHECK(fs::exists(Paths::Resolve(Paths::GetStartScene())));
	CHECK(fs::exists(Paths::GetGameLibrary()));
	REQUIRE(Paths::OpenProject(Project / "Pond.vizproject", Folder / "resources") == "");
	CHECK(Paths::GetExport() == "");
}

TEST_CASE_FIXTURE(ExportFixture, "All assets and shaders can be in one pack")
{
	GameExport game(Folder / "engine");
	REQUIRE(Run(game) == ExportState::Done);
	const fs::path folder = game.GetResult().Folder;
	CHECK(game.GetResult().Pack == folder / "MyPond.pack");
	for (const char* name : { "assets", "engine", "MyPond.vizproject" }) CHECK_FALSE(fs::exists(folder / name));

	PackFile pack;
	REQUIRE(pack.Open(folder / "MyPond.pack") == "");
	CHECK(pack.GetEntries().size() == 11);  // 9 assets, a shader, the project
	fs::rename(folder, Folder / "moved");
	REQUIRE(Paths::Init(Folder / "moved/MyPond.paths.json") == "");
	CHECK(Paths::GetProjectName() == "My Pond");
	CHECK(Files::Exists(Paths::Resolve(Paths::GetStartScene())));
	CHECK(Files::Exists(Paths::Resolve("assets/duck/the duck.bin")));
	CHECK(Files::Read(Paths::Resolve("resources/shaders/a.shader")) == "shader");
}

TEST_CASE_FIXTURE(ExportFixture, "Capital letters count, as they do in a pack")
{
	Write("my pond/art/a.material", R"({ "texture": "assets/A.png" })");
	const std::vector<std::string> paths = GetPaths(ListExport({}));
	CHECK(std::find(paths.begin(), paths.end(), "assets/A.png?") != paths.end());
}

TEST_CASE_FIXTURE(ExportFixture, "A new export replaces the old one, a failed one does not")
{
	GameExport game(Folder / "engine");
	Options.Kind = ExportOptions::Test;
	Options.Folder = Paths::ToUtf8(Folder / "games");
	REQUIRE(Run(game) == ExportState::Done);
	Write("games/MyPond/old.txt", "");
	Write("my pond/broken", "");
	CHECK(Run(game) == ExportState::Done);  // CMake has nothing to do, so it does not notice
	CHECK_FALSE(fs::exists(Folder / "games/MyPond/old.txt"));

	Write("games/MyPond/old.txt", "");
	fs::remove_all(Project / "build");
	CHECK(Run(game) == ExportState::Failed);
	CHECK(game.GetResult().Fault != "");
	CHECK(fs::exists(Folder / "games/MyPond/old.txt"));
	fs::remove(Project / "broken");

	// Somebody else's files
	fs::remove(Folder / "games/MyPond/MyPond.paths.json");
	CHECK(Run(game) == ExportState::Failed);
	CHECK(fs::exists(Folder / "games/MyPond/old.txt"));
	CHECK(std::distance(fs::directory_iterator(Folder / "games"), {}) == 1);
}

TEST_CASE_FIXTURE(ExportFixture, "An export can be stopped")
{
	GameExport game(Folder / "engine");
	game.Start(Options, {});
	CHECK(game.IsWorking());
	game.Stop();
	CHECK(game.GetState() == ExportState::Failed);
	CHECK_FALSE(fs::exists(Project / "build/export/Release"));
}

TEST_CASE_FIXTURE(ExportFixture, "Some projects cannot be exported")
{
	CHECK(GameExport({}).CheckProject() != "");
	const GameExport game(Folder / "engine");
	WriteExportSettings({ "assets", {} });
	CHECK(game.CheckProject() != "");
	WriteExportSettings({ "a/b", {} });
	CHECK(game.CheckProject() != "");
	WriteExportSettings({ "Pond", {} });
	CHECK(game.CheckProject() == "");
	fs::remove(Project / "CMakeLists.txt");
	CHECK(game.CheckProject() != "");
}

TEST_CASE("The arguments of an export")
{
	const auto command = ExportCommand::Read({ "Debug", "a b.vizproject", "--zip", "--to", "games" });
	REQUIRE(command);
	CHECK(command->Options.Kind == ExportOptions::Debug);
	CHECK(command->Options.Zip);
	CHECK(command->Options.Pack);  // Chapter 73d
	CHECK_FALSE(ExportCommand::Read({ "Debug", "a.vizproject", "--loose" })->Options.Pack);
	CHECK(fs::path(command->Options.Folder) == fs::absolute("games"));
	CHECK(command->Project == "a b.vizproject");
	for (const std::vector<std::string>& wrong : { std::vector<std::string>{}, { "Release" }, { "a.vizproject" }, { "Fast", "a.vizproject" }, { "Test", "a.vizproject", "--to" }, { "Test", "a", "b" } })
		CHECK_FALSE(ExportCommand::Read(wrong));
}

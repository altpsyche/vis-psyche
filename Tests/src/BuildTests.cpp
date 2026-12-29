// Tests/src/BuildTests.cpp
// Chapter 72j: Building the Code — programs that work for us, what compilers write, and when the game is built.

#include <doctest.h>

#include <Core/BuildOutput.h>
#include <Core/GameBuild.h>
#include <Core/LogHistory.h>
#include <Core/Programs.h>

#include <VizEngine/Core/Paths.h>

#include <spdlog/spdlog.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

static std::string ReadAll(Process& process)
{
	std::string text;
	for (int i = 0; i < 2000 && process.IsRunning(); i++)
	{
		text += process.Read();
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	return text;
}

// ----- Programs -----

TEST_CASE("A process gives its text and its exit code")
{
	Process process;
	REQUIRE(process.Start({ "cmake", "-E", "echo", "two words" }));
	CHECK(process.IsRunning());
	CHECK(ReadAll(process).find("two words") == 0);
	CHECK(process.GetExitCode() == 0);

	REQUIRE(process.Start({ "cmake", "-E", "cat", "no such file" }));
	CHECK(ReadAll(process).find("no such file") != std::string::npos);  // An error is in the same text
	CHECK(process.GetExitCode() != 0);

	CHECK_FALSE(process.Start({ "vizpsyche-no-such-program" }));
	CHECK_FALSE(process.IsRunning());
}

TEST_CASE("A process gets our variables")
{
	Process process;
	REQUIRE(process.Start({ "cmake", "-E", "environment" }, { { "VIZPSYCHE_TEST", "a b" } }));
	CHECK(ReadAll(process).find("VIZPSYCHE_TEST=a b") != std::string::npos);
}

TEST_CASE("A lot of text does not get stuck in the pipe")
{
	const fs::path file = fs::temp_directory_path() / "VizPsycheBuildTests.txt";
	std::ofstream(file, std::ios::binary) << std::string(3'000'000, 'x');
	Process process;
	REQUIRE(process.Start({ "cmake", "-E", "cat", Paths::ToUtf8(file) }));
	CHECK(ReadAll(process).size() == 3'000'000);
	fs::remove(file);
}

TEST_CASE("Stopping a process does not wait for its end")
{
	Process process;
	REQUIRE(process.Start({ "cmake", "-E", "sleep", "30" }));
	const auto begin = std::chrono::steady_clock::now();
	process.Stop();
	CHECK_FALSE(process.IsRunning());
	CHECK(std::chrono::steady_clock::now() - begin < std::chrono::seconds(5));
}

#ifndef _WIN32
TEST_CASE("Stopping a process also stops what it has started")
{
	const fs::path file = fs::temp_directory_path() / "VizPsycheBuildTests.txt";
	fs::remove(file);
	Process process;
	REQUIRE(process.Start({ "sh", "-c", "(sleep 0.5; touch '" + Paths::ToUtf8(file) + "') & wait" }));
	process.Stop();
	std::this_thread::sleep_for(std::chrono::milliseconds(800));
	CHECK_FALSE(fs::exists(file));
}
#endif

TEST_CASE("A command is divided at its spaces")
{
	using List = std::vector<std::string>;
	CHECK(SplitCommand("code --goto {file}:{line}") == List{ "code", "--goto", "{file}:{line}" });
	CHECK(SplitCommand("  \"C:/My Tools/edit.exe\"   -n \"\" ") == List{ "C:/My Tools/edit.exe", "-n", "" });
	CHECK(SplitCommand("-DA=\"b c\"") == List{ "-DA=b c" });
	CHECK(SplitCommand("   ").empty());
	CHECK(FindProgram("cmake"));
	CHECK_FALSE(FindProgram("vizpsyche-no-such-program"));
	CHECK_FALSE(OpenCode("vizpsyche-no-such-program {file}", "a.cpp", 1));
}

// ----- What the tools write -----

TEST_CASE("Mistakes and warnings of all tools are known")
{
	for (const char* line : {
		"/home/me/src/a.cpp:12:5: error: 'x' was not declared in this scope",
		"/home/me/src/a.cpp:1:10: fatal error: b.h: No such file or directory",
		"C:\\me\\a.cpp(12,5): error C2065: 'x': undeclared identifier [C:\\me\\Game.vcxproj]",
		"Game.obj : error LNK2019: unresolved external symbol",
		"/usr/bin/ld: a.cpp:(.text+0x5): undefined reference to `Run()'",
		"CMake Error at CMakeLists.txt:5 (find_package):" })
	{
		CAPTURE(line);
		CHECK(GetBuildLevel(line) == BuildLevel::Error);
	}
	CHECK(GetBuildLevel("a.cpp:1:2: warning: unused variable 'error'") == BuildLevel::Warning);
	CHECK(GetBuildLevel("CMake Warning (dev) at CMakeLists.txt:5 (x):") == BuildLevel::Warning);
	CHECK(GetBuildLevel("[2/4] Building CXX object error.cpp.o") == BuildLevel::Note);
	CHECK(GetBuildLevel("compilation terminated due to -fmax-errors=1.") == BuildLevel::Note);
}

TEST_CASE("Make and Ninja say how far they are")
{
	CHECK(GetBuildProgress("[ 50%] Building CXX object").value() == doctest::Approx(0.5f));
	CHECK(GetBuildProgress("[100%] Built target Game").value() == doctest::Approx(1.0f));
	CHECK(GetBuildProgress("[3/12] Linking").value() == doctest::Approx(0.25f));
	for (const char* line : { "", "[", "[1/0] x", "[abc]", "Building 50%", "[1/2 x", "[12:30:05] text" })
	{
		CAPTURE(line);
		CHECK_FALSE(GetBuildProgress(line));
	}
}

TEST_CASE("A line names a place in the code")
{
	const auto check = [](const char* line, const std::string& file, int number)
	{
		CAPTURE(line);
		const auto place = FindCodePlace(line);
		REQUIRE(place);
		CHECK(place->File == file);
		CHECK(place->Line == number);
	};
	check("/home/me/my game/a.cpp:12:5: error: x", "/home/me/my game/a.cpp", 12);
	check("src/a.h:7: warning: x", "src/a.h", 7);
	check("C:\\me\\a.cpp(12,5): error C2065: x", "C:\\me\\a.cpp", 12);
	check("  C:\\me\\a.cpp(12): warning C4100: x", "C:\\me\\a.cpp", 12);
	check("C:/me/a.cpp:3:1: error: x", "C:/me/a.cpp", 3);
	check("In file included from /me/a.cpp:2:", "/me/a.cpp", 2);
	check("                 from /me/b.cpp:4:", "/me/b.cpp", 4);
	check("CMake Error at CMakeLists.txt:5 (find_package):", "CMakeLists.txt", 5);
	for (const char* line : { "", "[12:30:05] text", "12:30:05 a", "[1/2] Building a.cpp.o", "Game loaded: /me/Game.so", "ninja: build stopped: subcommand failed." })
	{
		CAPTURE(line);
		CHECK_FALSE(FindCodePlace(line));
	}
}

TEST_CASE("The console forgets the lines of one source")
{
	const auto history = std::make_shared<LogHistory>();
	spdlog::logger build("Build", history), game("Client", history);
	build.error("old mistake");
	game.info("hello");
	history->Forget("Build");
	std::deque<LogLine> lines;
	uint64_t version = 0;
	history->Read(lines, version);
	REQUIRE(lines.size() == 1);
	CHECK(lines[0].Text == "hello");
}

// ----- Building -----

// A package without a compiler: its game is an empty file
struct BuildFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheGameBuildTests";
	fs::path Project = Folder / "my game";
	std::unique_ptr<GameBuild> Build;
	std::vector<std::pair<BuildLevel, std::string>> Lines;
	int Starts = 0;
	int Ends = 0;
	double Now = 0.0;

	BuildFixture()
	{
		fs::remove_all(Folder);
		Write("engine/lib/cmake/VizPsyche/VizPsycheConfig.cmake", R"(
			function(vizpsyche_add_game target project)
				foreach(source IN LISTS ARGN)
					file(STRINGS "${source}" text)
					if(text MATCHES "mistake")
						message(STATUS "x")
						message(FATAL_ERROR "The compiler does not like ${CMAKE_CURRENT_SOURCE_DIR}/${source}")
					endif()
				endforeach()
				set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ARGN})
				set(out "${CMAKE_CURRENT_BINARY_DIR}")
				file(WRITE "${out}/${target}.so" "")
				file(WRITE "${out}/${target}.so.stamp" "")
				file(WRITE "${out}/${target}.paths.json" "{ \"project\": \"${CMAKE_CURRENT_SOURCE_DIR}/${project}\", \"library\": \"${out}/${target}.so\" }")
			endfunction()
		)");
		Write("my game/Game.vizproject", R"({ "name": "Game" })");
		Write("my game/CMakeLists.txt", "cmake_minimum_required(VERSION 3.21)\nproject(Game LANGUAGES NONE)\nfind_package(VizPsyche REQUIRED)\nvizpsyche_add_game(Game Game.vizproject src/Game.cpp)\n");
		Write("my game/src/Game.cpp", "int a;");
		Open();
	}
	~BuildFixture()
	{
		Build.reset();
		fs::remove_all(Folder);
	}

	void Write(const std::string& path, const std::string& text) const
	{
		fs::create_directories((Folder / path).parent_path());
		std::ofstream(Folder / path, std::ios::binary) << text;
	}
	// As if the editor had been started again
	void Open()
	{
		Build = std::make_unique<GameBuild>(Project / "Game.vizproject", FindPackage(Folder / "engine/bin/Editor"));
		Build->OnStart = [this] { Starts++; Lines.clear(); };
		Build->OnLine = [this](BuildLevel level, const std::string& line) { Lines.emplace_back(level, line); };
		Build->OnEnd = [this] { Ends++; };
	}
	void Wait(int ends)
	{
		for (int i = 0; i < 4000 && Ends < ends; i++) Step(0.0);
	}
	void Step(double seconds)
	{
		Now += seconds;
		Build->Update(Now);
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	// Enough looks at the source files to notice a change
	void Look() { for (int i = 0; i < 16; i++) Step(0.3); }
};

TEST_CASE_FIXTURE(BuildFixture, "The package is next to the folder of the program")
{
	CHECK(FindPackage(Folder / "engine/bin/Editor") == Folder / "engine");
	CHECK(FindPackage(Folder / "engine/bin/Debug/Editor.exe") == Folder / "engine");
	CHECK(FindPackage(Folder / "other/bin/Editor").empty());
}

TEST_CASE_FIXTURE(BuildFixture, "Only a game from the package can be built")
{
	CHECK(Build->IsPossible());
	CHECK_FALSE(GameBuild(Project / "Game.vizproject", {}).IsPossible());
	Write("my game/CMakeLists.txt", "add_executable(Game a.cpp)");
	CHECK_FALSE(HasGameCode(Project));
	CHECK_FALSE(HasGameCode(Folder / "gone"));
	Open();
	Build->Start();
	CHECK(Build->GetState() == BuildState::None);
}

TEST_CASE_FIXTURE(BuildFixture, "A build makes the library of the game")
{
	CHECK(Build->FindLibrary().empty());
	Build->Start();
	CHECK(Build->IsWorking());
	Wait(1);
	CHECK(Build->GetState() == BuildState::Done);
	CHECK(Build->CountMistakes() == 0);
	CHECK(Build->FindLibrary() == Project / "build/editor/Game.so");

	// While the build writes, there is no stamp
	fs::remove(Project / "build/editor/Game.so.stamp");
	CHECK(Build->FindLibrary().empty());
}

TEST_CASE_FIXTURE(BuildFixture, "Other arguments begin with an empty folder, the same ones do not")
{
	Build->Start();
	Wait(1);
	Write("my game/build/editor/mark.txt", "");
	Open();
	Build->Start();
	Wait(2);
	CHECK(fs::exists(Project / "build/editor/mark.txt"));
	Build->Options.Type = 0;
	Build->Start();
	Wait(3);
	CHECK(Build->GetState() == BuildState::Done);
	CHECK_FALSE(fs::exists(Project / "build/editor/mark.txt"));
	Write("my game/build/editor/mark.txt", "");
	Build->StartAgain();
	Wait(4);
	CHECK_FALSE(fs::exists(Project / "build/editor/mark.txt"));
}

TEST_CASE_FIXTURE(BuildFixture, "A mistake is counted, and the file is found")
{
	Write("my game/src/Game.cpp", "mistake");
	Build->Start();
	Wait(1);
	CHECK(Build->GetState() == BuildState::Failed);
	REQUIRE(Build->CountMistakes() == 1);
	std::string line;
	for (const auto& [level, text] : Lines)
		if (level == BuildLevel::Error) line = text;
	for (const auto& [level, text] : Lines)
		if (level != BuildLevel::Note || text.find("does not like") != std::string::npos)
			CHECK(text.find(Paths::ToUtf8(Project)) == std::string::npos);  // The short path
	const auto place = FindCodePlace(line);
	REQUIRE(place);
	CHECK(fs::exists(Build->FindFile(place->File)));
	CHECK(Build->FindFile("src/Game.cpp") == Project / "src/Game.cpp");
	CHECK(Build->FindFile("gone.cpp").empty());

	Write("my game/src/Game.cpp", "int a;");
	Build->Start();
	CHECK(Build->CountMistakes() == 0);
	Wait(2);
	CHECK(Build->GetState() == BuildState::Done);
}

TEST_CASE_FIXTURE(BuildFixture, "Saving a file starts a build")
{
	Look();
	CHECK(Starts == 0);  // The state at the beginning is no change
	Write("my game/src/New.h", "int b;");
	Look();
	CHECK(Starts == 1);
	Wait(1);
	Look();
	CHECK(Starts == 1);
	Write("my game/assets/Notes.txt", "The assets are no code");
	Write("my game/build/Other.cpp", "");
	Write("my game/readme.md", "");
	Look();
	CHECK(Starts == 1);
	Build->Options.WhenSaved = false;
	fs::remove(Project / "src/New.h");
	Look();
	CHECK(Starts == 1);
	Build->Options.WhenSaved = true;
	Look();
	CHECK(Starts == 2);
}

TEST_CASE_FIXTURE(BuildFixture, "Two wishes during a build give one more build")
{
	Build->Start();
	Build->Start();
	Build->Start();
	Wait(2);
	Look();
	CHECK(Starts == 2);
	CHECK(Ends == 2);
}

TEST_CASE_FIXTURE(BuildFixture, "A build can be stopped")
{
	Build->Start();
	Build->Start();  // The second one is forgotten too
	Build->Stop();
	CHECK(Build->GetState() == BuildState::Failed);
	CHECK(Ends == 1);
	Look();
	CHECK(Starts == 1);
	Build->Start();
	Wait(2);
	CHECK(Build->GetState() == BuildState::Done);
}

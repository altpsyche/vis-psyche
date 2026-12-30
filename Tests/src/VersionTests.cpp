// Tests/src/VersionTests.cpp
// Chapter 73e: Versions and Tools — projects of other versions, the programs that a game needs, and the report.

#include <doctest.h>

#include <Core/ProjectList.h>
#include <Core/ProjectTemplates.h>
#include <Core/ProjectVersion.h>
#include <Core/SystemReport.h>
#include <Core/ToolCheck.h>

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/ProjectSettings.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

struct VersionFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheVersionTests";
	std::string File = Paths::ToUtf8((Folder / "pond/Pond.vizproject").generic_u8string());

	VersionFixture() { fs::remove_all(Folder); }
	~VersionFixture() { fs::remove_all(Folder); }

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
};

// ----- Versions -----

TEST_CASE("Versions are compared as numbers")
{
	CHECK(CompareVersions("0.1", "0.1") == VersionFit::Same);
	CHECK(CompareVersions("0.1.7", "0.1") == VersionFit::Same);
	CHECK(CompareVersions("0.9", "0.10") == VersionFit::Older);
	CHECK(CompareVersions("0.10", "0.9") == VersionFit::Newer);
	CHECK(CompareVersions("1.0", "0.9") == VersionFit::Newer);
	CHECK(CompareVersions("", "0.1") == VersionFit::Older);
	CHECK(CompareVersions("abc", "0.1") == VersionFit::Older);
	CHECK(std::string(VP_ENGINE_VERSION).starts_with(GetEngineVersion() + "."));
}

TEST_CASE("The version is an entry of the project")
{
	ProjectSettings project;
	CHECK(ReadProject(R"({ "name": "Pond", "engine": "0.3" })", project) == "");
	CHECK(project.Engine == "0.3");
	CHECK(WriteProject("", project).find(R"("engine": "0.3")") != std::string::npos);
	project.Engine.clear();
	CHECK(WriteProject("", project).find("engine") == std::string::npos);
}

TEST_CASE_FIXTURE(VersionFixture, "An update changes only the versions")
{
	Write("pond/Pond.vizproject", R"({ "name": "Pond", "assets": "assets", "mine": 5 })");
	Write("pond/CMakeLists.txt", "project(Pond)\nfind_package( VizPsyche 1.0 REQUIRED)\nfind_package(Other 1.0)\n");
	REQUIRE(UpdateProject(File) == "");
	CHECK(ReadProjectVersion(File) == GetEngineVersion());
	CHECK(Read("pond/Pond.vizproject").find(R"("mine": 5)") != std::string::npos);
	CHECK(Read("pond/CMakeLists.txt") == "project(Pond)\nfind_package( VizPsyche REQUIRED)\nfind_package(Other 1.0)\n");
	CHECK_FALSE(fs::exists(Folder / "pond/CMakeLists.txt.new"));
}

TEST_CASE_FIXTURE(VersionFixture, "An update leaves other code alone")
{
	const std::string code = "find_package(VizPsyche REQUIRED)\n";
	Write("pond/Pond.vizproject", R"({ "name": "Pond", "assets": "assets" })");
	Write("pond/CMakeLists.txt", code);
	const auto before = fs::last_write_time(Folder / "pond/CMakeLists.txt");
	REQUIRE(UpdateProject(File) == "");
	CHECK(Read("pond/CMakeLists.txt") == code);
	CHECK(fs::last_write_time(Folder / "pond/CMakeLists.txt") == before);
}

TEST_CASE_FIXTURE(VersionFixture, "A damaged project is not updated")
{
	Write("pond/Pond.vizproject", "{ no JSON");
	CHECK(UpdateProject(File) != "");
	CHECK(Read("pond/Pond.vizproject") == "{ no JSON");
}

TEST_CASE_FIXTURE(VersionFixture, "The user is asked once about a newer project")
{
	Write("pond/Pond.vizproject", R"({ "name": "Pond", "assets": "assets", "engine": "99.1" })");
	ProjectList list(Folder / "projects.json");
	list.Add({ File });
	CHECK(list.NeedsAnswer(File));
	list.Accept(File, "99.1");
	ProjectList again(Folder / "projects.json");
	again.Load();
	CHECK_FALSE(again.NeedsAnswer(File));

	Write("pond/Pond.vizproject", R"({ "name": "Pond", "assets": "assets", "engine": "99.2" })");
	CHECK(again.NeedsAnswer(File));  // The answer was for another version
	Write("pond/Pond.vizproject", R"({ "name": "Pond", "assets": "assets" })");
	CHECK(again.NeedsAnswer(File));  // Older than ours, so it can be updated
	REQUIRE(UpdateProject(File) == "");
	CHECK_FALSE(again.NeedsAnswer(File));
}

TEST_CASE_FIXTURE(VersionFixture, "A new project has our version")
{
	Write("template/@CODE@.vizproject", R"({ "name": "@NAME@", "assets": "assets" })");
	Write("template/template.txt", "A pond");
	REQUIRE(MakeProject({ "Pond", "", Folder / "template" }, "Pond", Folder / "pond") == "");
	CHECK(ReadProjectVersion(File) == GetEngineVersion());
}

// ----- Tools -----

TEST_CASE("The output of CMake says which tool is missing")
{
	const auto getState = [](int code, const std::string& text) { return ReadToolReport(code, text).State; };
	const ToolReport ready = ReadToolReport(0, "-- The CXX compiler\r\n-- TOOLS CMake 4.2.1, GNU 16.2.1\r\n-- Configuring done\r\n");
	CHECK(ready.State == ToolState::Ready);
	CHECK(ready.Text == "CMake 4.2.1, GNU 16.2.1");

	CHECK(getState(1, "CMake Error at CMakeLists.txt:1 (cmake_minimum_required):\n  CMake 3.21 or higher is required.  You are running version 3.16.3\n") == ToolState::OldCMake);
	CHECK(getState(1, "  No CMAKE_CXX_COMPILER could be found.\n") == ToolState::NoCompiler);
	CHECK(getState(1, "  The CMAKE_CXX_COMPILER:\n\n    g++\n\n  is not a full path and was not found in the\n  PATH.\n") == ToolState::NoCompiler);
	CHECK(getState(1, "  Generator\n\n    Visual Studio 17 2022\n\n  could not find any instance of Visual Studio.\n") == ToolState::NoCompiler);
	CHECK(getState(1, "something else") == ToolState::Failed);
	CHECK(getState(1, "-- TOOLS CMake 4.2.1, GNU 16.2.1\n") == ToolState::Failed);

	const ToolReport other = ReadToolReport(1, "  package:\n\n    This engine needs a game from the compiler GNU, version 11.4.0 or newer.\n    Yours is\n  Clang 21.1.0.  Choose another one with -DCMAKE_CXX_COMPILER=\n");
	CHECK(other.State == ToolState::OtherCompiler);
	CHECK(other.Text == "This engine needs a game from the compiler GNU, version 11.4.0 or newer. Yours is Clang 21.1.0.");
}

TEST_CASE("Each system has its command")
{
	CHECK(GetInstallCommand("NAME=\"Ubuntu\"\nID=ubuntu\nID_LIKE=debian\n").find("apt") != std::string::npos);
	CHECK(GetInstallCommand("ID=linuxmint\nID_LIKE=\"ubuntu debian\"").find("apt") != std::string::npos);
	CHECK(GetInstallCommand("ID=cachyos\nID_LIKE=arch\n").find("pacman") != std::string::npos);
	CHECK(GetInstallCommand("ID=\"rocky\"\nID_LIKE=\"rhel centos fedora\"\n").find("dnf") != std::string::npos);
	CHECK(GetInstallCommand("ID=\"opensuse-tumbleweed\"\nID_LIKE=\"opensuse suse\"\n").find("zypper") != std::string::npos);
	CHECK(GetInstallCommand("ID=nixos\nVERSION_ID=arch\n") == "");
	CHECK(GetInstallCommand("") == "");
}

TEST_CASE_FIXTURE(VersionFixture, "A check ends with an answer")
{
	Write("package/lib/cmake/VizPsyche/VizPsycheConfig.cmake", "set(VizPsyche_FOUND TRUE)\n");
	ToolCheck check(Folder / "tools", Folder / "package");
	check.Start({});
	for (int i = 0; i < 6000 && check.IsWorking(); i++)
	{
		check.Update();
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	CAPTURE(check.Get().Output);
	CHECK(check.Get().State != ToolState::Checking);
#ifndef _WIN32
	CHECK(check.Get().State == ToolState::Ready);  // It has just built these tests
#endif

	ToolCheck none(Folder / "tools", {});
	none.Start({});
	CHECK(none.Get().State == ToolState::None);
}

// ----- The report -----

TEST_CASE("The report has everything")
{
	const std::string report = GetSystemReport("Card 5", "OpenGL 4.6");
	for (const char* part : { VP_ENGINE_VERSION, "Card 5", "OpenGL 4.6", "System: " }) CHECK(report.find(part) != std::string::npos);
	CHECK_FALSE(GetSystemName().empty());
}

TEST_CASE("Licenses are divided at their names")
{
	const std::vector<License> licenses = SplitLicenses("Before\n\n========== A ==========\n\nOne\nTwo\n\n\n========== B, a part of A ==========\r\n\r\n================================================\r\nThree\r\n");
	REQUIRE(licenses.size() == 2);
	CHECK(licenses[0].Name == "A");
	CHECK(licenses[0].Text == "One\nTwo\n");
	CHECK(licenses[1].Name == "B, a part of A");
	CHECK(licenses[1].Text == "================================================\nThree\n");
	CHECK(SplitLicenses("").empty());
}

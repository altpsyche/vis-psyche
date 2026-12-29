// Tests/src/ProjectTests.cpp
// Chapter 72i: Creating and Opening Projects — a program without a paths file, the list of projects, and templates.

#include <doctest.h>

#include <Core/ProjectList.h>
#include <Core/ProjectTemplates.h>
#include <Core/Programs.h>

#include <VizEngine/Core/Paths.h>

#include <atomic>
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

using List = std::vector<std::string>;

struct ProjectListFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheProjectTests";
	std::string Root = Paths::ToUtf8(Folder.generic_u8string());
	std::string Ducks = Root + "/ducks/Ducks.vizproject";
	std::string Apples = Root + "/more/apples/Apples.vizproject";
	ProjectList Known{ Folder / "projects.json" };

	ProjectListFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "resources/shaders");
		Write("ducks/Ducks.vizproject", R"({ "name": "Ducks", "assets": "art", "startScene": "assets/pond.scene" })");
		Write("more/apples/Apples.vizproject", R"({ "name": "Apples", "assets": "assets" })");
	}
	~ProjectListFixture() { fs::remove_all(Folder); }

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
	List GetNames() const
	{
		List names;
		for (const KnownProject& project : Known.Get()) names.push_back(project.Name);
		return names;
	}
};

TEST_CASE_FIXTURE(ProjectListFixture, "A project opens without a paths file")
{
	REQUIRE(Paths::OpenProject(Folder / "ducks/Ducks.vizproject", Folder / "resources") == "");
	CHECK(Paths::GetProjectName() == "Ducks");
	CHECK(Paths::GetStartScene() == "assets/pond.scene");
	CHECK(Paths::GetGameLibrary().empty());
	CHECK(Paths::Resolve("assets/a.png") == Folder / "ducks/art/a.png");
	CHECK(Paths::Resolve("resources/shaders/a.shader") == Folder / "resources/shaders/a.shader");
}

TEST_CASE_FIXTURE(ProjectListFixture, "Without a project there are only the files of the engine")
{
	REQUIRE(Paths::OpenProject(Folder / "ducks/Ducks.vizproject", Folder / "resources") == "");
	REQUIRE(Paths::OpenProject({}, Folder / "resources") == "");  // Nothing of the first one is left
	CHECK(Paths::GetProjectFile().empty());
	CHECK(Paths::GetStartScene() == "");
	CHECK(Paths::Resolve("assets/a.png").empty());
	CHECK(Paths::Resolve("resources/shaders") == Folder / "resources/shaders");
}

TEST_CASE_FIXTURE(ProjectListFixture, "A project that cannot be opened says why")
{
	Write("bad/Bad.vizproject", "{ this is no JSON");
	CHECK(Paths::OpenProject(Folder / "gone.vizproject", Folder / "resources").find("There is no file") == 0);
	CHECK(Paths::OpenProject(Folder / "bad/Bad.vizproject", Folder / "resources").find("not a valid JSON object") != std::string::npos);
	CHECK(Paths::OpenProject({}, Folder / "ducks").find("No shaders") == 0);
	CHECK(Paths::ReadProjectName(Folder / "bad/Bad.vizproject") == "");
	CHECK(Paths::ReadProjectName(Folder / "ducks/Ducks.vizproject") == "Ducks");
}

TEST_CASE_FIXTURE(ProjectListFixture, "A project is found by its file or by its folder")
{
	CHECK(FindProjectFile(Folder / "ducks") == Ducks);
	CHECK(FindProjectFile(Folder / "ducks/Ducks.vizproject") == Ducks);
	CHECK(FindProjectFile(Folder / "more") == "");  // It is one folder deeper
	CHECK(FindProjectFile(Folder / "projects.json") == "");
	CHECK(FindProjectFile(Folder / "gone") == "");
}

TEST_CASE_FIXTURE(ProjectListFixture, "The search leaves out what is no project")
{
	Write("ducks/build/Copy.vizproject", R"({ "name": "Copy" })");
	Write(".hidden/Hidden.vizproject", R"({ "name": "Hidden" })");
	Write("broken/Broken.vizproject", "text");
	std::atomic<bool> isStopped = false;
	CHECK(SearchProjects(Folder, isStopped) == List{ Ducks, Apples });
	isStopped = true;
	CHECK(SearchProjects(Folder, isStopped).empty());
	isStopped = false;
	CHECK(SearchProjects(Folder / "gone", isStopped).empty());
}

TEST_CASE_FIXTURE(ProjectListFixture, "The list stays on the disk")
{
	Known.Load();  // There is no file yet
	CHECK(Known.Get().empty());
	Known.Add({ Ducks, Apples, Ducks });
	Known.NoteOpened(Ducks);
	Known.SwitchStar(Apples);

	ProjectList other(Folder / "projects.json");
	other.Load();
	REQUIRE(other.Get().size() == 2);
	CHECK(other.Get()[0].File == Apples);
	CHECK(other.Get()[0].IsStarred);
	CHECK(other.Get()[0].Opened == "");
	CHECK(other.Get()[1].Name == "Ducks");
	CHECK(other.Get()[1].Opened.size() == std::string("2026-12-30 14:05").size());
	CHECK(other.GetLast() == Ducks);
}

TEST_CASE_FIXTURE(ProjectListFixture, "The order is an option, and a star always wins")
{
	Known.Add({ Ducks, Apples });
	CHECK(GetNames() == List{ "Apples", "Ducks" });  // Never opened, so by name
	Known.NoteOpened(Ducks);
	CHECK(GetNames() == List{ "Ducks", "Apples" });
	Known.Options.Order = ProjectOptions::ByName;
	Known.Save();
	CHECK(GetNames() == List{ "Apples", "Ducks" });
	Known.Options.Order = ProjectOptions::ByFolder;
	Known.Save();
	CHECK(GetNames() == List{ "Ducks", "Apples" });
	Known.SwitchStar(Apples);
	CHECK(GetNames() == List{ "Apples", "Ducks" });
	CHECK(Known.Options.Order == ProjectOptions::ByFolder);  // Reading the file again has kept it
}

TEST_CASE_FIXTURE(ProjectListFixture, "A project that is gone keeps its name until somebody removes it")
{
	Known.Add({ Ducks, Apples });
	Known.NoteOpened(Ducks);
	fs::remove(Folder / "ducks/Ducks.vizproject");
	Known.Load();
	REQUIRE(Known.Get().size() == 2);
	CHECK(Known.Get()[0].IsMissing);
	CHECK(Known.Get()[0].Name == "Ducks");
	CHECK(Known.GetLast() == "");

	Known.RemoveMissing();
	CHECK(GetNames() == List{ "Apples" });
	Known.Remove(Apples);
	CHECK(Known.Get().empty());
	CHECK(fs::exists(Folder / "more/apples/Apples.vizproject"));
}

TEST_CASE_FIXTURE(ProjectListFixture, "Two editors do not lose the projects of each other")
{
	ProjectList other(Folder / "projects.json");
	Known.Load();
	other.Load();
	Known.Add({ Ducks });
	other.Add({ Apples });
	CHECK(other.Get().size() == 2);
}

TEST_CASE("A name for the code has only letters and digits")
{
	CHECK(GetCodeName("My 2nd Game") == "My2ndGame");
	CHECK(GetCodeName("2048") == "Game2048");
	CHECK(GetCodeName("Spaß & Co") == "SpaCo");
	CHECK(GetCodeName("???") == "Game");
}

TEST_CASE_FIXTURE(ProjectListFixture, "Templates are folders with a description")
{
	Write("own/Zebra/template.txt", "Stripes\n");
	Write("own/Ant/template.txt", "Small");
	Write("own/No Template/readme.txt", "text");
	Write("mine/Bee/template.txt", "Honey");
	const auto templates = ListTemplates({ Folder / "own", Folder / "gone", Folder / "mine" });
	REQUIRE(templates.size() == 3);
	CHECK(templates[0].Name == "Ant");
	CHECK(templates[1].Name == "Zebra");
	CHECK(templates[1].Description == "Stripes");
	CHECK(templates[2].Name == "Bee");  // Those of the user come last
}

TEST_CASE_FIXTURE(ProjectListFixture, "A new project is a copy of the template with other names")
{
	Write("own/Ant/template.txt", "Small");
	Write("own/Ant/@CODE@.vizproject", R"({ "name": "@NAME@", "assets": "assets" })");
	Write("own/Ant/src/@CODE@.cpp", "// @NAME@ @CODE@ @OTHER@");
	const std::string picture = std::string("\0@NAME@", 7);
	Write("own/Ant/assets/a.png", picture);
	const ProjectTemplate source = ListTemplates({ Folder / "own" }).at(0);

	REQUIRE(MakeProject(source, "Big Ant", Folder / "new/Big Ant") == "");
	CHECK(FindProjectFile(Folder / "new/Big Ant") == Root + "/new/Big Ant/BigAnt.vizproject");
	CHECK(Paths::ReadProjectName(Folder / "new/Big Ant/BigAnt.vizproject") == "Big Ant");
	CHECK(Read("new/Big Ant/src/BigAnt.cpp") == "// Big Ant BigAnt @OTHER@");
	CHECK(Read("new/Big Ant/assets/a.png") == picture);
	CHECK_FALSE(fs::exists(Folder / "new/Big Ant/template.txt"));

	// Not over other files
	CHECK(MakeProject(source, "Big Ant", Folder / "new/Big Ant") != "");
	CHECK(MakeProject(source, "a/b", Folder / "new/b") != "");
	CHECK(MakeProject(source, "Ant", "relative") != "");
	CHECK_FALSE(fs::exists(Folder / "new/b"));
}

TEST_CASE_FIXTURE(ProjectListFixture, "A template that disappears leaves nothing behind")
{
	const ProjectTemplate source{ "Gone", "Text", Folder / "own/Gone" };
	CHECK(MakeProject(source, "Ant", Folder / "new/Ant") != "");
	CHECK_FALSE(fs::exists(Folder / "new/Ant"));
	fs::create_directories(Folder / "mine");
	CHECK(MakeProject(source, "Ant", Folder / "mine") != "");
	CHECK(fs::exists(Folder / "mine"));  // It was there before
}

TEST_CASE("The templates of the editor make projects that can be opened")
{
	const fs::path folder = fs::temp_directory_path() / "VizPsycheTemplateTests";
	fs::remove_all(folder);
	const auto templates = ListTemplates({ fs::path(TEST_EDITOR_RESOURCES) / "templates" });
	REQUIRE(templates.size() == 2);
	for (const ProjectTemplate& source : templates)
	{
		CAPTURE(source.Name);
		const fs::path project = folder / source.Name;
		REQUIRE(MakeProject(source, "My Game", project) == "");
		REQUIRE(Paths::OpenProject(project / "MyGame.vizproject", fs::path(TEST_EDITOR_RESOURCES).parent_path()) == "");
		CHECK(Paths::GetProjectName() == "My Game");
		CHECK(fs::exists(Paths::Resolve(Paths::GetStartScene())));
		CHECK(fs::exists(project / "src/MyGame.cpp"));
		CHECK(fs::exists(project / ".gitignore"));
	}
	fs::remove_all(folder);
}

TEST_CASE("A program that does not exist does not start")
{
	CHECK_FALSE(StartProgram({ "vizpsyche-no-such-program" }));
}

#ifndef _WIN32
TEST_CASE_FIXTURE(ProjectListFixture, "An argument reaches the other program as it is")
{
	const std::string name = Root + "/a \"b\" $HOME ü";
	REQUIRE(StartProgram({ "touch", name }));
	for (int i = 0; i < 200 && !fs::exists(name); i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
	CHECK(fs::exists(name));
}
#endif

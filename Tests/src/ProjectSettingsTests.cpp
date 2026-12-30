// Tests/src/ProjectSettingsTests.cpp
// Chapter 73: Project Settings — the project file, the way back, and the folder of the player.
// Chapter 73b: Editing Actions — the file with the keys, and actions in C++.

#include <doctest.h>

#include <Core/ActionDocument.h>
#include <Core/AssetUsers.h>
#include <Core/FileChanges.h>
#include <Core/ProjectDocument.h>
#include <Core/Recovery.h>
#include <Core/TextHistory.h>

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/ProjectSettings.h>
#include <VizEngine/Engine.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

struct ProjectSettingsFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheProjectSettingsTests";
	fs::path File = Folder / "Pond.vizproject";

	ProjectSettingsFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "resources/shaders");
		Write("assets/a.scene", "{}");
		Write("assets/duck.png", "");
		Write("Pond.vizproject", R"({ "name": "Pond", "assets": "assets", "startScene": "assets/a.scene", "note": "from me" })");
		REQUIRE(Paths::OpenProject(File, Folder / "resources") == "");
	}
	~ProjectSettingsFixture()
	{
		Paths::Init();  // The one of the tests
		fs::remove_all(Folder);
	}

	void Write(const std::string& path, const std::string& text) const
	{
		fs::create_directories((Folder / path).parent_path());
		std::ofstream(Folder / path, std::ios::binary) << text;
	}
	std::string Read(const std::string& path = "Pond.vizproject") const
	{
		std::ifstream stream(Folder / path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	// As if another program had written it a moment later
	void WriteLater(const std::string& path, const std::string& text) const
	{
		const auto time = fs::last_write_time(Folder / path);
		Write(path, text);
		fs::last_write_time(Folder / path, time + std::chrono::seconds(2));
	}
};

TEST_CASE("Project settings survive the way through the file")
{
	ProjectSettings project{ "Pond", "art", "assets/a.scene", "assets/duck.png", "Old Pond", { "The Pond", 1600, 900, ProjectWindow::Fullscreen, false, false }, "0.1" };
	ProjectSettings read;
	CHECK(ReadProject(WriteProject("", project), read) == "");
	CHECK(read == project);
}

TEST_CASE("A project file has only what is not usual, and what others have written")
{
	ProjectSettings project;
	project.Name = "Pond";
	project.Assets = "assets";
	CHECK(WriteProject("", project) == "{\n  \"name\": \"Pond\",\n  \"assets\": \"assets\"\n}\n");

	project.Window.Width = 1000;
	const std::string text = WriteProject(R"({ "note": [1, 2], "name": "Lake", "assets": "assets", "window": { "height": 500, "glass": true } })", project);
	CHECK(text.find("\"note\"") < text.find("\"name\""));  // In the old order
	CHECK(text.find("\"glass\": true") != std::string::npos);
	CHECK(text.find("height") == std::string::npos);
	CHECK(text.find("\"width\": 1000") != std::string::npos);
}

TEST_CASE("Entries that make no sense have their usual values")
{
	ProjectSettings project;
	CHECK(ReadProject(R"({ "name": "Pond", "icon": 5, "userFolder": "../other", "window": { "width": "wide", "height": 1, "mode": "round", "resizable": 0 } })", project) == "");
	CHECK(project.Icon.empty());
	CHECK(project.GetUserFolder() == "Pond");
	CHECK(project.Window.Width == 1280);
	CHECK(project.Window.Height == WindowSettings::MinSize);
	CHECK(project.Window.Mode == ProjectWindow::Windowed);
	CHECK(project.Window.Resizable);

	CHECK(ReadProject("[]", project) != "");
	CHECK(ReadProject(R"({ "name": "a/b" })", project) != "");
	CHECK(ReadProject(R"({ "name": "Pond", "window": 3 })", project) == "");
}

TEST_CASE("The engine starts as the project wants it")
{
	ProjectSettings project;
	project.Name = "Pond";
	CHECK(MakeConfig(project).Title == "Pond");
	CHECK(MakeConfig(project).Width == 1280);

	project.Window = { "The Pond", 1600, 900, ProjectWindow::Maximized, false, false };
	const EngineConfig config = MakeConfig(project);
	CHECK(config.Title == "The Pond");
	CHECK(config.Height == 900);
	CHECK(config.Maximized);
	CHECK_FALSE(config.Fullscreen);
	CHECK_FALSE(config.Resizable);
	CHECK_FALSE(config.VSync);
}

TEST_CASE("A change is in the file at once, and undo takes it back")
{
	ProjectSettingsFixture test;
	TextHistory history;
	ProjectDocument document(test.File, history);
	const std::string before = test.Read();
	CHECK(document.Save() == "");  // Nothing to do
	CHECK_FALSE(history.CanUndo());

	document.Settings.Window.Title = "Ducks";
	CHECK(document.Save() == "");
	CHECK(test.Read().find("Ducks") != std::string::npos);
	CHECK(test.Read().find("from me") != std::string::npos);
	CHECK(Paths::GetProject().GetTitle() == "Ducks");

	document.Settings.StartScene.clear();
	CHECK(document.Save() == "");
	CHECK(Paths::GetStartScene() == "");

	CHECK(history.Undo() == "");
	document.Read();
	CHECK(Paths::GetStartScene() == "assets/a.scene");
	CHECK(history.Undo() == "");
	document.Read();
	CHECK(test.Read() == before);
	CHECK_FALSE(history.CanUndo());
	CHECK(history.Redo() == "");
	document.Read();
	CHECK(document.Settings.Window.Title == "Ducks");

	document.Settings.Window.Title = "Geese";
	CHECK(document.Save() == "");
	CHECK_FALSE(history.CanRedo());
	CHECK_FALSE(document.Update());  // It was us
}

TEST_CASE("A new name keeps the folder of the player")
{
	ProjectSettingsFixture test;
	TextHistory history;
	ProjectDocument document(test.File, history);
	document.Settings.Name = "Lake";
	CHECK(document.Save() == "");
	CHECK(Paths::GetProjectName() == "Lake");
	CHECK(Paths::GetProject().GetUserFolder() == "Pond");
	document.Settings.Name = "Sea";
	CHECK(document.Save() == "");
	CHECK(Paths::GetProject().GetUserFolder() == "Pond");

	document.Settings.Name = "Pond";
	CHECK(document.Save() == "");
	CHECK(document.Settings.UserFolder == "");  // Not needed any more

	for (const char* name : { "", "a/b", ".hidden", "CON" })
	{
		CAPTURE(name);
		document.Settings.Name = name;
		CHECK(document.Save() != "");
		CHECK(document.Settings.Name == "Pond");
	}
}

TEST_CASE("A change from outside ends the history")
{
	ProjectSettingsFixture test;
	TextHistory history;
	ProjectDocument document(test.File, history);
	document.Settings.Window.Width = 1000;
	CHECK(document.Save() == "");

	test.WriteLater("Pond.vizproject", R"({ "name": "Lake", "assets": "assets" })");
	document.Update();
	CHECK(document.Update());  // The time has to be the same twice
	CHECK(document.Settings.Name == "Lake");
	CHECK(Paths::GetProjectName() == "Lake");
	CHECK_FALSE(history.CanUndo());

	// Somebody is not done with it
	test.WriteLater("Pond.vizproject", R"({ "name": "La)");
	document.Update();
	CHECK_FALSE(document.Update());
	CHECK(document.Settings.Name == "Lake");
}

TEST_CASE("First scene and icon follow their files")
{
	ProjectSettingsFixture test;
	TextHistory history;
	ProjectDocument document(test.File, history);
	document.Settings.Icon = "assets/duck.png";
	CHECK(document.Save() == "");

	UserSearch search;
	const ProjectUses uses = search.Look(ListProject(), {});
	CHECK(uses.GetUsers("assets/duck.png").contains("Pond.vizproject"));
	CHECK(FindUnused(ListProject(), uses).empty());

	std::string fault;
	CHECK(CarryOut(PlanChange({ { "assets/duck.png", "assets/goose.png" }, { "assets/a.scene", "assets/b.scene" } }, true), fault));
	CHECK(Paths::GetProject().Icon == "assets/goose.png");
	CHECK(Paths::GetStartScene() == "assets/b.scene");
	document.Read();
	CHECK(document.Settings == Paths::GetProject());
	CHECK(document.Settings.Icon == "assets/goose.png");
}

TEST_CASE("Two projects with one folder")
{
	ProjectSettingsFixture test;
	test.Write("copy/Pond.vizproject", R"({ "name": "pond", "assets": "assets" })");
	test.Write("old/Lake.vizproject", R"({ "name": "Lake", "assets": "assets", "userFolder": "Pond" })");
	test.Write("own/Pond.vizproject", R"({ "name": "Pond", "assets": "assets", "userFolder": "Pond 2" })");
	std::vector<std::string> files;
	for (const char* file : { "Pond.vizproject", "copy/Pond.vizproject", "old/Lake.vizproject", "own/Pond.vizproject", "gone/Pond.vizproject" })
		files.push_back(Paths::ToUtf8((test.Folder / file).generic_u8string()));

	const std::vector<std::string> shared = FindSharedFolders(files[0], Paths::GetProject(), files);
	REQUIRE(shared.size() == 2);
	CHECK(shared[0].starts_with("pond ("));
	CHECK(shared[1].starts_with("Lake ("));
}

// ----- Chapter 73b -----

TEST_CASE("Actions are in their file at once")
{
	ProjectSettingsFixture test;
	const fs::path file = test.Folder / "assets/input.json";
	TextHistory history;
	ActionDocument document(file, history);  // There is no file yet
	CHECK_FALSE(document.IsBroken());
	CHECK(document.Actions.empty());

	// The third direction is still empty, and the second binding too
	document.Actions.push_back({ "Move", "vector", {}, { { { { "up", "W" }, { "down", "S" }, { "left", "" } }, 0.0f }, { { { "control", "" } }, 0.0f } } });
	CHECK(document.Save() == "");
	CHECK(test.Read("assets/input.json") == "{\n  \"Move\": { \"type\": \"vector\", \"bindings\": [ { \"up\": \"W\", \"down\": \"S\" } ] }\n}\n");
	CHECK(document.Actions[0].Bindings.size() == 1);

	document.Actions[0].Bindings.push_back({ { { "control", "" } }, 0.0f });
	CHECK(document.Save() == "");
	CHECK(document.Actions[0].Bindings.size() == 1);
	CHECK(history.CanUndo());
	history.Undo();
	document.Read();
	CHECK(document.Actions.empty());
	CHECK_FALSE(history.CanUndo());  // The empty one was no step

	test.WriteLater("assets/input.json", "{ \"Move\": ");
	document.Update();
	CHECK(document.Update());
	CHECK(document.IsBroken());
	document.Actions.push_back({ "Jump", "button", {}, {} });
	CHECK(document.Save() == "");
	CHECK(test.Read("assets/input.json") == "{ \"Move\": ");  // Somebody still works on it
}

TEST_CASE("Names of actions, and controls that several of them have")
{
	const std::vector<ActionEntry> actions = {
		{ "Jump", "button", {}, { { { { "control", "Space" } }, 0.0f } } },
		{ "Fly", "axis", {}, { { { { "negative", "Q" }, { "positive", "Space" } }, 0.0f } } }
	};
	CHECK(CheckActionName(actions, 0, "Jump") == "");  // Its own
	CHECK(CheckActionName(actions, 1, "Jump") != "");
	CHECK(CheckActionName(actions, 1, "") != "");
	CHECK(FindControlUsers(actions).at("Space") == std::set<std::string>{ "Fly", "Jump" });
	CHECK(FindControlUsers(actions).at("Q").size() == 1);
}

TEST_CASE("Actions in the code of the game")
{
	ActionUses uses;
	FindActions(R"(	if (actions.IsPressed("Jump") || actions.IsHeld( "Jump" )) Move(actions.GetVector("Move"));)", { "src/Game.cpp", 5 }, uses);
	FindActions(R"(	Play("Jump"); actions.IsPressed(name); GetAxisName("Lift");)", { "src/Game.cpp", 6 }, uses);
	REQUIRE(uses.size() == 2);
	CHECK(uses.at("Jump").size() == 2);
	CHECK(uses.at("Jump")[0].Line.Line == 5);
	CHECK(uses.at("Move")[0].Type == ActionType::Vector);

	CHECK(FitsType(ActionType::Vector, "vector"));
	CHECK(FitsType(ActionType::Vector, "motion"));
	CHECK_FALSE(FitsType(ActionType::Axis, "vector"));
	CHECK_FALSE(FitsType(ActionType::Button, "wings"));
}

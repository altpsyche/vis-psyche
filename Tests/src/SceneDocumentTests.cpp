// Tests/src/SceneDocumentTests.cpp
// Chapter 67e: Scene Documents — a scene as text, and what the editor knows about it.
// Chapter 67f: Never Losing Work — the copy for a crash, and scene files that others change.

#include <doctest.h>

#include <Core/EditorCamera.h>
#include <Core/NamedFiles.h>
#include <Core/Recovery.h>
#include <Core/SceneDocument.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
using namespace VizEngine;
using Editor::SceneDocument;

// A project with one scene. The folder is deleted at the end of each test
struct DocumentFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheDocumentTests";
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	SceneDocument Document{ Runtime };

	DocumentFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "resources/shaders");
		fs::create_directories(Folder / "assets" / "old");
		std::ofstream(Folder / "Test.vizproject") << R"({ "name": "VizPsyche Tests", "assets": "assets" })";
		std::ofstream(Folder / "Test.paths.json") << R"({ "engine": "resources", "project": "Test.vizproject" })";
		REQUIRE(Paths::Init(Folder / "Test.paths.json") == "");

		Editor::MakeNewScene(TestScene);
		Document.MarkSaved();
	}
	~DocumentFixture()
	{
		Assets::Clear();
		fs::remove_all(Folder);
	}

	std::string Read(const std::string& path)
	{
		std::ifstream stream(Paths::Resolve(path));
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	// As another program does it. The time moves on, also if two writings are too close together (Chapter 67f)
	void Write(const std::string& path, const std::string& text)
	{
		const fs::path file = Paths::Resolve(path);
		const auto old = fs::last_write_time(file);
		std::ofstream(file, std::ios::binary) << text;
		fs::last_write_time(file, old + std::chrono::seconds(1));
	}
	// Two calls, because FileWatch waits until a file is quiet
	bool HasFileChanged()
	{
		const bool isEarly = Document.HasFileChanged();
		CHECK_FALSE(isEarly);
		return Document.HasFileChanged();
	}

	Transform& GetCamera() { return TestScene.GetRegistry().get<Transform>(TestScene.GetActiveCamera()); }
};

TEST_CASE_FIXTURE(DocumentFixture, "The text of a scene is what its file contains, and gives the same scene")
{
	const std::string text = WriteSceneText(TestScene);
	REQUIRE(SaveScene(Paths::Resolve("assets/a.scene"), TestScene));
	CHECK(Read("assets/a.scene") == text);

	Scene other;
	REQUIRE(ReadSceneText(text, "test", other));
	CHECK(WriteSceneText(other) == text);
	CHECK(other.GetRegistry().valid(other.GetActiveCamera()));

	// A bad text changes nothing
	CHECK_FALSE(ReadSceneText("{ \"Version\": 1", "test", other));
	CHECK_FALSE(ReadSceneText("", "test", other));
	CHECK(WriteSceneText(other) == text);
}

TEST_CASE_FIXTURE(DocumentFixture, "The runtime takes a text instead of a file, and the last request counts")
{
	Scene scene;
	scene.GetRegistry().emplace<Transform>(scene.Create("From a text"));
	const std::string text = WriteSceneText(scene);
	REQUIRE(Document.Save("assets/a.scene"));

	Runtime.RestoreScene(text, "");
	REQUIRE(Runtime.LoadWantedScene());
	CHECK(WriteSceneText(TestScene) == text);
	CHECK(Runtime.GetScenePath().empty());
	CHECK_FALSE(Runtime.LoadWantedScene());

	Runtime.RestoreScene(text, "assets/b.scene");
	Runtime.SwitchScene("assets/a.scene");
	REQUIRE(Runtime.LoadWantedScene());
	CHECK(WriteSceneText(TestScene) != text);
	CHECK(Runtime.GetScenePath() == "assets/a.scene");

	Runtime.SwitchScene("assets/a.scene");
	Runtime.RestoreScene(text, "assets/b.scene");
	REQUIRE(Runtime.LoadWantedScene());
	CHECK(WriteSceneText(TestScene) == text);
	CHECK(Runtime.GetScenePath() == "assets/b.scene");
}

TEST_CASE_FIXTURE(DocumentFixture, "A scene is changed as long as it is different from the saved one")
{
	Document.Compare();
	CHECK_FALSE(Document.IsChanged());
	CHECK(Document.GetName() == "New Scene");

	const glm::vec3 old = GetCamera().Position;
	GetCamera().Position.x += 1.0f;
	Document.Compare();
	CHECK(Document.IsChanged());

	GetCamera().Position = old;  // As if it had been undone
	Document.Compare();
	CHECK_FALSE(Document.IsChanged());

	const entt::entity entity = TestScene.Create("One more");
	Document.Compare();
	CHECK(Document.IsChanged());

	// What code makes is in no file
	TestScene.GetRegistry().emplace<Transient>(entity);
	Document.Compare();
	CHECK_FALSE(Document.IsChanged());
}

TEST_CASE_FIXTURE(DocumentFixture, "Saving gives the scene its path")
{
	GetCamera().Position.x += 1.0f;
	REQUIRE(Document.Save("assets/levels/first room.scene"));
	CHECK_FALSE(Document.IsChanged());
	CHECK(Runtime.GetScenePath() == "assets/levels/first room.scene");
	CHECK(Document.GetName() == "first room");
	CHECK(Read("assets/levels/first room.scene") == WriteSceneText(TestScene));

	// A folder cannot be written as a file
	fs::create_directories(Paths::Resolve("assets/bad.scene/x"));
	GetCamera().Position.x += 1.0f;
	CHECK_FALSE(Document.Save("assets/bad.scene"));
	CHECK(Runtime.GetScenePath() == "assets/levels/first room.scene");
	Document.Compare();
	CHECK(Document.IsChanged());
}

TEST_CASE_FIXTURE(DocumentFixture, "A scene with a missing prefab can be saved")
{
	const entt::entity lamp = TestScene.Create("Lamp");
	TestScene.GetRegistry().emplace<Transform>(lamp);
	REQUIRE(SaveAsPrefab(TestScene, lamp, "assets/lamp.prefab"));
	REQUIRE(Document.Save("assets/a.scene"));
	CHECK(Document.GetMissingPrefabs().empty());
	const std::string text = Read("assets/a.scene");

	fs::remove(Paths::Resolve("assets/lamp.prefab"));
	Assets::Clear();
	Runtime.SwitchScene("assets/a.scene");
	REQUIRE(Runtime.LoadWantedScene());
	Document.MarkSaved();
	CHECK(Document.GetMissingPrefabs() == std::set<std::string>{ "assets/lamp.prefab" });
	CHECK(Document.Save("assets/a.scene"));  // Chapter 69d
	CHECK(Read("assets/a.scene") == text);

	// Nobody has changed anything, so closing the scene needs no question
	Document.Compare();
	CHECK_FALSE(Document.IsChanged());
}

TEST_CASE_FIXTURE(DocumentFixture, "The lists contain all scenes and folders of the project")
{
	CHECK(Editor::ListScenes().empty());
	for (const char* path : { "assets/scenes/b.scene", "assets/a.scene", "assets/old/deep/c.scene" })
		REQUIRE(Document.Save(path));
	std::ofstream(Paths::Resolve("assets/notes.txt")) << "x";
	CHECK(Editor::ListScenes() == std::vector<std::string>{ "assets/a.scene", "assets/old/deep/c.scene", "assets/scenes/b.scene" });
	CHECK(Editor::ListFolders() == std::vector<std::string>{ "assets", "assets/old", "assets/old/deep", "assets/scenes" });

	fs::remove_all(Paths::Resolve("assets"));
	CHECK(Editor::ListScenes().empty());
	CHECK(Editor::ListFolders() == std::vector<std::string>{ "assets", "assets/scenes" });
}

TEST_CASE_FIXTURE(DocumentFixture, "The camera of the scene comes to the camera of the editor")
{
	const Editor::CameraPlace place{ glm::vec3(3.0f, 2.0f, -5.0f), 0.4f, 2.5f };
	const auto isThere = [&]
	{
		TestScene.UpdateWorldTransforms();
		const Camera camera = TestScene.GetCamera(TestScene.GetActiveCamera(), 1.0f);
		return glm::length(camera.GetPosition() - place.Position) < 0.001f
			&& camera.GetPitch() == doctest::Approx(place.Pitch) && camera.GetYaw() == doctest::Approx(place.Yaw);
	};
	CHECK(Editor::MoveSceneCamera(TestScene, place) == "");
	CHECK(isThere());

	// Below a parent that is somewhere else
	const entt::entity parent = TestScene.Create("Crane");
	TestScene.GetRegistry().emplace<Transform>(parent, glm::vec3(1.0f, 5.0f, 2.0f), glm::vec3(0.3f, 1.0f, 0.0f), glm::vec3(2.0f));
	REQUIRE(TestScene.SetParent(TestScene.GetActiveCamera(), parent, false));
	const glm::vec3 scale = GetCamera().Scale;
	CHECK_FALSE(isThere());
	CHECK(Editor::MoveSceneCamera(TestScene, place) == "");
	CHECK(isThere());
	CHECK(GetCamera().Scale == scale);

	// The same place again is no change
	Document.MarkSaved();
	CHECK(Editor::MoveSceneCamera(TestScene, place) == "");
	Document.Compare();
	CHECK_FALSE(Document.IsChanged());

	// The camera can be a part of a prefab copy (Chapter 69c)
	REQUIRE(SaveAsPrefab(TestScene, parent, "assets/crane.prefab"));
	Document.MarkSaved();
	CHECK(Document.GetPartChanges().empty());
	CHECK(Editor::MoveSceneCamera(TestScene, {}) == "");
	Document.Compare();
	CHECK(Document.IsChanged());
	REQUIRE(Document.GetPartChanges().size() == 1);
	CHECK(Document.GetPartChanges().begin()->first == TestScene.GetID(TestScene.GetActiveCamera()));

	TestScene.Clear();
	CHECK(Editor::MoveSceneCamera(TestScene, place) != "");
}

// ----- Chapter 67f -----

TEST_CASE_FIXTURE(DocumentFixture, "A scene that is in no file counts as changed until it is saved")
{
	REQUIRE(Document.Save("assets/a.scene"));
	Document.MarkUnsaved();
	CHECK(Document.IsChanged());
	Document.Compare();
	CHECK(Document.IsChanged());
	REQUIRE(Document.Save("assets/a.scene"));
	CHECK_FALSE(Document.IsChanged());
}

TEST_CASE_FIXTURE(DocumentFixture, "Only others change the scene file, and only with other contents")
{
	CHECK_FALSE(HasFileChanged());  // There is none
	REQUIRE(Document.Save("assets/a.scene"));
	CHECK_FALSE(HasFileChanged());
	const std::string text = Read("assets/a.scene");

	GetCamera().Position.x += 1.0f;
	REQUIRE(Document.Save("assets/a.scene"));  // Our own change
	CHECK_FALSE(HasFileChanged());

	Write("assets/a.scene", text);
	CHECK(HasFileChanged());
	CHECK_FALSE(HasFileChanged());  // Once
	Write("assets/a.scene", text);  // Written again, but the same
	CHECK_FALSE(HasFileChanged());

	// A change that comes together with a new build of the game. The scene is loaded again before anybody has asked
	Write("assets/a.scene", text + "\n");
	Document.MarkUnsaved();
	CHECK(HasFileChanged());

	// The old file does not matter any more
	REQUIRE(Document.Save("assets/b.scene"));
	Write("assets/a.scene", text);
	CHECK_FALSE(HasFileChanged());
	Write("assets/b.scene", text);
	CHECK(HasFileChanged());

	fs::remove(Paths::Resolve("assets/b.scene"));
	CHECK_FALSE(HasFileChanged());
}

TEST_CASE_FIXTURE(DocumentFixture, "The copy for a crash exists as long as something is not saved")
{
	const fs::path file = Folder / "user" / "recovery" / "test.json";
	Editor::Recovery recovery(file);
	CHECK_FALSE(recovery.Find());
	REQUIRE(Document.Save("assets/a.scene"));
	recovery.Update(0.0, Document);
	CHECK_FALSE(fs::exists(file));

	// The first change at once, the next one when the time is over
	const glm::vec3 old = GetCamera().Position;
	GetCamera().Position.x += 1.0f;
	Document.Compare();
	const std::string first = Document.GetText();
	recovery.Update(1.0, Document);
	GetCamera().Position.x += 1.0f;
	Document.Compare();
	recovery.Update(10.9, Document);

	Editor::Recovery next(file);  // Of the editor after the crash
	REQUIRE(next.Find());
	CHECK(next.GetPath() == "assets/a.scene");
	CHECK(next.GetText() == first);
	CHECK(next.GetAge() == "just now");
	recovery.Update(11.0, Document);
	REQUIRE(next.Find());
	CHECK(next.GetText() == Document.GetText());

	// It really brings the scene back
	Runtime.RestoreScene(next.GetText(), next.GetPath());
	REQUIRE(Runtime.LoadWantedScene());
	CHECK(WriteSceneText(TestScene) == next.GetText());
	CHECK(GetCamera().Position.x == old.x + 2.0f);

	SUBCASE("Undone")
	{
		GetCamera().Position = old;
		Document.Compare();
	}
	SUBCASE("Saved") { REQUIRE(Document.Save("assets/a.scene")); }
	SUBCASE("Switched off") { recovery.Options.Enabled = false; }
	recovery.Update(11.1, Document);
	CHECK_FALSE(fs::exists(file));
	CHECK_FALSE(next.Find());
}

TEST_CASE_FIXTURE(DocumentFixture, "The copy for a crash is careful")
{
	const fs::path file = Folder / "recovery.json";
	Editor::Recovery recovery(file);
	REQUIRE(Document.Save("assets/a.scene"));

	SUBCASE("A second editor does not delete the file of the first one")
	{
		std::ofstream(file) << "{}";
		recovery.Update(0.0, Document);
		CHECK(fs::exists(file));
	}
	SUBCASE("A broken file is no recovery")
	{
		std::ofstream(file) << R"({ "Recovery": { "Scene": "assets/a.scene", "Te)";
		CHECK_FALSE(recovery.Find());
		Document.MarkUnsaved();
		recovery.Write(Document);
		CHECK(Editor::Recovery(file).Find());
	}
	SUBCASE("The scene file can be newer")
	{
		Document.MarkUnsaved();
		recovery.Write(Document);
		fs::last_write_time(Paths::Resolve("assets/a.scene"), fs::last_write_time(file) - std::chrono::seconds(5));
		CHECK_FALSE(recovery.IsSceneNewer());
		fs::last_write_time(Paths::Resolve("assets/a.scene"), fs::last_write_time(file) + std::chrono::seconds(5));
		CHECK(recovery.IsSceneNewer());
	}
	SUBCASE("A scene with a missing prefab is complete too")
	{
		Document.MarkUnsaved();
		recovery.Write(Document);
		const std::string good = Document.GetText();
		const entt::entity lamp = TestScene.Create("Lamp");
		TestScene.GetRegistry().emplace<Transform>(lamp);
		REQUIRE(SaveAsPrefab(TestScene, lamp, "assets/lamp.prefab"));
		fs::remove(Paths::Resolve("assets/lamp.prefab"));
		const std::string text = WriteSceneText(TestScene);
		Assets::Clear();
		REQUIRE(ReadSceneText(text, "test", TestScene));
		Document.Compare();
		REQUIRE_FALSE(Document.GetMissingPrefabs().empty());
		recovery.Write(Document);
		Editor::Recovery next(file);
		REQUIRE(next.Find());
		CHECK(next.GetText() != good);  // Chapter 69d
		CHECK(next.GetText() == text);
	}
	SUBCASE("Without a folder for the user, nothing happens")
	{
		Editor::Recovery none{ fs::path() };
		CHECK_FALSE(none.Find());
		Document.MarkUnsaved();
		none.Update(0.0, Document);
		none.Clear();
	}
}

TEST_CASE("The age of a copy, in words")
{
	CHECK(Editor::WriteAge(-5) == "just now");  // Somebody has changed the clock
	CHECK(Editor::WriteAge(59) == "just now");
	CHECK(Editor::WriteAge(60) == "1 minute ago");
	CHECK(Editor::WriteAge(3599) == "59 minutes ago");
	CHECK(Editor::WriteAge(7200) == "2 hours ago");
	CHECK(Editor::WriteAge(200000) == "2 days ago");
}

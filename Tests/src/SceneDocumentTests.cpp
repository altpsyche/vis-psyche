// Tests/src/SceneDocumentTests.cpp
// Chapter 67e: Scene Documents — a scene as text, and what the editor knows about it.

#include <doctest.h>

#include <Core/EditorCamera.h>
#include <Core/NamedFiles.h>
#include <Core/SceneDocument.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <algorithm>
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

TEST_CASE_FIXTURE(DocumentFixture, "A scene with a missing prefab says why it cannot be saved")
{
	const entt::entity lamp = TestScene.Create("Lamp");
	TestScene.GetRegistry().emplace<Transform>(lamp);
	REQUIRE(SaveAsPrefab(TestScene, lamp, "assets/lamp.prefab"));
	REQUIRE(Document.Save("assets/a.scene"));
	CHECK(Document.GetFault().empty());
	const std::string text = Read("assets/a.scene");

	fs::remove(Paths::Resolve("assets/lamp.prefab"));
	Assets::Clear();
	Runtime.SwitchScene("assets/a.scene");
	REQUIRE(Runtime.LoadWantedScene());
	Document.MarkSaved();
	CHECK(Document.GetFault().starts_with("assets/lamp.prefab is missing"));
	CHECK_FALSE(Document.Save("assets/a.scene"));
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

	// A part of a prefab copy would not be saved
	REQUIRE(SaveAsPrefab(TestScene, parent, "assets/crane.prefab"));
	Document.MarkSaved();
	CHECK(Editor::MoveSceneCamera(TestScene, {}) != "");
	CHECK(isThere());

	TestScene.Clear();
	CHECK(Editor::MoveSceneCamera(TestScene, place) != "");
}

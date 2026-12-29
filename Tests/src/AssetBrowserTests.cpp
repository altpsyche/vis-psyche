// Tests/src/AssetBrowserTests.cpp
// Chapter 72: Asset Browser — the list of files, the way through the folders, and an object that somebody drags.

#include <doctest.h>

#include <Core/AssetList.h>
#include <Core/AssetPlacing.h>
#include <Core/BrowserPlaces.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

static std::vector<std::string> GetIDs(const std::vector<AssetItem>& items)
{
	std::vector<std::string> ids;
	for (const AssetItem& item : items)
		ids.push_back(item.ID);
	return ids;
}
using Texts = std::vector<std::string>;

TEST_CASE("The text of an ID says what it is and where")
{
	CHECK(GetAssetKind("assets/a.scene") == AssetKind::Scene);
	CHECK(GetAssetKind("assets/a.gltf") == AssetKind::Model);
	CHECK(GetAssetKind("assets/a.glb#mesh/2/1") == AssetKind::Mesh);
	CHECK(GetAssetKind("assets/a.glb#material/0") == AssetKind::Material);
	CHECK(GetAssetKind("assets/a.glb#texture/0") == AssetKind::Texture);
	CHECK(GetAssetKind("builtin/cube") == AssetKind::Mesh);
	CHECK(GetAssetKind("assets/C#/notes.txt") == AssetKind::Other);

	CHECK(GetFile("assets/C#/a.glb#mesh/0") == "assets/C#/a.glb");
	CHECK(GetFolder("assets/models/a.glb#mesh/0") == "assets/models");
	CHECK(GetFolder("assets") == "");
}

struct BrowserFixture
{
	ProjectFiles Files{ { "assets/a.scene", "assets/notes.txt", "assets/wood/Brick Wall.material", "assets/wood/brick.png", "assets/wood/old/brick.hdr" },
		{ "assets", "assets/wood", "assets/wood/old" } };
	AssetQuery Query;

	Texts List() const { return GetIDs(ListItems(Files, Query)); }
};

TEST_CASE_FIXTURE(BrowserFixture, "A folder shows what is directly in it, folders first")
{
	CHECK(List() == Texts{ "assets/wood", "assets/a.scene" });
	Query.ShowOthers = true;
	CHECK(List() == Texts{ "assets/wood", "assets/a.scene", "assets/notes.txt" });
	Query.Folder = "assets/wood";
	CHECK(List() == Texts{ "assets/wood/old", "assets/wood/Brick Wall.material", "assets/wood/brick.png" });
	Query.Kinds = { AssetKind::Texture };
	CHECK(List() == Texts{ "assets/wood/brick.png" });
}

TEST_CASE_FIXTURE(BrowserFixture, "A search looks for words in the names, in all folders")
{
	Query.Search = "BRICK";
	CHECK(List() == Texts{ "assets/wood/Brick Wall.material", "assets/wood/brick.png", "assets/wood/old/brick.hdr" });
	Query.Search = "wall bri";
	CHECK(List() == Texts{ "assets/wood/Brick Wall.material" });
	Query.Search = "brick";
	Query.Kinds = { AssetKind::Sky, AssetKind::Texture };
	CHECK(List() == Texts{ "assets/wood/brick.png", "assets/wood/old/brick.hdr" });
	Query.Search = "  ";  // As good as nothing
	CHECK(List().empty());
}

TEST_CASE_FIXTURE(BrowserFixture, "The tree has each folder once")
{
	Files.Folders = { "assets", "assets/a", "assets/a-b", "assets/a/c" };  // A - comes before a /
	auto folders = GetSubfolders(Files);
	CHECK(folders["assets"] == Texts{ "assets/a", "assets/a-b" });
	CHECK(folders["assets/a"] == Texts{ "assets/a/c" });
}

struct ProjectFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheBrowserTests";
	ProjectFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "assets/models");
		fs::create_directories(Folder / "resources/shaders");
		std::ofstream(Folder / "Game.vizproject") << R"({ "name": "VizPsyche Tests", "assets": "assets" })";
		std::ofstream(Folder / "paths.json") << R"({ "engine": "resources", "project": "Game.vizproject" })";
		REQUIRE(Paths::Init(Folder / "paths.json").empty());
	}
	~ProjectFixture()
	{
		Assets::Clear();
		fs::remove_all(Folder);
	}
	void Write(const std::string& path) { std::ofstream(Paths::Resolve(path)) << "x"; }
};

TEST_CASE_FIXTURE(ProjectFixture, "A new file appears by itself")
{
	Write("assets/models/a.glb");
	CHECK(ListProject() == ProjectFiles{ { "assets/models/a.glb" }, { "assets", "assets/models" } });

	ProjectWatch watch;
	const auto waitForNews = [&](double time)
	{
		for (int i = 0; i < 2000; i++)
		{
			if (watch.Update(time)) return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		return false;
	};
	CHECK(waitForNews(1.0));
	CHECK(watch.Get().Files == Texts{ "assets/models/a.glb" });
	Write("assets/models/b.glb");
	CHECK_FALSE(watch.Update(1.5));  // Not all the time
	CHECK(waitForNews(3.0));
	CHECK(watch.Get().Files.size() == 2);
}

TEST_CASE_FIXTURE(ProjectFixture, "The way goes back and forward, and a new step ends the old way")
{
	BrowserPlaces places(Folder / "places.json");
	places.Load();
	CHECK(places.GetFolder() == "assets");
	places.Go("assets/a");
	places.Go("assets/a");  // No second step
	places.Go("assets/b");
	places.GoStep(-1);
	CHECK(places.GetFolder() == "assets/a");
	CHECK(places.CanGo(1));
	places.GoStep(-1);
	CHECK_FALSE(places.CanGo(-1));
	places.GoStep(-1);
	CHECK(places.GetFolder() == "assets");
	places.Go("assets/c");
	CHECK_FALSE(places.CanGo(1));
	places.SwitchFavorite("assets/c");
	places.SwitchFavorite("assets/b");
	places.SwitchFavorite("assets/c");

	BrowserPlaces next(Folder / "places.json");
	next.Load();
	CHECK(next.GetFolder() == "assets/c");
	CHECK(next.GetFavorites() == Texts{ "assets/b" });
	next.Check({ {}, { "assets", "assets/b" } });  // Somebody has deleted it
	CHECK(next.GetFolder() == "assets");
}

struct DragFixture : ProjectFixture
{
	Scene TestScene;
	EditingOptions Options;
	GizmoOptions Handles;
	entt::sparse_set Hidden;
	DraggedObject Object;
	const Ray Down{ { 1.2f, 5.0f, 2.0f }, { 0.0f, -1.0f, 0.0f } };

	DragFixture()
	{
		Scene model;
		const entt::entity root = model.Create("Lamp");
		model.GetRegistry().emplace<Transform>(root);
		REQUIRE(SaveAsPrefab(model, root, "assets/lamp.prefab"));
	}
	~DragFixture() { TestScene.Clear(); }

	std::string Move(const Ray& ray, bool useSteps = false) { return Object.Move(TestScene, "assets/lamp.prefab", ray, 0.5f, Hidden, Handles, useSteps, Options); }
	entt::entity Get() { return TestScene.GetRoots().empty() ? entt::entity(entt::null) : TestScene.GetRoots().back(); }
	glm::vec3 GetPlace() { return TestScene.GetRegistry().get<Transform>(Get()).Position; }
};

TEST_CASE_FIXTURE(DragFixture, "A dragged object is in the scene, but in no file")
{
	const std::string before = WriteSceneText(TestScene);
	CHECK(Move(Down).empty());
	REQUIRE(TestScene.GetRoots().size() == 1);
	CHECK(GetPlace() == glm::vec3(1.2f, 0.5f, 2.0f));  // Nothing is there, so it stands on the grid
	CHECK(WriteSceneText(TestScene) == before);

	Move(Down, true);
	CHECK(GetPlace() == glm::vec3(1.0f, 0.5f, 2.0f));
	CHECK(TestScene.GetRoots().size() == 1);
	Move({ { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } });  // Up to the sky
	CHECK(GetPlace().y == doctest::Approx(1.0f + Options.Distance));

	const EditResult result = Object.Drop(TestScene);
	REQUIRE(result.Entities.size() == 1);
	CHECK(result.Entities.front() == Get());
	CHECK(WriteSceneText(TestScene) != before);
	Object.Remove(TestScene);  // Not ours any more
	CHECK(TestScene.GetRoots().size() == 1);
}

TEST_CASE_FIXTURE(DragFixture, "The object comes again in another scene, and a broken file is a fault")
{
	Move(Down);
	TestScene.Clear();
	CHECK(Move(Down).empty());
	CHECK(TestScene.GetRoots().size() == 1);

	const std::string fault = Object.Move(TestScene, "assets/none.prefab", Down, 0.0f, Hidden, Handles, false, Options);
	CHECK_FALSE(fault.empty());
	CHECK(Object.Move(TestScene, "assets/none.prefab", Down, 0.0f, Hidden, Handles, false, Options) == fault);
	const EditResult result = Object.Drop(TestScene);
	CHECK(result.Entities.empty());
	CHECK(result.Fault == fault);
}

TEST_CASE_FIXTURE(DragFixture, "A photo does not become the sky of a scene that computes its own")
{
	CHECK(UseSky(TestScene, "").empty());  // Makes the entity that a sky needs
	auto& registry = TestScene.GetRegistry();
	REQUIRE(registry.view<Environment>().size() == 1);
	CHECK(UseSky(TestScene, "").empty());
	CHECK(registry.view<Environment>().size() == 1);
	registry.emplace<Atmosphere>(registry.view<Environment>().front());
	CHECK_FALSE(UseSky(TestScene, "assets/a.hdr").empty());
}

TEST_CASE_FIXTURE(DragFixture, "A photo goes to the sky that is switched on")
{
	auto& registry = TestScene.GetRegistry();
	const entt::entity used = TestScene.Create("Used");
	registry.emplace<Environment>(used);
	const entt::entity off = TestScene.Create("Off");
	registry.emplace<Environment>(off).IBLIntensity = 0.5f;
	registry.emplace<Atmosphere>(off);
	registry.emplace<Inactive>(off);

	CHECK(UseSky(TestScene, "").empty());
	CHECK(registry.view<Environment>().size() == 2);

	// Without one, the scene gets a new sky
	registry.emplace<Inactive>(used);
	CHECK(UseSky(TestScene, "").empty());
	CHECK(registry.view<Environment>().size() == 3);
}

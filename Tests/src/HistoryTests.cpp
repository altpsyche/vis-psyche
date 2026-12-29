// Tests/src/HistoryTests.cpp
// Chapter 70e: Undo System — each kind of action back and forward, and what other programs do in between.
// Meshes and textures need OpenGL, so there are none here.

#include <doctest.h>

#include <Core/History.h>
#include <Core/SceneDocument.h>
#include <Core/SceneEditing.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Material.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

// A bench, a lamp with a bulb, and two copies of a prefab with a material inside. A box has a material file
struct HistoryFixture
{
	static constexpr const char* Brick = "assets/brick.material";
	static constexpr const char* Post = "assets/post.prefab";

	fs::path Folder = fs::temp_directory_path() / "VizPsycheHistoryTests";
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	entt::registry& Registry = TestScene.GetRegistry();
	SceneDocument Document{ Runtime };
	Selection Selected;
	Editor::History History{ Runtime };

	HistoryFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "resources/shaders");
		fs::create_directories(Folder / "assets");
		std::ofstream(Folder / "Test.vizproject") << R"({ "name": "VizPsyche Tests", "assets": "assets" })";
		std::ofstream(Folder / "Test.paths.json") << R"({ "engine": "resources", "project": "Test.vizproject" })";
		REQUIRE(Paths::Init(Folder / "Test.paths.json") == "");
		std::ofstream(Folder / Brick) << R"({ "roughness": 0.75 })";

		Add("Bench");
		const entt::entity lamp = Add("Lamp");
		const entt::entity bulb = Add("Bulb", lamp);
		Registry.emplace<PointLight>(bulb).Range = 8.0f;
		Registry.emplace<MeshRenderer>(Add("Box")).Surface = Assets::GetMaterial(Brick);
		Registry.emplace<MeshRenderer>(Add("Own")).Surface = MakeMaterial("Mine");
		const entt::entity post = Add("Post");
		Registry.emplace<MeshRenderer>(Add("Sign", post)).Surface = MakeMaterial("Tin");
		REQUIRE(SaveAsPrefab(TestScene, post, Post));
		Registry.get<Name>(AddPrefab(TestScene, Post)).Value = "Post 2";
		REQUIRE(Document.Save("assets/a.scene"));
		History.Clear(GetText());
	}
	~HistoryFixture()
	{
		Registry.clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}

	static std::shared_ptr<Material> MakeMaterial(const std::string& name)
	{
		auto material = std::make_shared<Material>(glm::vec4(1.0f), 0.0f, 0.5f);
		material->Name = name;
		return material;
	}
	entt::entity Add(const std::string& name, entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		if (parent != entt::null) TestScene.SetParent(entity, parent, false);
		return entity;
	}
	entt::entity Get(const std::string& name)
	{
		for (const auto [entity, each] : Registry.view<Name>().each())
			if (each.Value == name) return entity;
		FAIL("No entity " << name);
		return entt::null;
	}
	Material& GetMaterial(const std::string& name) { return *Registry.get<MeshRenderer>(Get(name)).Surface; }
	std::string GetText() { return WriteSceneText(TestScene); }

	// Everything that a step can change
	struct State
	{
		std::string Scene;
		std::map<std::string, std::string> Materials;
		std::string File;
		bool operator==(const State&) const = default;
	};
	State GetState() { return { GetText(), { { Brick, Assets::GetMaterialTexts()[Brick] }, { Post, Assets::GetMaterialTexts()[Post] } }, ReadPrefabFile(Post) }; }

	bool Do(const std::function<void()>& action)
	{
		action();
		UpdatePrefabs(TestScene);
		return History.Look(GetText(), Selected, true);
	}
	// What the engine and SceneFiles do
	void Go(size_t count)
	{
		History.GoTo(count);
		if (!Runtime.LoadWantedScene()) return;
		Document.Compare();
		History.OnSceneRestored(Document.GetText(), Selected);
		Assets::RemoveUnused();
	}
	const std::string& GetLast() { return History.GetSteps().back().Name; }
};

TEST_CASE("A step stores only the part of the text that is different")
{
	const auto check = [](const std::string& before, const std::string& after, size_t begin, const std::string& old, const std::string& now)
	{
		const TextChange change = FindChange(before, after);
		CHECK(change.Begin == begin);
		CHECK(change.Before == old);
		CHECK(change.After == now);
	};
	check("Range: 8", "Range: 12", 7, "8", "12");
	check("aaa", "aaaa", 3, "", "a");  // The two ends must not overlap
	check("abab", "ab", 2, "ab", "");
	check("same", "same", 4, "", "");
	check("", "new", 0, "", "new");
}

TEST_CASE_FIXTURE(HistoryFixture, "Every kind of action has a name, and goes back and forward")
{
	const EditingOptions options;
	const std::vector<std::pair<std::string, std::function<void()>>> actions = {
		{ "Range of Bulb", [&] { Registry.get<PointLight>(Get("Bulb")).Range = 12.0f; } },
		{ "Point Light of Bulb", [&] { auto& light = Registry.get<PointLight>(Get("Bulb")); light.Range = 5.0f; light.Diffuse = glm::vec3(2.0f); } },
		{ "Moved Bench", [&] { Registry.get<Transform>(Get("Bench")).Position.x = 3.0f; } },
		{ "Rotated Bench", [&] { Registry.get<Transform>(Get("Bench")).Rotation.y = 0.5f; } },
		{ "Scaled 2 entities", [&] { for (const char* name : { "Bench", "Lamp" }) Registry.get<Transform>(Get(name)).Scale.x = 2.0f; } },
		{ "Renamed Seat", [&] { RenameEntity(TestScene, Get("Bench"), "Seat"); } },
		{ "Switched off Lamp", [&] { Registry.emplace<Disabled>(Get("Lamp")); } },
		{ "Switched on Lamp", [&] { Registry.remove<Disabled>(Get("Lamp")); } },
		{ "Added Point Light to Seat", [&] { Registry.emplace<PointLight>(Get("Seat")); } },
		{ "Removed Point Light from Seat", [&] { Registry.remove<PointLight>(Get("Seat")); } },
		{ "Moved Seat in the tree", [&] { MoveEntities(TestScene, { Get("Seat") }, Get("Lamp"), entt::null, true); } },
		{ "Moved Lamp in the tree", [&] { MoveEntities(TestScene, { Get("Lamp") }, entt::null, entt::null, true); } },
		{ "Created Lamp 2", [&] { DuplicateEntities(TestScene, { Get("Lamp") }, options); } },
		{ "Created 2 entities", [&] { DuplicateEntities(TestScene, { Get("Lamp"), Get("Box") }, options); } },
		{ "Created Group", [&] { GroupEntities(TestScene, { Get("Lamp"), Get("Box") }, options); } },
		{ "Deleted Lamp 2", [&] { DeleteEntities(TestScene, { Get("Lamp 2") }); } },
		{ "Roughness of brick", [&] { GetMaterial("Box").Roughness = 0.1f; } },
		{ "AO of 2 materials", [&] { GetMaterial("Box").AO = GetMaterial("Sign").AO = 0.5f; } },
		{ "Metallic of Mine", [&] { GetMaterial("Own").Metallic = 1.0f; } },
		{ "Base Color of Tin", [&] { GetMaterial("Sign").BaseColor.r = 0.2f; } },
		{ "Deleted Sign", [&] { DeleteEntities(TestScene, { TestScene.GetChildren(Get("Post")).front() }); } },
		{ "Created Sign", [&] { RevertPrefab(TestScene, Get("Post")); } },
		{ "Moved Sign", [&] { Registry.get<Transform>(TestScene.GetChildren(Get("Post")).front()).Position.y = 4.0f; } },
		{ "Unpacked Post 2", [&] { UnpackPrefab(TestScene, Get("Post 2")); } },
		{ "Applied to post.prefab", [&] { History.WillWrite(Post); ApplyToPrefab(TestScene, Get("Post")); } },
	};

	std::vector<State> states = { GetState() };
	for (const auto& [name, action] : actions)
	{
		CAPTURE(name);
		CHECK(Do(action));
		CHECK(GetLast() == name);
		states.push_back(GetState());
	}
	REQUIRE(History.GetSteps().size() == actions.size());

	// One by one, and then in one jump
	for (size_t i = actions.size(); i > 0; i--)
	{
		CAPTURE(actions[i - 1].first);
		Go(i - 1);
		CHECK(GetState() == states[i - 1]);
	}
	CHECK_FALSE((Document.Compare(), Document.IsChanged()));  // The star is gone
	for (size_t i = 1; i <= actions.size(); i++)
	{
		CAPTURE(actions[i - 1].first);
		Go(i);
		CHECK(GetState() == states[i]);
	}
	Go(0);
	CHECK(GetState() == states.front());
	Go(actions.size());
	CHECK(GetState() == states.back());
	CHECK(History.GetBytes() < 100000);
}

TEST_CASE_FIXTURE(HistoryFixture, "The scene and the selection are what they were, whatever way leads there")
{
	std::mt19937 random(70);
	const auto pick = [&](size_t count) { return std::uniform_int_distribution<size_t>(0, count - 1)(random); };
	std::vector<State> states = { GetState() };
	size_t done = 0, longest = 0;
	for (int i = 0; i < 300; i++)
	{
		CAPTURE(i);
		std::vector<entt::entity> entities;
		for (entt::entity root : TestScene.GetRoots()) entities.push_back(root);
		const entt::entity entity = entities[pick(entities.size())];
		Selected.Clear();
		Selected.Add(TestScene.GetID(entity));
		History.Look(GetText(), Selected, false);  // The click that selects it
		const size_t kind = pick(7);
		const float number = static_cast<float>(i) + 1.0f;
		const bool isNew = kind < 6 && Do([&]
		{
			if (kind == 0) DuplicateEntities(TestScene, { entity }, {});
			else if (kind == 1 && entities.size() > 3) DeleteEntities(TestScene, { entity });
			else if (kind == 2) Registry.get<Transform>(entity).Position.x = number;
			else if (kind == 3) Assets::GetMaterial(Brick)->Roughness = 1.0f / number;
			else if (kind == 4 && entity != entities.front()) MoveEntities(TestScene, { entity }, entt::null, entities.front(), true);
			else if (kind == 5) Registry.get<Name>(entity).Value = "Name " + std::to_string(i);
		});
		if (isNew)
		{
			states.resize(++done);
			states.push_back(GetState());
		}
		else if (kind >= 6)
		{
			done = pick(states.size());
			Go(done);
		}
		longest = std::max(longest, states.size());
		REQUIRE(History.GetDone() == done);
		REQUIRE(History.GetSteps().size() == states.size() - 1);
		REQUIRE(GetState().Scene == states[done].Scene);
	}
	CHECK(longest > 8);
}

TEST_CASE_FIXTURE(HistoryFixture, "Each step brings its selection back")
{
	const UUID bench = TestScene.GetID(Get("Bench")), lamp = TestScene.GetID(Get("Lamp"));
	Selected.Add(bench);
	CHECK_FALSE(Do([] {}));  // Selecting is no step
	Do([&]
	{
		DeleteEntities(TestScene, { Get("Bench") });
		Selected.Clear();
		Selected.Add(lamp);
	});
	Go(0);
	CHECK(Selected.Contains(bench));
	CHECK_FALSE(Selected.Contains(lamp));
	Go(1);
	CHECK(Selected.Contains(lamp));
	CHECK(Selected.GetCount() == 1);
}

TEST_CASE_FIXTURE(HistoryFixture, "A change without an action belongs to the last step")
{
	const auto move = [&](float x) { Registry.get<Transform>(Get("Bench")).Position.x = x; };
	const std::string first = GetText();
	Do([&] { move(1.0f); });
	move(2.0f);
	CHECK_FALSE(History.Look(GetText(), Selected, false));
	CHECK(History.GetSteps().size() == 1);
	const std::string last = GetText();
	Go(0);
	CHECK(GetText() == first);

	// There is no such step after going back. Then it comes with the next one
	move(5.0f);
	CHECK_FALSE(History.Look(GetText(), Selected, false));
	Go(1);
	CHECK(GetText() == last);
}

TEST_CASE_FIXTURE(HistoryFixture, "A new action replaces what was undone, and the oldest steps are forgotten")
{
	History.Options.MaxSteps = 3;
	std::vector<std::string> texts = { GetText() };
	for (int i = 1; i <= 5; i++)
	{
		Do([&] { Registry.get<Transform>(Get("Bench")).Position.x = static_cast<float>(i); });
		texts.push_back(GetText());
	}
	CHECK(History.GetSteps().size() == 3);
	Go(0);
	CHECK(GetText() == texts[2]);
	Go(1);
	Do([&] { RenameEntity(TestScene, Get("Bench"), "Seat"); });
	CHECK(History.GetSteps().size() == 2);
	CHECK(History.GetDone() == 2);
	Go(1);
	CHECK(GetText() == texts[3]);
}

TEST_CASE_FIXTURE(HistoryFixture, "Saving is no step, and going back does not touch what is saved")
{
	Do([&] { GetMaterial("Box").Roughness = 0.1f; });
	Do([&] { GetMaterial("Sign").Roughness = 0.2f; });
	REQUIRE(Document.Save("assets/a.scene"));
	CHECK_FALSE(Do([] {}));
	const std::string file = ReadPrefabFile(Brick);  // It reads any text
	Go(0);
	CHECK(GetMaterial("Box").Roughness == doctest::Approx(0.75f));
	CHECK(GetMaterial("Sign").Roughness == doctest::Approx(0.5f));
	CHECK(ReadPrefabFile(Brick) == file);
	CHECK(Document.IsChanged());
	Go(2);
	CHECK_FALSE(Document.IsChanged());
}

TEST_CASE_FIXTURE(HistoryFixture, "A prefab file goes back, but materials and other programs keep what is theirs")
{
	const auto getSign = [&] { return TestScene.GetChildren(Get("Post 2")).front(); };
	const auto apply = [&]
	{
		Registry.get<Transform>(TestScene.GetChildren(Get("Post")).front()).Position.y = 4.0f;
		History.WillWrite(Post);
		REQUIRE(ApplyToPrefab(TestScene, Get("Post")));
	};
	const std::string old = ReadPrefabFile(Post);
	REQUIRE(Do(apply));
	const std::string applied = ReadPrefabFile(Post);
	CHECK(old != applied);
	CHECK(Registry.get<Transform>(getSign()).Position.y == doctest::Approx(4.0f));

	SUBCASE("Back and forward")
	{
		Go(0);
		CHECK(ReadPrefabFile(Post) == old);
		CHECK(Registry.get<Transform>(getSign()).Position.y == doctest::Approx(0.0f));
		Go(1);
		CHECK(ReadPrefabFile(Post) == applied);
		CHECK(Registry.get<Transform>(getSign()).Position.y == doctest::Approx(4.0f));
	}
	SUBCASE("A value of a material that was saved later is still there")
	{
		GetMaterial("Sign").Roughness = 0.2f;
		History.Look(GetText(), Selected, false);
		REQUIRE(Document.Save("assets/a.scene"));
		Go(0);
		CHECK(Registry.get<Transform>(getSign()).Position.y == doctest::Approx(0.0f));
		CHECK(GetMaterial("Sign").Roughness == doctest::Approx(0.2f));
		CHECK(ReadPrefabFile(Post).find("0.2") != std::string::npos);
	}
	SUBCASE("One that is not saved too")
	{
		GetMaterial("Sign").Roughness = 0.2f;
		History.Look(GetText(), Selected, false);
		Go(0);
		CHECK(GetMaterial("Sign").Roughness == doctest::Approx(0.2f));
		CHECK(Assets::GetChangedMaterials() == std::vector<std::string>{ Post });
	}
	SUBCASE("Not if somebody else has written the file")
	{
		std::string other = applied;
		other.replace(other.find("\"Sign\""), 6, "\"Flag\"");
		std::ofstream(Paths::Resolve(Post), std::ios::binary) << other;
		Go(0);
		CHECK(ReadPrefabFile(Post) == other);
	}
}

TEST_CASE_FIXTURE(HistoryFixture, "A new material in a prefab file goes away with its entity")
{
	const std::string old = ReadPrefabFile(Post);
	Do([&]
	{
		const entt::entity flag = Add("Flag", Get("Post"));
		Registry.emplace<MeshRenderer>(flag).Surface = MakeMaterial("Cloth");
		History.WillWrite(Post);
		REQUIRE(AddToPrefab(TestScene, flag));
	});
	const State added = GetState();
	CHECK(added.File.find("Cloth") != std::string::npos);
	Go(0);
	CHECK(ReadPrefabFile(Post) == old);
	Go(1);
	CHECK(GetState() == added);
}

TEST_CASE_FIXTURE(HistoryFixture, "Going back before Save as Prefab deletes the file, unless it has changed")
{
	static constexpr const char* path = "assets/own.prefab";
	const std::string first = GetText();
	Do([&] { History.WillWrite(path); REQUIRE(SaveAsPrefab(TestScene, Get("Own"), path)); });
	CHECK(GetLast() == "Saved own.prefab");
	const std::string text = GetText(), file = ReadPrefabFile(path);

	Go(0);
	CHECK(GetText() == first);
	CHECK_FALSE(fs::exists(Paths::Resolve(path)));
	Go(1);
	CHECK(GetText() == text);
	CHECK(ReadPrefabFile(path) == file);
	CHECK(IsPrefabComplete(TestScene, Get("Own")));

	std::string other = file;
	other.replace(other.find("\"Own\""), 5, "\"New\"");
	std::ofstream(Paths::Resolve(path), std::ios::binary) << other;
	Go(0);
	CHECK(GetText() == first);
	CHECK(ReadPrefabFile(path) == other);
}

TEST_CASE_FIXTURE(HistoryFixture, "The history goes on after a new build of the game that writes other texts")
{
	const auto move = [&](float x) { Registry.get<Transform>(Get("Bench")).Position.x = x; };
	Do([&] { move(1.0f); });

	// As if each lamp had a new field now
	Registry.emplace<PointLight>(Get("Lamp"));
	History.OnSceneRestored(GetText(), Selected);
	CHECK_FALSE(Do([] {}));
	CHECK(History.GetSteps().size() == 1);
	Do([&] { move(2.0f); });
	CHECK(GetLast() == "Moved Bench");
	const std::string last = GetText();

	Go(1);
	CHECK(Registry.get<Transform>(Get("Bench")).Position.x == doctest::Approx(1.0f));
	Go(0);
	CHECK(Registry.get<Transform>(Get("Bench")).Position.x == doctest::Approx(0.0f));
	Go(2);
	CHECK(GetText() == last);
}

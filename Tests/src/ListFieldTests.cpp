// Tests/src/ListFieldTests.cpp
// Chapter 70d: Lists and Prefab References — what works for one value has to work for each element of a list.

#include <doctest.h>

#include <Core/ComponentEditing.h>
#include <Core/FieldEditing.h>
#include <Core/MaterialEditing.h>
#include <Core/SceneEditing.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentFile.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Light.h>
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
using namespace Editor;

struct ListHolder
{
	std::vector<float> Numbers;
	std::vector<int> Kinds;
	std::vector<std::string> Words;
	std::vector<glm::vec3> Angles;
	std::vector<entt::entity> Targets;
	std::vector<std::shared_ptr<Material>> Surfaces;
	std::vector<std::shared_ptr<const Prefab>> Cars;
	std::shared_ptr<const Prefab> Car;
	SceneLink Next;
};

struct ListFixture
{
	static constexpr const char* Lamp = "assets/lamp.prefab";
	static constexpr const char* Desk = "assets/desk.prefab";
	static constexpr const char* File = "assets/test.scene";
	static constexpr entt::entity Nobody = entt::null;

	fs::path Folder = fs::temp_directory_path() / "VizPsycheListFieldTests";
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();

	ListFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<ListHolder>("ListHolder")
				.Field("Numbers", &ListHolder::Numbers)
				.Choice("Kinds", &ListHolder::Kinds, { "Car", "Bus" })
				.Field("Words", &ListHolder::Words)
				.Degrees("Angles", &ListHolder::Angles)
				.Field("Targets", &ListHolder::Targets)
				.Field("Surfaces", &ListHolder::Surfaces)
				.Field("Cars", &ListHolder::Cars)
				.Field("Car", &ListHolder::Car)
				.Field("Next", &ListHolder::Next);
			return true;
		}();
		(void)s_Once;
		fs::remove_all(Folder);
		fs::create_directories(Folder / "resources/shaders");
		fs::create_directories(Folder / "assets");
		std::ofstream(Folder / "Test.vizproject") << R"({ "name": "VizPsyche Tests", "assets": "assets" })";
		std::ofstream(Folder / "Test.paths.json") << R"({ "engine": "resources", "project": "Test.vizproject" })";
		REQUIRE(Paths::Init(Folder / "Test.paths.json") == "");
	}
	~ListFixture()
	{
		Registry.clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}

	entt::entity Add(const std::string& name, entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		if (parent != Nobody) TestScene.SetParent(entity, parent);
		return entity;
	}
	entt::entity FindByName(const std::string& name, entt::entity parent = entt::null)
	{
		for (const auto [entity, each] : Registry.view<Name>().each())
			if (each.Value == name && (parent == Nobody || TestScene.GetParent(entity) == parent)) return entity;
		FAIL("No entity " << name);
		return entt::null;
	}
	ListHolder& Get(entt::entity entity) { return Registry.get<ListHolder>(entity); }

	static std::string Read(const std::string& path)
	{
		std::ifstream stream(Paths::Resolve(path));
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	void SaveAndLoad()
	{
		REQUIRE(SaveScene(Paths::Resolve(File), TestScene));
		REQUIRE(LoadScene(Paths::Resolve(File), TestScene));
	}

	// A prefab with a child, and a holder at the root that points to both and to nobody
	void WriteLamp()
	{
		const entt::entity root = Add("Lamp"), bulb = Add("Bulb", root);
		Registry.emplace<PointLight>(bulb);
		Registry.emplace<ListHolder>(root).Targets = { root, Nobody, bulb };
		Get(root).Numbers = { 1.0f, 2.0f };
		REQUIRE(SaveAsPrefab(TestScene, root, Lamp));
		TestScene.Clear();
	}

	static FieldPlace Place(const std::string& name, int element = -1)
	{
		const ComponentType& type = *ComponentRegistry::Find("ListHolder");
		const auto field = std::find_if(type.Fields.begin(), type.Fields.end(), [&](const ComponentField& each) { return each.Name == name; });
		REQUIRE(field != type.Fields.end());
		FieldPlace place{ &type, &*field };
		place.Element = element;
		return place;
	}
	std::vector<std::string> Changes(entt::entity entity) { return GetPartChanges(TestScene)[TestScene.GetID(entity)].Values; }
};

// =============================================================================
// Files
// =============================================================================

TEST_CASE_FIXTURE(ListFixture, "Lists come back from a scene file")
{
	std::ofstream(Folder / "assets/other.scene") << "{}";
	WriteLamp();
	const entt::entity holder = Add("Holder"), other = Add("Other");
	ListHolder& lists = Registry.emplace<ListHolder>(holder);
	lists.Numbers = { 0.3f, -2.0f };
	lists.Kinds = { 1, 0, 7 };
	lists.Words = { "a", "" };
	lists.Angles = { glm::radians(glm::vec3(0.0f, 90.0f, 0.0f)) };
	lists.Targets = { other, Nobody, holder };
	const auto shared = std::make_shared<Material>(glm::vec4(1.0f), 0.0f, 0.25f);
	lists.Surfaces = { shared, nullptr, shared };
	lists.Cars = { Assets::GetPrefab(Lamp), nullptr };
	lists.Car = Assets::GetPrefab(Lamp);
	lists.Next.Path = "assets/other.scene";
	SaveAndLoad();

	const ListHolder& now = Get(FindByName("Holder"));
	CHECK(now.Numbers == std::vector<float>{ 0.3f, -2.0f });
	CHECK(now.Kinds == std::vector<int>{ 1, 0, 7 });
	CHECK(now.Words == std::vector<std::string>{ "a", "" });
	REQUIRE(now.Angles.size() == 1);
	CHECK(now.Angles[0].y == doctest::Approx(glm::radians(90.0f)));
	CHECK(now.Targets == std::vector<entt::entity>{ FindByName("Other"), Nobody, FindByName("Holder") });
	REQUIRE(now.Surfaces.size() == 3);
	CHECK(now.Surfaces[0]->Roughness == 0.25f);
	CHECK(now.Surfaces[0] == now.Surfaces[2]);
	CHECK_FALSE(now.Surfaces[1]);
	REQUIRE(now.Cars.size() == 2);
	CHECK(Assets::FindID(now.Cars[0]) == Lamp);
	CHECK_FALSE(now.Cars[1]);
	CHECK(now.Car == now.Cars[0]);
	CHECK(now.Next.Path == "assets/other.scene");
	CHECK(Read(File).find("\"Bus\"") != std::string::npos);  // Names, as for a single number
}

TEST_CASE_FIXTURE(ListFixture, "A broken element keeps its place")
{
	const entt::entity holder = Add("Holder");
	Registry.emplace<ListHolder>(holder).Words = { "stays" };
	REQUIRE(FromJson(R"({ "ListHolder": { "Numbers": [1, "two", 3], "Targets": ["nobody"], "Words": "no list" } })", Registry, holder));
	CHECK(Get(holder).Numbers == std::vector<float>{ 1.0f, 0.0f, 3.0f });
	CHECK(Get(holder).Targets == std::vector<entt::entity>{ Nobody });
	CHECK(Get(holder).Words == std::vector<std::string>{ "stays" });
}

TEST_CASE_FIXTURE(ListFixture, "An older file with a text can be a scene now")
{
	const entt::entity holder = Add("Holder");
	Registry.emplace<ListHolder>(holder);
	REQUIRE(FromJson(R"({ "ListHolder": { "Next": "assets/gone.scene" } })", Registry, holder));
	CHECK(Get(holder).Next.Path == "assets/gone.scene");  // Missing, but not forgotten
	CHECK(ToJson(Registry, holder).find("\"Next\": \"assets/gone.scene\"") != std::string::npos);
}

TEST_CASE_FIXTURE(ListFixture, "Limits of options hold for each element")
{
	struct Options { std::vector<float> Sizes; std::vector<int> Kinds; } options;
	const fs::path file = Folder / "options.json";
	std::ofstream(file) << R"({ "Test": { "Sizes": [-1, 0.5, 9], "Kinds": [5] } })";
	FieldFile fields(file);
	fields.AddGroup("Test", options).Field("Sizes", &Options::Sizes, { 0.0f, 1.0f }).Choice("Kinds", &Options::Kinds, { "A", "B" });
	REQUIRE(fields.Read());
	CHECK(options.Sizes == std::vector<float>{ 0.0f, 0.5f, 1.0f });
	CHECK(options.Kinds == std::vector<int>{ 1 });
}

// =============================================================================
// References in lists
// =============================================================================

TEST_CASE_FIXTURE(ListFixture, "A copied branch points to its own entities")
{
	const entt::entity root = Add("Root"), child = Add("Child", root), other = Add("Other");
	Registry.emplace<ListHolder>(root).Targets = { child, other, root };
	const entt::entity copy = TestScene.Duplicate(root);
	CHECK(Get(copy).Targets == std::vector<entt::entity>{ TestScene.GetChildren(copy)[0], other, copy });
	CHECK(Get(root).Targets == std::vector<entt::entity>{ child, other, root });

	CHECK(CountLoss(TestScene, { child }).References == 1);
	CHECK(CountLoss(TestScene, { other }).References == 2);
}

TEST_CASE_FIXTURE(ListFixture, "In a copy of a prefab, a list is one value")
{
	WriteLamp();
	const entt::entity copy = AddPrefab(TestScene, Lamp), second = AddPrefab(TestScene, Lamp);
	const entt::entity bulb = TestScene.GetChildren(copy)[0];
	CHECK(Get(copy).Targets == std::vector<entt::entity>{ copy, Nobody, bulb });
	CHECK(Changes(copy).empty());

	Get(copy).Targets[1] = bulb;
	Get(copy).Numbers.push_back(3.0f);
	CHECK(Changes(copy) == std::vector<std::string>{ "ListHolder.Numbers", "ListHolder.Targets" });
	const ValueTexts texts = GetValueTexts(TestScene, copy, copy, "ListHolder.Targets");
	CHECK(texts.InFile == "\n1: Lamp\n2: None\n3: Bulb");
	CHECK(texts.InCopy == "\n1: Lamp\n2: Bulb\n3: Bulb");

	SaveAndLoad();
	const entt::entity again = TestScene.GetRoots()[0], other = TestScene.GetRoots()[1];
	CHECK(Get(again).Targets[1] == TestScene.GetChildren(again)[0]);
	CHECK(Get(again).Numbers.size() == 3);
	CHECK(Get(other).Numbers.size() == 2);

	REQUIRE(RevertValue(TestScene, again, "ListHolder.Numbers"));
	CHECK(Get(again).Numbers == std::vector<float>{ 1.0f, 2.0f });
	CHECK(CheckApply(TestScene, again, again, "ListHolder.Targets") == "");
	REQUIRE(ApplyValue(TestScene, again, again, "ListHolder.Targets"));
	CHECK(Get(other).Targets == std::vector<entt::entity>{ other, TestScene.GetChildren(other)[0], TestScene.GetChildren(other)[0] });
	CHECK(Changes(again).empty());

	Get(again).Targets[0] = Add("Outside");
	CHECK(CheckApply(TestScene, again, again, "ListHolder.Targets") == "Targets points to an entity that is not in this copy");
	(void)second;
}

TEST_CASE_FIXTURE(ListFixture, "Elements wait for a missing prefab")
{
	WriteLamp();
	const entt::entity copy = AddPrefab(TestScene, Lamp), watcher = Add("Watcher");
	Registry.emplace<ListHolder>(watcher).Targets = { watcher, TestScene.GetChildren(copy)[0], Nobody, copy };
	SaveAndLoad();
	const std::string text = Read(Lamp), before = Read(File);

	TestScene.Clear();
	Assets::Clear();
	fs::remove(Paths::Resolve(Lamp));
	REQUIRE(LoadScene(Paths::Resolve(File), TestScene));
	const entt::entity now = FindByName("Watcher");
	REQUIRE(Get(now).Targets.size() == 4);
	CHECK(Get(now).Targets[0] == now);
	CHECK(Get(now).Targets[1] == Nobody);
	SaveAndLoad();
	CHECK(Read(File) == before);

	const entt::entity again = FindByName("Watcher");
	int expected = 1;
	SUBCASE("The list stays") {}
	SUBCASE("The element moves")
	{
		Arrange(Registry, { again }, Place("Targets"), { 3, 0, 1 });
		expected = 2;
	}
	SUBCASE("The element gets a value")
	{
		SetValue(Registry, { again }, Place("Targets", 1), again);
		expected = -1;
	}
	std::ofstream(Paths::Resolve(Lamp)) << text;
	Assets::LoadPrefab(Lamp);
	UpdatePrefabs(TestScene);
	const entt::entity bulb = FindByName("Bulb");
	const auto& targets = Get(again).Targets;
	CHECK(std::count(targets.begin(), targets.end(), bulb) == (expected < 0 ? 0 : 1));
	if (expected >= 0) CHECK(targets[expected] == bulb);
	CHECK(Registry.view<KeptReferences>().empty());
}

TEST_CASE_FIXTURE(ListFixture, "Materials in a list")
{
	const auto mine = std::make_shared<Material>(glm::vec4(1.0f), 0.0f, 0.125f);
	mine->Name = "Mine";
	const entt::entity root = Add("Root"), user = Add("User");
	Registry.emplace<ListHolder>(root).Surfaces = { mine, mine };
	Registry.emplace<MeshRenderer>(user).Surface = mine;
	const ComponentType& owner = *ComponentRegistry::Find("MeshRenderer");
	const ComponentField& link = *std::find_if(owner.Fields.begin(), owner.Fields.end(), [](const auto& field) { return field.IsMaterial; });
	CHECK(DescribeMaterials(TestScene, { user }, owner, link).Users.size() == 2);

	REQUIRE(SaveAsPrefab(TestScene, root, Lamp));
	const entt::entity copy = AddPrefab(TestScene, Lamp);
	REQUIRE(Get(copy).Surfaces.size() == 2);
	CHECK(Get(copy).Surfaces[0] == Get(root).Surfaces[1]);  // All copies share it
	CHECK(Changes(copy).empty());
	UnpackPrefab(TestScene, copy);
	CHECK(Get(copy).Surfaces[0] != Get(root).Surfaces[0]);
	CHECK(Get(copy).Surfaces[0] == Get(copy).Surfaces[1]);
}

// =============================================================================
// Prefabs as values
// =============================================================================

TEST_CASE_FIXTURE(ListFixture, "A field takes the newest version of a prefab")
{
	WriteLamp();
	const auto old = Assets::GetPrefab(Lamp);
	const entt::entity copy = AddPrefab(TestScene, old), holder = Add("Holder"), other = Add("Other");
	REQUIRE(copy != Nobody);
	Registry.emplace<ListHolder>(holder).Cars = { old };
	Get(copy).Numbers = { 5.0f };
	REQUIRE(ApplyValue(TestScene, copy, copy, "ListHolder.Numbers"));
	CHECK(Get(AddPrefab(TestScene, Get(holder).Cars[0])).Numbers == std::vector<float>{ 5.0f });

	// The same file, although the objects are different
	Registry.emplace<ListHolder>(other).Cars = { Assets::GetPrefab(Lamp) };
	REQUIRE(Get(other).Cars[0] != old);
	CHECK(HasSameValue(Registry, { holder, other }, Place("Cars")));
	CHECK(HasSameValue(Registry, { holder, other }, Place("Cars", 0)));

	CHECK(AddPrefab(TestScene, std::shared_ptr<const Prefab>()) == Nobody);
	CHECK_FALSE(IsPrefabMissing(std::shared_ptr<const Prefab>()));
}

TEST_CASE_FIXTURE(ListFixture, "A field keeps a missing prefab, and follows to another file")
{
	WriteLamp();
	const entt::entity holder = Add("Holder");
	Registry.emplace<ListHolder>(holder).Cars = { Assets::GetPrefab(Desk), Assets::GetPrefab(Lamp) };
	CHECK(IsPrefabMissing(Get(holder).Cars[0]));
	CHECK_FALSE(IsPrefabMissing(Get(holder).Cars[1]));
	CHECK(AddPrefab(TestScene, Get(holder).Cars[0]) == Nobody);
	SaveAndLoad();
	const entt::entity now = FindByName("Holder");
	CHECK(Assets::FindID(Get(now).Cars[0]) == Desk);

	REQUIRE(UseOtherPrefab(TestScene, Desk, Lamp));
	CHECK(Assets::FindID(Get(now).Cars[0]) == Lamp);
	CHECK(AddPrefab(TestScene, Get(now).Cars[0]) != Nobody);
}

TEST_CASE_FIXTURE(ListFixture, "A prefab can have a field that points to itself")
{
	WriteLamp();
	const entt::entity copy = AddPrefab(TestScene, Lamp);
	Get(copy).Car = Assets::GetPrefab(Lamp);
	REQUIRE(ApplyValue(TestScene, copy, copy, "ListHolder.Car"));
	SaveAndLoad();
	Assets::Clear();
	const entt::entity again = AddPrefab(TestScene, Lamp);
	REQUIRE(again != Nobody);
	CHECK_FALSE(IsPrefabMissing(Get(again).Car));
	CHECK(AddPrefab(TestScene, Get(again).Car) != Nobody);
	CHECK(Changes(again).empty());
}

TEST_CASE_FIXTURE(ListFixture, "Only a field keeps a prefab loaded")
{
	WriteLamp();
	const auto isLoaded = []
	{
		const auto list = Assets::GetList();
		return std::any_of(list.begin(), list.end(), [](const auto& entry) { return entry.ID == Lamp; });
	};
	const entt::entity holder = Add("Holder");
	Registry.emplace<ListHolder>(holder).Cars = { Assets::GetPrefab(Lamp) };
	Assets::RemoveUnused();
	CHECK(isLoaded());
	Get(holder).Cars.clear();
	Assets::RemoveUnused();
	CHECK_FALSE(isLoaded());
}

// =============================================================================
// Editing
// =============================================================================

TEST_CASE("An order says what a list becomes")
{
	CHECK(MakeOrder(3) == std::vector<int>{ 0, 1, 2 });
	CHECK(MoveInOrder(MakeOrder(4), 0, 3) == std::vector<int>{ 1, 2, 0, 3 });
	CHECK(MoveInOrder(MakeOrder(4), 0, 4) == std::vector<int>{ 1, 2, 3, 0 });
	CHECK(MoveInOrder(MakeOrder(4), 3, 0) == std::vector<int>{ 3, 0, 1, 2 });
	CHECK(MoveInOrder(MakeOrder(4), 2, 2) == MakeOrder(4));
	CHECK(MoveInOrder(MakeOrder(4), 2, 3) == MakeOrder(4));
}

TEST_CASE_FIXTURE(ListFixture, "Elements of several entities")
{
	const entt::entity a = Add("A"), b = Add("B"), c = Add("C");
	Registry.emplace<ListHolder>(a).Numbers = { 1.0f, 2.0f };
	Registry.emplace<ListHolder>(b).Numbers = { 1.0f, 5.0f };
	Registry.emplace<ListHolder>(c).Numbers = { 1.0f };
	const Editor::Entities both = { a, b };
	CHECK(HasSameCount(Registry, both, Place("Numbers")));
	CHECK_FALSE(HasSameCount(Registry, { a, b, c }, Place("Numbers")));
	CHECK(HasSameValue(Registry, both, Place("Numbers", 0)));
	CHECK_FALSE(HasSameValue(Registry, both, Place("Numbers", 1)));
	CHECK_FALSE(HasSameValue(Registry, both, Place("Numbers")));

	// A shift keeps the distance, as for a single number (Chapter 70)
	NumberChange change;
	change.Begin(Registry, both, Place("Numbers", 1), 0);
	change.Drag(Registry, 3.0, true, false);
	CHECK(Get(a).Numbers[1] == 3.0f);
	CHECK(Get(b).Numbers[1] == 6.0f);

	// Somebody makes one list shorter in the middle of it
	Get(b).Numbers.pop_back();
	change.Drag(Registry, 4.0, true, false);
	change.Cancel(Registry);
	CHECK(Get(a).Numbers[1] == 2.0f);
	CHECK(Get(b).Numbers.size() == 1);
}

TEST_CASE_FIXTURE(ListFixture, "Rearranging lists")
{
	const entt::entity a = Add("A"), b = Add("B");
	Registry.emplace<ListHolder>(a).Words = { "x", "y", "z" };
	Registry.emplace<ListHolder>(b).Words = { "1", "2" };
	Arrange(Registry, { a, b }, Place("Words"), { 2, 1, 1, -1 });
	CHECK(Get(a).Words == std::vector<std::string>{ "z", "y", "y", "" });
	CHECK(Get(b).Words == std::vector<std::string>{ "2", "2", "" });

	Get(a).Targets = { b };
	Arrange(Registry, { a }, Place("Targets"), { 0, -1 });
	CHECK(Get(a).Targets == std::vector<entt::entity>{ b, Nobody });
	CHECK(CountElements(Registry, a, Place("Car")) == 0);
	CHECK(CountElements(Registry, a, Place("Words", 1)) == 4);

	CHECK(GetDefault(Place("Words")).has_value());
	CHECK_FALSE(GetDefault(Place("Words", 0)).has_value());
	CHECK_FALSE(GetDefault(Place("Cars")).has_value());
}

TEST_CASE_FIXTURE(ListFixture, "Lists of prefabs and scenes to choose from")
{
	WriteLamp();
	std::ofstream(Folder / "assets/next.scene") << "{}";
	const entt::entity holder = Add("Holder");
	Registry.emplace<ListHolder>(holder).Cars = { nullptr };
	CHECK(ListAssets(Place("Cars", 0).Get(Registry, holder)) == std::vector<std::string>{ Lamp });
	CHECK(ListAssets(Place("Next").Get(Registry, holder)) == std::vector<std::string>{ "assets/next.scene" });
}

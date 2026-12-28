// Tests/src/EditingTests.cpp
// Chapter 69b: Editing Entities — entities as text, new and copied ones, and what deleting would break.
// Meshes need OpenGL, so the tests make no cube.

#include <doctest.h>

#include <Core/HierarchyLines.h>
#include <Core/SceneEditing.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <filesystem>
#include <set>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

struct EditingPointer { entt::entity Target = entt::null; };
struct EditingSurface { std::shared_ptr<Material> Surface; };

// House(Door Lamp) Tree, where the door points to the lamp and the tree points to the door
struct EditingFixture
{
	static constexpr entt::entity Nobody = entt::null;

	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();
	EditingOptions Options;
	entt::entity House, Door, Lamp, Tree;
	fs::path Folder = fs::temp_directory_path() / "VizPsycheEditingTests";

	EditingFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<EditingPointer>("EditingPointer").Field("Target", &EditingPointer::Target);
			ComponentRegistry::Register<EditingSurface>("EditingSurface").Field("Surface", &EditingSurface::Surface);
			return true;
		}();
		(void)s_Once;
		fs::remove_all(Folder);
		House = Add("House", Nobody, 10.0f);
		Door = Add("Door", House, 1.0f);
		Lamp = Add("Lamp", House, 2.0f);
		Tree = Add("Tree", Nobody, 3.0f);
		Registry.emplace<EditingPointer>(Door, Lamp);
		Registry.emplace<EditingPointer>(Tree, Door);
	}
	~EditingFixture()
	{
		TestScene.Clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}

	entt::entity Add(const char* name, entt::entity parent, float x)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity).Position.x = x;
		TestScene.SetParent(entity, parent, false);
		return entity;
	}

	// Such as "House(Door Lamp) Tree"
	static std::string Tell(const Scene& scene, const std::vector<entt::entity>& entities)
	{
		std::string text;
		for (entt::entity entity : entities)
		{
			const std::string below = Tell(scene, scene.GetChildren(entity));
			text += (text.empty() ? "" : " ") + GetName(scene, entity) + (below.empty() ? "" : "(" + below + ")");
		}
		return text;
	}
	std::string All() const { return Tell(TestScene, TestScene.GetRoots()); }

	entt::entity Target(entt::entity entity) const { return Registry.get<EditingPointer>(entity).Target; }
	float WorldX(entt::entity entity) const { return TestScene.ComputeWorldMatrix(entity)[3].x; }

	bool HasEachIDOnce() const
	{
		std::set<UUID> ids;
		for (auto [entity, identity] : Registry.view<Identity>().each()) ids.insert(identity.ID);
		return ids.size() == Registry.view<Identity>().size();
	}

	// The house becomes a lamp prefab, and a street prefab contains it: Street(House(Door Lamp))
	entt::entity MakeNestedPrefab()
	{
		REQUIRE(SaveAsPrefab(TestScene, House, Paths::ToUtf8(Folder / "house.prefab")));
		const entt::entity street = Add("Street", Nobody, 0.0f);
		REQUIRE(TestScene.SetParent(House, street, false));
		Registry.emplace<EditingPointer>(street, Lamp);
		REQUIRE(SaveAsPrefab(TestScene, street, Paths::ToUtf8(Folder / "street.prefab")));
		return street;
	}
};

// =============================================================================
// Entities as text
// =============================================================================

TEST_CASE_FIXTURE(EditingFixture, "References inside a text follow, others stay")
{
	const std::vector<entt::entity> copies = ReadBranches(WriteBranches(TestScene, { House, Tree }), "test", TestScene);
	REQUIRE(copies.size() == 2);
	CHECK(All() == "House(Door Lamp) Tree House(Door Lamp) Tree");
	const std::vector<entt::entity> inside = TestScene.GetChildren(copies[0]);
	CHECK(Target(inside[0]) == inside[1]);
	CHECK(Target(copies[1]) == inside[0]);  // From one branch into the other
	CHECK(Target(Door) == Lamp);
	CHECK(HasEachIDOnce());

	const std::vector<entt::entity> alone = ReadBranches(WriteBranches(TestScene, { Door, Tree }), "test", TestScene);
	REQUIRE(alone.size() == 2);
	CHECK(TestScene.GetParent(alone[0]) == House);
	CHECK(Target(alone[0]) == Lamp);
}

TEST_CASE_FIXTURE(EditingFixture, "A text fits into another scene")
{
	const std::string text = WriteBranches(TestScene, { Door });
	Scene other;
	const std::vector<entt::entity> copies = ReadBranches(text, "test", other);
	REQUIRE(copies.size() == 1);
	CHECK(other.GetParent(copies[0]) == Nobody);
	CHECK(other.GetRegistry().get<EditingPointer>(copies[0]).Target == Nobody);
	CHECK(other.GetRegistry().get<Transform>(copies[0]).Position.x == 1.0f);

	// A scene file is such a text too
	CHECK(ReadBranches(WriteSceneText(TestScene), "test", other).size() == 2);
	CHECK(Tell(other, other.GetRoots()) == "Door House(Door Lamp) Tree");
}

TEST_CASE_FIXTURE(EditingFixture, "References in unknown components follow too")
{
	const std::string id = TestScene.GetID(Lamp).ToText();
	Registry.emplace<UnknownComponents>(Door).Texts["Switch"] = "{\"Lamps\":[\"" + id + "\"]}";
	const std::vector<entt::entity> copies = ReadBranches(WriteBranches(TestScene, { House }), "test", TestScene);
	REQUIRE(copies.size() == 1);
	const std::vector<entt::entity> inside = TestScene.GetChildren(copies[0]);
	const std::string& text = Registry.get<UnknownComponents>(inside[0]).Texts.at("Switch");
	CHECK(text == "{\"Lamps\":[\"" + TestScene.GetID(inside[1]).ToText() + "\"]}");
}

TEST_CASE_FIXTURE(EditingFixture, "Wrong texts change nothing")
{
	const std::string nowhere = Paths::ToUtf8(Folder / "nowhere.prefab");
	const std::string link = "{ \"Version\": 2, \"Entities\": [ {}, { \"Prefab\": \"" + Paths::Clean(nowhere) + "\" } ] }";
	for (const std::string& text : { std::string(), std::string("Hello"), std::string("[]"), std::string("{}"),
		std::string("{ \"Version\": 2, \"Entities\": 3 }"), std::string("{ \"Version\": 99, \"Entities\": [] }"), link })
		CHECK(ReadBranches(text, "test", TestScene).empty());
	CHECK(All() == "House(Door Lamp) Tree");

	// Entities without sense are still entities, as in a scene file
	CHECK(ReadBranches("{ \"Version\": 2, \"Entities\": [ 5, {}, { \"ID\": \"x\", \"Parent\": 7 } ] }", "test", TestScene).size() == 3);
	CHECK(HasEachIDOnce());
}

TEST_CASE_FIXTURE(EditingFixture, "The same material is shared, a changed one is not")
{
	auto red = std::make_shared<Material>();
	red->Name = "Red";
	Registry.emplace<EditingSurface>(Lamp, red);
	const std::string text = WriteBranches(TestScene, { Lamp });

	const auto first = ReadBranches(text, "test", TestScene);
	CHECK(Registry.get<EditingSurface>(first[0]).Surface == red);

	red->Roughness = 0.123f;
	const auto second = ReadBranches(text, "test", TestScene);
	const auto third = ReadBranches(text, "test", TestScene);
	CHECK(Registry.get<EditingSurface>(second[0]).Surface != red);
	CHECK(Registry.get<EditingSurface>(second[0]).Surface == Registry.get<EditingSurface>(third[0]).Surface);
}

TEST_CASE_FIXTURE(EditingFixture, "A copy of a prefab stays a copy")
{
	REQUIRE(SaveAsPrefab(TestScene, House, Paths::ToUtf8(Folder / "house.prefab")));
	const std::vector<entt::entity> copies = ReadBranches(WriteBranches(TestScene, { House, Tree }), "test", TestScene);
	REQUIRE(copies.size() == 2);
	CHECK(Registry.all_of<PrefabCopy>(copies[0]));
	const std::vector<entt::entity> inside = TestScene.GetChildren(copies[0]);
	CHECK(inside.size() == 2);
	CHECK(Target(copies[1]) == inside[0]);  // To a part
	CHECK(HasEachIDOnce());

	// One part alone belongs to the scene
	const std::vector<entt::entity> part = ReadBranches(WriteBranches(TestScene, { Door }), "test", TestScene);
	REQUIRE(part.size() == 1);
	CHECK_FALSE(Registry.any_of<PrefabPart, PrefabCopy>(part[0]));
	CHECK(TestScene.GetParent(part[0]) == House);
	CHECK(Target(part[0]) == Lamp);
}

TEST_CASE_FIXTURE(EditingFixture, "A prefab from inside another one stands alone")
{
	const entt::entity street = MakeNestedPrefab();
	const entt::entity pointer = Add("Pointer", House, 0.0f);  // An entity of the scene below the copy
	Registry.emplace<EditingPointer>(pointer, Lamp);

	const std::vector<entt::entity> copies = ReadBranches(WriteBranches(TestScene, { House }), "test", TestScene);
	REQUIRE(copies.size() == 1);
	CHECK(Registry.all_of<PrefabCopy>(copies[0]));
	CHECK_FALSE(Registry.all_of<PrefabPart>(copies[0]));
	CHECK(Tell(TestScene, copies) == "House(Door Lamp Pointer)");
	const std::vector<entt::entity> inside = TestScene.GetChildren(copies[0]);
	CHECK(Target(inside[2]) == inside[1]);
	CHECK(HasEachIDOnce());

	// And the whole street
	const std::vector<entt::entity> streets = ReadBranches(WriteBranches(TestScene, { street }), "test", TestScene);
	REQUIRE(streets.size() == 1);
	CHECK(Target(streets[0]) == TestScene.GetChildren(TestScene.GetChildren(streets[0])[0])[1]);
	CHECK(HasEachIDOnce());

	// What is saved comes back
	const std::string text = WriteSceneText(TestScene);
	REQUIRE(ReadSceneText(text, "test", TestScene));
	CHECK(WriteSceneText(TestScene) == text);
}

// =============================================================================
// Copies in the editor
// =============================================================================

TEST_CASE_FIXTURE(EditingFixture, "Names get the next free number")
{
	Add("Light 1", Nobody, 0.0f);
	Add("Light 2", Nobody, 0.0f);
	CHECK(GetFreeName(TestScene, "Duck", Nobody) == "Duck");
	CHECK(GetFreeName(TestScene, "Tree", Nobody) == "Tree 2");
	CHECK(GetFreeName(TestScene, "Tree", House) == "Tree");
	CHECK(GetFreeName(TestScene, "Light 1", Nobody) == "Light 3");
}

TEST_CASE_FIXTURE(EditingFixture, "Duplicates stay with their originals")
{
	const EditResult result = DuplicateEntities(TestScene, { Door, Lamp, Tree }, Options);
	CHECK(result.Fault == "");
	CHECK(All() == "House(Door Lamp Door 2 Lamp 2) Tree Tree 2");
	REQUIRE(result.Entities.size() == 3);
	CHECK(Target(result.Entities[0]) == result.Entities[1]);
	CHECK(Registry.get<Transform>(result.Entities[1]).Position.x == 2.0f);

	Options.NumberCopies = false;
	DuplicateEntities(TestScene, { Door }, Options);
	CHECK(All() == "House(Door Door Lamp Door 2 Lamp 2) Tree Tree 2");
}

TEST_CASE_FIXTURE(EditingFixture, "Duplicates of parts come after all parts")
{
	REQUIRE(SaveAsPrefab(TestScene, House, Paths::ToUtf8(Folder / "house.prefab")));
	CHECK(DuplicateEntities(TestScene, { Door }, Options).Fault == "");
	CHECK(All() == "House(Door Lamp Door 2) Tree");
}

TEST_CASE_FIXTURE(EditingFixture, "Pasting below another parent")
{
	const std::string text = WriteBranches(TestScene, { Lamp });
	EditResult result = PasteEntities(TestScene, text, Tree, Nobody, true, Options);
	REQUIRE(result.Entities.size() == 1);
	CHECK(WorldX(result.Entities[0]) == doctest::Approx(12.0f));
	result = PasteEntities(TestScene, text, Tree, result.Entities[0], false, Options);
	CHECK(WorldX(result.Entities[0]) == doctest::Approx(5.0f));
	CHECK(All() == "House(Door Lamp) Tree(Lamp 2 Lamp)");

	// The parent is gone, so the numbers count at the new place
	TestScene.Remove(House);
	result = PasteEntities(TestScene, text, Nobody, Tree, true, Options);
	CHECK(WorldX(result.Entities[0]) == doctest::Approx(2.0f));
	CHECK(All() == "Lamp Tree(Lamp 2 Lamp)");
}

TEST_CASE_FIXTURE(EditingFixture, "A refused paste changes nothing")
{
	const entt::entity sky = TestScene.Create("Sky");
	const std::string text = WriteBranches(TestScene, { sky });
	CHECK(PasteEntities(TestScene, text, House, Nobody, true, Options).Fault.find("no Transform") != std::string::npos);
	CHECK(PasteEntities(TestScene, "Hello", House, Nobody, true, Options).Fault != "");
	CHECK(All() == "House(Door Lamp) Tree Sky");

	Registry.emplace<Transient>(House);
	CHECK(DuplicateEntities(TestScene, { Door }, Options).Fault.find("made by code") != std::string::npos);
	CHECK(PasteEntities(TestScene, text, House, Nobody, true, Options).Fault.find("made by code") != std::string::npos);
	CHECK(All() == "House(Door Lamp) Tree Sky");
}

// =============================================================================
// New, renamed and deleted entities
// =============================================================================

TEST_CASE_FIXTURE(EditingFixture, "A new entity is in front of the camera, or at its parent")
{
	CameraPlace camera;
	camera.Position = glm::vec3(0.2f, 1.7f, 0.0f);
	camera.Pitch = camera.Yaw = 0.0f;
	const glm::vec3 place = GetNewPlace(camera, Options);
	CHECK(place == glm::vec3(0.0f, 1.5f, 5.0f));

	const entt::entity light = CreateEntity(TestScene, NewEntity::Light, Nobody, place, Options).Entities[0];
	CHECK(Registry.get<Transform>(light).Position == place);
	const entt::entity below = CreateEntity(TestScene, NewEntity::Empty, House, place, Options).Entities[0];
	CHECK(Registry.get<Transform>(below).Position == glm::vec3(0.0f));
	CHECK(TestScene.GetParent(below) == House);

	// A sun has no place
	CreateEntity(TestScene, NewEntity::Sun, House, place, Options);
	CHECK(All() == "House(Door Lamp Empty) Tree Light Sun");
	Options.CreateInView = false;
	CHECK(GetNewPlace(camera, Options) == glm::vec3(0.0f));
}

TEST_CASE_FIXTURE(EditingFixture, "The first camera is the active one")
{
	const entt::entity first = CreateEntity(TestScene, NewEntity::Camera, Nobody, {}, Options).Entities[0];
	const entt::entity second = CreateEntity(TestScene, NewEntity::Camera, Nobody, {}, Options).Entities[0];
	CHECK(TestScene.GetActiveCamera() == first);
	CHECK(GetName(TestScene, second) == "Camera 2");
}

TEST_CASE_FIXTURE(EditingFixture, "A group is in the middle, and nothing moves")
{
	EditResult result = GroupEntities(TestScene, { Door, Lamp }, Options);
	CHECK(result.Fault == "");
	CHECK(All() == "House(Group(Door Lamp)) Tree");
	CHECK(WorldX(result.Entities[0]) == doctest::Approx(11.5f));
	CHECK(WorldX(Door) == doctest::Approx(11.0f));

	result = GroupEntities(TestScene, { Lamp, Tree }, Options);  // Different parents
	CHECK(All() == "House(Group(Door)) Group(Lamp Tree)");
	CHECK(WorldX(Lamp) == doctest::Approx(12.0f));

	const entt::entity sky = TestScene.Create("Sky");
	CHECK(GroupEntities(TestScene, { House, sky }, Options).Fault != "");
	CHECK(All() == "House(Group(Door)) Group(Lamp Tree) Sky");
}

TEST_CASE_FIXTURE(EditingFixture, "Renaming needs a name")
{
	CHECK(RenameEntity(TestScene, Tree, "Oak") == "");
	CHECK(RenameEntity(TestScene, Tree, "  ") != "");
	CHECK(GetName(TestScene, Tree) == "Oak");
	REQUIRE(SaveAsPrefab(TestScene, House, Paths::ToUtf8(Folder / "house.prefab")));
	CHECK(RenameEntity(TestScene, Door, "Gate") != "");
	CHECK(RenameEntity(TestScene, House, "Hut") == "");
}

TEST_CASE_FIXTURE(EditingFixture, "What would be lost")
{
	const Loss house = CountLoss(TestScene, { House });
	CHECK(house.Fault == "");
	CHECK(house.Entities == 3);
	CHECK(house.References == 1);  // The tree to the door, not the door to the lamp
	CHECK_FALSE(house.HasActiveCamera);

	TestScene.SetActiveCamera(Lamp);
	Registry.emplace<UnknownComponents>(Tree).Texts["Switch"] = "{\"Lamp\":\"" + TestScene.GetID(Lamp).ToText() + "\"}";
	const Loss lamp = CountLoss(TestScene, { Lamp });
	CHECK(lamp.References == 2);
	CHECK(lamp.HasActiveCamera);

	REQUIRE(SaveAsPrefab(TestScene, House, Paths::ToUtf8(Folder / "house.prefab")));
	CHECK(CountLoss(TestScene, { Door }).Fault != "");
}

TEST_CASE_FIXTURE(EditingFixture, "After deleting, a neighbor is selected")
{
	const entt::entity a = Add("A", House, 0.0f), b = Add("B", House, 0.0f);
	CHECK(DeleteEntities(TestScene, { Lamp, a }) == b);
	CHECK(DeleteEntities(TestScene, { b }) == Door);
	CHECK(DeleteEntities(TestScene, { Door }) == House);
	CHECK(DeleteEntities(TestScene, { House, Tree }) == Nobody);
	CHECK(All() == "");
}

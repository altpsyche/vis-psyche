// Tests/src/HierarchyTests.cpp
// Chapter 69: Scene Hierarchy — the order of entities, the lines of the tree, and the selection.
// Chapter 72g: Materials — the same entity clicked again.

#include <doctest.h>

#include <Core/HierarchyLines.h>
#include <Core/SceneEditing.h>
#include <Core/Selection.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <filesystem>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

// House(Door Lamp) Tree Sky, where only the sky has no Transform
struct HierarchyFixture
{
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();
	entt::entity House = Add("House");
	entt::entity Door = Add("Door", House);
	entt::entity Lamp = Add("Lamp", House);
	entt::entity Tree = Add("Tree");
	entt::entity Sky = TestScene.Create("Sky");
	LineOptions Options;
	std::set<UUID> Open;
	Selection Selected;

	HierarchyFixture()
	{
		Registry.emplace<PointLight>(Lamp);
		Registry.emplace<Environment>(Sky);
	}

	entt::entity Add(const char* name, entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		TestScene.SetParent(entity, parent, false);
		return entity;
	}

	void Select(entt::entity entity)
	{
		Selected.Add(TestScene.GetID(entity));
		Selected.Update(TestScene);
	}

	// Such as "House -Door -Lamp Tree Sky"
	std::string Lines(const std::string& search = "")
	{
		std::string text;
		for (const HierarchyLine& line : ListLines(TestScene, Options, Open, search))
			text += (text.empty() ? "" : " ") + std::string(line.Depth, '-') + GetName(TestScene, line.Entity) + (line.IsMatch ? "" : "?");
		return text;
	}

	std::string All()
	{
		for (entt::entity root : TestScene.GetRoots())
			OpenBranch(TestScene, root, Open, true);
		return Lines();
	}
};

// =============================================================================
// Scene::Place()
// =============================================================================

TEST_CASE_FIXTURE(HierarchyFixture, "Children change their order")
{
	const entt::entity roof = Add("Roof", House);
	CHECK(TestScene.Place(roof, House, Door));
	CHECK(All() == "House -Roof -Door -Lamp Tree Sky");
	CHECK(TestScene.Place(roof, House, Lamp));
	CHECK(All() == "House -Door -Roof -Lamp Tree Sky");
	CHECK(TestScene.Place(Door, House, entt::null));
	CHECK(All() == "House -Roof -Lamp -Door Tree Sky");
	CHECK(TestScene.Place(Tree, House, Lamp));
	CHECK(All() == "House -Roof -Tree -Lamp -Door Sky");

	// The links in the other direction too
	TestScene.Remove(Tree);
	TestScene.Remove(Door);
	CHECK(All() == "House -Roof -Lamp Sky");
}

TEST_CASE_FIXTURE(HierarchyFixture, "Roots change their order, also without a Transform")
{
	CHECK(TestScene.Place(Sky, entt::null, House));
	CHECK(All() == "Sky House -Door -Lamp Tree");
	CHECK(TestScene.Place(Sky, entt::null, entt::null));
	CHECK(TestScene.Place(Lamp, entt::null, Tree));
	CHECK(All() == "House -Door Lamp Tree Sky");
	CHECK_FALSE(TestScene.Place(Sky, House, Door));

	// A new one still comes last
	Add("New");
	CHECK(All() == "House -Door Lamp Tree Sky New");
}

TEST_CASE_FIXTURE(HierarchyFixture, "A place that does not exist changes nothing")
{
	CHECK_FALSE(TestScene.Place(Tree, House, Sky));   // Not a child of the house
	CHECK_FALSE(TestScene.Place(Door, House, Door));
	CHECK_FALSE(TestScene.Place(House, Door, entt::null));
	CHECK(All() == "House -Door -Lamp Tree Sky");
}

TEST_CASE_FIXTURE(HierarchyFixture, "Place() keeps the place in the world, if somebody wants it")
{
	Registry.get<Transform>(House).Position.x = 5.0f;
	Registry.get<Transform>(Tree).Position.x = 7.0f;
	CHECK(TestScene.Place(Tree, House, Door));
	CHECK(Registry.get<Transform>(Tree).Position.x == doctest::Approx(2.0f));
	CHECK(TestScene.Place(Tree, House, entt::null));
	CHECK(Registry.get<Transform>(Tree).Position.x == doctest::Approx(2.0f));
	CHECK(TestScene.Place(Tree, entt::null, House, false));
	CHECK(Registry.get<Transform>(Tree).Position.x == doctest::Approx(2.0f));
}

TEST_CASE_FIXTURE(HierarchyFixture, "A file keeps the order")
{
	TestScene.Place(Lamp, House, Door);
	TestScene.Place(Tree, entt::null, House);
	const std::string text = WriteSceneText(TestScene);
	Scene other;
	REQUIRE(ReadSceneText(text, "test", other));
	CHECK(WriteSceneText(other) == text);
	CHECK(GetName(other, other.GetRoots()[0]) == "Tree");
	CHECK(GetName(other, other.GetChildren(other.GetRoots()[1])[0]) == "Lamp");
}

// =============================================================================
// Lines
// =============================================================================

TEST_CASE_FIXTURE(HierarchyFixture, "Only open branches have lines")
{
	CHECK(Lines() == "House Tree Sky");
	const auto lines = ListLines(TestScene, Options, Open, "");
	CHECK(lines[0].HasChildren);
	CHECK_FALSE(lines[1].HasChildren);

	OpenTo(TestScene, Lamp, Open);
	CHECK(Lines() == "House -Door -Lamp Tree Sky");
	OpenBranch(TestScene, House, Open, false);
	CHECK(Lines() == "House Tree Sky");
	OpenTo(TestScene, entt::null, Open);  // Nothing is selected
}

TEST_CASE_FIXTURE(HierarchyFixture, "A search opens what it needs")
{
	CHECK(Lines("LAMP") == "House? -Lamp");
	CHECK(Lines("ho") == "House");
	CHECK(Lines("light") == "House? -Lamp");      // The kind
	CHECK(Lines("environment") == "Sky");         // The component
	CHECK(Lines("light door") == "");             // All words
	CHECK(Lines("transform") == "");              // Everything has one, so nobody looks for it
	CHECK(Lines("  ") == "House Tree Sky");
}

TEST_CASE_FIXTURE(HierarchyFixture, "Options hide lines and sort them")
{
	All();
	Options.Order = static_cast<int>(LineOrder::Name);
	CHECK(Lines() == "House -Door -Lamp Sky Tree");
	Options.Order = static_cast<int>(LineOrder::Kind);
	CHECK(Lines() == "House -Door -Lamp Tree Sky");  // Empty, Empty, Sky

	Options = {};
	TestScene.SetEnabled(House, false);
	Registry.emplace<Transient>(Tree);
	Options.ShowDisabled = Options.ShowTransient = false;
	CHECK(Lines() == "Sky");
}

TEST_CASE_FIXTURE(HierarchyFixture, "The kind of an entity")
{
	CHECK(GetKindName(TestScene, House) == "Empty");
	CHECK(GetKindName(TestScene, Lamp) == "Light");
	CHECK(GetKindName(TestScene, Sky) == "Sky");
	Registry.emplace<CameraLens>(Tree);
	CHECK(GetKindName(TestScene, Tree) == "Camera");
	TestScene.SetActiveCamera(Tree);
	CHECK(GetKindName(TestScene, Tree) == "Active Camera");
	Registry.emplace<PostProcessing>(Door);
	CHECK(GetKind(TestScene, Door) == EntityKind::Other);
	CHECK(GetKindName(TestScene, Door) == "PostProcessing");
	CHECK(CountBelow(TestScene, House) == 2);
	Registry.remove<Name>(Door);
	CHECK(GetName(TestScene, Door) == "(no name)");
}

// =============================================================================
// Selection
// =============================================================================

TEST_CASE_FIXTURE(HierarchyFixture, "The last one is the main one")
{
	Select(Lamp);
	Select(Tree);
	CHECK(Selected.GetMain() == Tree);
	Select(Lamp);
	CHECK(Selected.GetMain() == Lamp);
	CHECK(Selected.GetCount() == 2);

	TestScene.Remove(Lamp);
	Selected.Update(TestScene);
	CHECK(Selected.GetMain() == Tree);
	CHECK(Selected.GetCount() == 1);
}

TEST_CASE_FIXTURE(HierarchyFixture, "A click on the same entity again is a new selection")
{
	Select(Lamp);
	const Selection before = Selected;
	CHECK(Selected.IsSame(before));
	Select(Lamp);
	CHECK_FALSE(Selected.IsSame(before));
	Selected = before;  // As undo does it
	CHECK(Selected.IsSame(before));
}

TEST_CASE_FIXTURE(HierarchyFixture, "The selection survives a scene that is loaded again")
{
	Select(Lamp);
	const std::string text = WriteSceneText(TestScene);
	REQUIRE(ReadSceneText(text, "test", TestScene));
	Selected.Update(TestScene);
	CHECK(Selected.GetMain() != Lamp);  // Another entity
	CHECK(GetName(TestScene, Selected.GetMain()) == "Lamp");

	TestScene.Clear();
	Selected.Update(TestScene);
	CHECK(Selected.GetCount() == 0);
	CHECK(Selected.GetMain() == entt::entity(entt::null));
}

TEST_CASE_FIXTURE(HierarchyFixture, "Only the outermost entities count")
{
	Select(Tree);
	Select(Lamp);
	Select(House);
	CHECK(Selected.GetEntities(TestScene).size() == 3);
	CHECK(Selected.GetOutermost(TestScene) == std::vector{ House, Tree });
}

// =============================================================================
// Moving
// =============================================================================

TEST_CASE_FIXTURE(HierarchyFixture, "Several entities move together and stay in order")
{
	const entt::entity a = Add("A"), b = Add("B"), c = Add("C");
	CHECK(MoveEntities(TestScene, { a, b, c }, House, Lamp, true) == "");
	CHECK(All() == "House -Door -A -B -C -Lamp Tree Sky");

	// The place is one of those that move
	CHECK(MoveEntities(TestScene, { a, c }, House, a, true) == "");
	CHECK(All() == "House -Door -A -C -B -Lamp Tree Sky");
	CHECK(MoveEntities(TestScene, { b, Lamp }, House, Lamp, true) == "");
	CHECK(All() == "House -Door -A -C -B -Lamp Tree Sky");
	CHECK(MoveEntities(TestScene, { a, b }, entt::null, entt::null, true) == "");
	CHECK(All() == "House -Door -C -Lamp Tree Sky A B");
}

TEST_CASE_FIXTURE(HierarchyFixture, "All entities move, or none")
{
	const entt::entity code = Add("Code");
	Registry.emplace<Transient>(code);
	const std::string before = All();
	CHECK(MoveEntities(TestScene, { Tree, House }, Lamp, entt::null, true).find("below itself") != std::string::npos);
	CHECK(MoveEntities(TestScene, { Tree, Sky }, House, entt::null, true).find("\"Sky\" has no Transform") != std::string::npos);
	CHECK(MoveEntities(TestScene, { Tree }, Sky, entt::null, true).find("nothing can be below") != std::string::npos);
	CHECK(MoveEntities(TestScene, { Tree }, code, entt::null, true).find("made by code") != std::string::npos);
	CHECK(All() == before);
}

TEST_CASE_FIXTURE(HierarchyFixture, "Parts of a prefab stay where they are")
{
	const fs::path folder = fs::temp_directory_path() / "VizPsycheHierarchyTests";
	fs::remove_all(folder);
	const entt::entity copy = Add("Copy", House);
	const entt::entity part = Add("Part", copy);
	REQUIRE(SaveAsPrefab(TestScene, copy, Paths::ToUtf8(folder / "lamp.prefab")));

	CHECK(MoveEntities(TestScene, { part }, entt::null, entt::null, true).find("belongs to a prefab") != std::string::npos);
	CHECK(MoveEntities(TestScene, { Tree }, copy, part, true).find("come first") != std::string::npos);
	CHECK_FALSE(TestScene.Place(Tree, copy, part));
	CHECK(MoveEntities(TestScene, { Tree }, copy, entt::null, true) == "");
	CHECK(MoveEntities(TestScene, { Lamp }, part, entt::null, true) == "");
	CHECK(All() == "House -Door -Copy --Part ---Lamp --Tree Sky");
	CHECK(GetKind(TestScene, copy) == EntityKind::Prefab);

	// What belongs to the scene keeps its line
	Options.ShowParts = false;
	CHECK(Lines() == "House -Door -Copy --Lamp --Tree Sky");

	// Loading gives the same order
	const std::string text = WriteSceneText(TestScene);
	REQUIRE(ReadSceneText(text, "test", TestScene));
	Options.ShowParts = true;
	CHECK(All() == "House -Door -Copy --Part ---Lamp --Tree Sky");

	Assets::Clear();
	fs::remove_all(folder);
}

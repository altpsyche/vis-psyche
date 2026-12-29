// Tests/src/PickingTests.cpp
// Chapter 71: Selecting in the Viewport — what a click selects, and where the camera goes.

#include <doctest.h>

#include <Core/EditorCamera.h>
#include <Core/Picking.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>

#include <filesystem>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

// House is a copy with Door, and Door has Handle. In the house stands Lamp, a copy inside of the copy, with Bulb.
// Tree and its Leaf are no copy
struct PickingFixture
{
	Scene TestScene;
	Selection Selected;
	entt::entity House, Door, Handle, Window, Lamp, Bulb, Tree, Leaf;
	fs::path Folder = fs::temp_directory_path() / "VizPsychePickingTests";

	PickingFixture()
	{
		fs::remove_all(Folder);
		House = Add("House", entt::null);
		Door = Add("Door", House);
		Handle = Add("Handle", Door);
		Window = Add("Window", House);
		Lamp = Add("Lamp", House);
		Bulb = Add("Bulb", Lamp);
		Tree = Add("Tree", entt::null);
		Leaf = Add("Leaf", Tree);
		REQUIRE(SaveAsPrefab(TestScene, Lamp, Paths::ToUtf8(Folder / "lamp.prefab")));
		REQUIRE(SaveAsPrefab(TestScene, House, Paths::ToUtf8(Folder / "house.prefab")));
	}
	~PickingFixture()
	{
		TestScene.Clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}

	entt::entity Add(const char* name, entt::entity parent)
	{
		const entt::entity entity = TestScene.Create(name);
		TestScene.GetRegistry().emplace<Transform>(entity);
		TestScene.SetParent(entity, parent, false);
		return entity;
	}

	// The main entity after a click
	entt::entity ClickOn(entt::entity hit, PickMode mode = PickMode::Replace, bool partsAtOnce = false)
	{
		Click(TestScene, hit, mode, partsAtOnce, Selected);
		Selected.Update(TestScene);
		return Selected.GetMain();
	}
};

TEST_CASE_FIXTURE(PickingFixture, "Clicks on the same place go from the whole copy to the part")
{
	CHECK(ClickOn(Handle) == House);
	CHECK(ClickOn(Handle) == Door);
	CHECK(ClickOn(Handle) == Handle);
	CHECK(ClickOn(Handle) == House);  // From the top again
	CHECK(Selected.GetCount() == 1);

	// A copy inside of a copy is one of the levels
	CHECK(ClickOn(Bulb) == Lamp);
	CHECK(ClickOn(Bulb) == Bulb);

	// Without a copy, there are no levels
	CHECK(ClickOn(Leaf) == Leaf);
	CHECK(ClickOn(Leaf) == Leaf);
	CHECK(ClickOn(Handle, PickMode::Replace, true) == Handle);
	CHECK(ClickOn(entt::null) == entt::entity(entt::null));
}

TEST_CASE_FIXTURE(PickingFixture, "A click on a neighbor stays at the level")
{
	ClickOn(Handle);
	REQUIRE(ClickOn(Handle) == Door);
	CHECK(ClickOn(Window) == Window);
	CHECK(ClickOn(Bulb) == Lamp);
	CHECK(ClickOn(Leaf) == Leaf);
	CHECK(ClickOn(Window) == House);

	// The door itself, while something below it is selected
	ClickOn(Handle);
	REQUIRE(ClickOn(Handle) == Handle);
	CHECK(ClickOn(Door) == Door);
}

TEST_CASE_FIXTURE(PickingFixture, "Shift adds, and Ctrl adds or removes")
{
	ClickOn(Leaf);
	CHECK(ClickOn(Handle, PickMode::Add) == House);
	CHECK(Selected.GetCount() == 2);
	ClickOn(entt::null, PickMode::Add);  // A miss does not cost the selection
	ClickOn(entt::null, PickMode::Toggle);
	CHECK(Selected.GetCount() == 2);

	CHECK(ClickOn(Bulb, PickMode::Toggle) == Leaf);  // The house was selected there
	CHECK(ClickOn(Bulb, PickMode::Toggle) == House);
	CHECK(ClickOn(Leaf, PickMode::Toggle) == House);
	CHECK(Selected.GetCount() == 1);
}

TEST_CASE_FIXTURE(PickingFixture, "A rectangle selects whole copies")
{
	const std::vector<entt::entity> hits = { entt::null, Handle, Handle, Bulb, entt::null, Leaf };
	SelectAll(TestScene, hits, PickMode::Replace, false, Selected);
	CHECK(Selected.GetCount() == 2);
	CHECK(Selected.Contains(TestScene.GetID(House)));
	SelectAll(TestScene, { Leaf, Window }, PickMode::Toggle, true, Selected);
	CHECK(Selected.GetCount() == 2);
	CHECK(Selected.Contains(TestScene.GetID(Window)));
	CHECK_FALSE(Selected.Contains(TestScene.GetID(Leaf)));
	SelectAll(TestScene, { entt::null }, PickMode::Replace, false, Selected);
	CHECK(Selected.GetCount() == 0);
}

TEST_CASE("A click takes the closest entity around the mouse")
{
	const entt::entity none = entt::null, a = entt::entity(0), b = entt::entity(1);
	PickAnswer answer{ { 10, 20, 3, 3 }, { b, none, none, none, none, a, none, none, none } };
	CHECK(FindNearest(answer, 11, 21) == a);  // One pixel away, b is on the corner
	CHECK(FindNearest(answer, 10, 20) == b);
	answer.Entities.assign(9, none);
	CHECK(FindNearest(answer, 11, 21) == none);
}

TEST_CASE("A box in the world is around a turned object, and around two")
{
	const Bounds box{ glm::vec3(0.0f), glm::vec3(1.0f, 2.0f, 3.0f) };
	const Bounds turned = box.GetWorldBox(Transform(glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(0.0f, glm::radians(90.0f), 0.0f)).GetModelMatrix());
	CHECK(glm::distance(turned.Center, glm::vec3(5.0f, 0.0f, 0.0f)) < 0.001f);
	CHECK(glm::distance(turned.HalfSize, glm::vec3(3.0f, 2.0f, 1.0f)) < 0.001f);

	const Bounds both = Bounds::Join(box, turned);
	CHECK(glm::distance(both.Center, glm::vec3(3.5f, 0.0f, 0.0f)) < 0.001f);
	CHECK(glm::distance(both.HalfSize, glm::vec3(4.5f, 2.0f, 3.0f)) < 0.001f);
}

// Where a point is in the picture, from -1 to 1
static glm::vec3 Project(const EditorCamera& camera, const glm::vec3& point, float aspectRatio)
{
	const glm::vec4 clip = camera.GetCamera(aspectRatio).GetViewProjectionMatrix() * glm::vec4(point, 1.0f);
	return glm::vec3(clip) / clip.w;
}

TEST_CASE("Focus shows the whole box, in any picture")
{
	const Bounds box{ glm::vec3(20.0f, 3.0f, -8.0f), glm::vec3(2.0f, 5.0f, 1.0f) };
	for (const float aspectRatio : { 0.4f, 1.0f, 2.5f })
	{
		EditorCamera camera;
		camera.Options.FocusTime = 0.2f;
		const CameraPlace start = camera.Place;
		camera.Focus(box, aspectRatio);
		CHECK(camera.IsMoving());
		CHECK(camera.Place.Position == start.Position);
		for (int i = 0; i < 10; i++)
			camera.Update({}, 0.03f);
		CHECK_FALSE(camera.IsMoving());
		CHECK(camera.Place.Yaw == start.Yaw);

		const glm::vec3 middle = Project(camera, box.Center, aspectRatio);
		CHECK(glm::length(glm::vec2(middle)) < 0.001f);
		for (int corner = 0; corner < 8; corner++)
		{
			const glm::vec3 side(corner & 1 ? 1.0f : -1.0f, corner & 2 ? 1.0f : -1.0f, corner & 4 ? 1.0f : -1.0f);
			const glm::vec3 seen = Project(camera, box.Center + side * box.HalfSize, aspectRatio);
			CHECK(std::max(std::abs(seen.x), std::abs(seen.y)) < 1.0f);
			CHECK(std::abs(seen.z) < 1.0f);
		}
	}
}

TEST_CASE("Turning around a point keeps its place in the picture and its distance")
{
	EditorCamera camera;
	const glm::vec3 pivot(1.0f, 2.0f, 0.5f);
	const glm::vec3 seen = Project(camera, pivot, 1.5f);
	const float distance = glm::distance(camera.Place.Position, pivot);

	CameraInput input;
	input.Orbiting = true;
	input.Pivot = pivot;
	input.Turn = { 200.0f, -60.0f };
	const glm::vec3 before = camera.Place.Position;
	camera.Update(input, 0.01f);
	CHECK(glm::distance(before, camera.Place.Position) > 1.0f);
	CHECK(glm::distance(Project(camera, pivot, 1.5f), seen) < 0.001f);
	CHECK(glm::distance(camera.Place.Position, pivot) == doctest::Approx(distance));

	// The wheel never gets past the point
	input = {};
	input.Pivot = pivot;
	input.Wheel = 1.0f;
	input.WheelToPivot = true;
	camera.Update(input, 0.01f);
	CHECK(glm::distance(camera.Place.Position, pivot) == doctest::Approx(0.85f * distance));
	input.Wheel = 30.0f;
	camera.Update(input, 0.01f);
	CHECK(glm::distance(Project(camera, pivot, 1.5f).x, seen.x) < 0.01f);
}

TEST_CASE("Moving the camera ends the focus")
{
	EditorCamera camera;
	camera.Focus({ glm::vec3(50.0f), glm::vec3(1.0f) }, 1.0f);
	camera.Update({}, 0.05f);
	CameraInput input;
	input.Shift = { 1.0f, 0.0f };
	camera.Update(input, 0.01f);
	CHECK_FALSE(camera.IsMoving());
}

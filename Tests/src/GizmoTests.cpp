// Tests/src/GizmoTests.cpp
// Chapter 71d: Gizmos — a mouse that takes handles, without a window.

#include <doctest.h>

#include <Core/Gizmo.h>

#include <gtc/constants.hpp>

#include <cmath>

using namespace VizEngine;
using namespace Editor;
using Kind = GizmoHandle::Kind;

static bool IsNear(const glm::vec3& a, const glm::vec3& b, float reach = 0.01f)
{
	return glm::all(glm::lessThan(glm::abs(a - b), glm::vec3(reach)));
}

static bool IsSameRotation(const glm::vec3& a, const glm::vec3& b)
{
	const glm::mat4 first = Transform(glm::vec3(0.0f), a).GetModelMatrix(), second = Transform(glm::vec3(0.0f), b).GetModelMatrix();
	for (int i = 0; i < 3; i++)
	{
		if (!IsNear(first[i], second[i], 1e-4f)) return false;
	}
	return true;
}

// A camera that looks at the origin from the front, the right and above
struct GizmoFixture
{
	Scene TestScene;
	Selection Selected;
	entt::sparse_set Hidden;
	Gizmo Handles;
	GizmoView View;

	GizmoFixture()
	{
		View.Corner = { 100.0f, 50.0f };
		View.Size = { 800.0f, 600.0f };
		View.Camera = Camera(60.0f, 800.0f / 600.0f, 0.1f, 1000.0f);
		LookFrom({ 6.0f, 5.0f, -8.0f });
	}

	void LookFrom(const glm::vec3& place)
	{
		const glm::vec3 way = glm::normalize(-place);
		View.Camera.SetPosition(place);
		View.Camera.SetRotation(std::asin(way.y), std::atan2(way.x, way.z));
	}

	entt::entity Add(const Transform& transform, entt::entity parent = entt::null, bool isSelected = true)
	{
		const entt::entity entity = TestScene.Create("Entity");
		TestScene.GetRegistry().emplace<Transform>(entity, transform);
		TestScene.SetParent(entity, parent, false);
		if (isSelected)
			Selected.Add(TestScene.GetID(entity));
		Update();
		return entity;
	}

	void Update()
	{
		Selected.Update(TestScene);
		Handles.Update(TestScene, Selected, Hidden, View);
	}

	const Transform& Get(entt::entity entity) { return TestScene.GetRegistry().get<Transform>(entity); }
	glm::vec3 GetPlace(entt::entity entity) { return glm::vec3(TestScene.ComputeWorldMatrix(entity)[3]); }

	// Take the handle where this point of the world is, and bring it to another one
	void Drag(GizmoHandle handle, const glm::vec3& from, const glm::vec3& to, bool useSteps = false, int frames = 10)
	{
		Update();
		const glm::vec2 start = *View.ToScreen(from), end = *View.ToScreen(to);
		Handles.Begin(handle, start);
		REQUIRE(Handles.GetDragged() == handle);
		for (int i = 1; i <= frames; i++)
			Handles.Drag(TestScene, View, glm::mix(start, end, static_cast<float>(i) / frames), useSteps);
	}

	bool HasShape(GizmoHandle handle) const
	{
		for (const GizmoShape& shape : Handles.GetShapes())
		{
			if (shape.Handle == handle) return true;
		}
		return false;
	}
};

TEST_CASE_FIXTURE(GizmoFixture, "The mouse is a ray through its point of the screen")
{
	for (const glm::vec3& point : { glm::vec3(0.0f), glm::vec3(1.0f, 2.0f, -3.0f), glm::vec3(-4.0f, 0.5f, 2.0f) })
	{
		const Ray ray = View.GetRay(*View.ToScreen(point));
		CHECK(IsNear(ray.Origin + glm::distance(ray.Origin, point) * ray.Direction, point, 0.001f));
	}
	CHECK(glm::distance(*View.ToScreen(glm::vec3(0.0f)), { 500.0f, 350.0f }) < 0.01f);
	CHECK_FALSE(View.ToScreen(2.0f * View.Camera.GetPosition()));
}

TEST_CASE("Where a ray meets lines and planes")
{
	const Ray down{ { 2.0f, 5.0f, 1.0f }, { 0.0f, -1.0f, 0.0f } };
	CHECK(*MeetLine(down, glm::vec3(0.0f), { 1.0f, 0.0f, 0.0f }) == doctest::Approx(2.0f));  // They pass each other at 1 meter
	CHECK_FALSE(MeetLine(down, glm::vec3(0.0f), { 0.0f, 1.0f, 0.0f }));  // Parallel
	CHECK_FALSE(MeetLine(down, { 0.0f, 6.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }));  // Behind us
	CHECK(IsNear(*MeetPlane(down, glm::vec3(0.0f), { 0.0f, 1.0f, 0.0f }), { 2.0f, 0.0f, 1.0f }));
	CHECK_FALSE(MeetPlane(down, glm::vec3(0.0f), { 1.0f, 0.0f, 0.0f }));
	CHECK_FALSE(MeetPlane(down, { 0.0f, 6.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }));
}

TEST_CASE("Of all angles for a rotation, we get the closest ones")
{
	const float half = glm::half_pi<float>();
	for (const glm::vec3& angles : { glm::vec3(0.0f), glm::vec3(0.3f, 2.0f, -1.0f), glm::vec3(2.0f, 0.5f, 0.2f), glm::vec3(0.1f, 9.0f, -7.0f),
		glm::vec3(half, 0.4f, 0.7f), glm::vec3(-half, 0.4f, 0.7f) })
	{
		CAPTURE(angles.x);
		const glm::mat3 rotation(Transform(glm::vec3(0.0f), angles).GetModelMatrix());
		const glm::vec3 found = GetClosestAngles(rotation, angles + 0.01f * glm::vec3(0.0f, 1.0f, 0.0f));
		CHECK(IsSameRotation(found, angles));
		CHECK(IsNear(found, angles, 0.02f));
		CHECK(GetClosestAngles(rotation, angles) == angles);  // Exactly, or each drag would change all numbers
	}
}

TEST_CASE_FIXTURE(GizmoFixture, "An arrow moves along its axis only")
{
	const entt::entity box = Add(Transform({ 1.0f, 0.0f, 0.5f }));
	const float length = 0.8f * Handles.Options.Size * View.GetMetersPerPixel({ 1.0f, 0.0f, 0.5f });
	const glm::vec3 grip = glm::vec3(1.0f, 0.0f, 0.5f) + glm::vec3(length, 0.0f, 0.0f);
	REQUIRE(Handles.Find(*View.ToScreen(grip)) == GizmoHandle{ Kind::MoveAxis, 0 });
	CHECK_FALSE(Handles.Find({ 110.0f, 60.0f }));

	Drag({ Kind::MoveAxis, 0 }, grip, grip + glm::vec3(2.0f, 0.0f, 0.0f));
	CHECK(Get(box).Position.x == doctest::Approx(3.0f).epsilon(0.001));
	CHECK(Get(box).Position.y == 0.0f);
	CHECK(Get(box).Position.z == 0.5f);
	CHECK(Handles.GetNumbers() == "X 2.00 m");
	CHECK(Handles.GetTrace().size() == 2);

	Handles.Cancel(TestScene);
	CHECK(Get(box) == Transform({ 1.0f, 0.0f, 0.5f }));
	CHECK_FALSE(Handles.GetDragged());
}

TEST_CASE_FIXTURE(GizmoFixture, "A click on a handle changes nothing")
{
	const entt::entity box = Add(Transform({ 0.3f, 0.0f, 0.0f }));
	Handles.Options.OnGrid = true;
	const glm::vec2 mouse = *View.ToScreen({ 1.0f, 0.0f, 0.0f });
	Handles.Begin({ Kind::MoveAxis, 0 }, mouse);
	Handles.Drag(TestScene, View, mouse, true);
	CHECK(Get(box) == Transform({ 0.3f, 0.0f, 0.0f }));
}

TEST_CASE_FIXTURE(GizmoFixture, "Squares move in a plane")
{
	const entt::entity box = Add({});
	Drag({ Kind::MovePlane, 1 }, { 0.5f, 0.0f, 0.5f }, { 2.0f, 0.0f, -1.0f });
	CHECK(IsNear(Get(box).Position, { 1.5f, 0.0f, -1.5f }));
	CHECK(Get(box).Position.y == 0.0f);
	CHECK(Handles.GetNumbers() == "X 1.50  Z -1.50 m");
	Handles.Cancel(TestScene);

	// The one in the middle keeps the distance to the camera
	const float depth = glm::dot(-View.Camera.GetPosition(), View.Camera.GetForward());
	Drag({ Kind::MoveView }, glm::vec3(0.0f), { 1.0f, 1.0f, 0.0f });
	CHECK(glm::length(Get(box).Position) > 1.0f);
	CHECK(glm::dot(Get(box).Position - View.Camera.GetPosition(), View.Camera.GetForward()) == doctest::Approx(depth).epsilon(0.001));
}

TEST_CASE_FIXTURE(GizmoFixture, "Moving in steps")
{
	const entt::entity box = Add(Transform({ 0.2f, 0.0f, 0.0f }));
	Drag({ Kind::MoveAxis, 0 }, { 1.0f, 0.0f, 0.0f }, { 2.6f, 0.0f, 0.0f }, true);
	CHECK(Get(box).Position.x == doctest::Approx(1.7f));  // 1.6 are 3 steps of 0.5
	Handles.Cancel(TestScene);

	Handles.Options.OnGrid = true;
	Drag({ Kind::MoveAxis, 0 }, { 1.0f, 0.0f, 0.0f }, { 2.6f, 0.0f, 0.0f }, true);
	CHECK(Get(box).Position.x == doctest::Approx(2.0f));  // 1.8 is closest to 2
}

TEST_CASE_FIXTURE(GizmoFixture, "Below a parent, the way is still the one of the mouse")
{
	const entt::entity parent = Add(Transform({ 1.0f, 0.0f, 0.0f }, { 0.0f, 0.7f, 0.0f }, { 2.0f, 1.0f, 0.5f }), entt::null, false);
	const entt::entity child = Add(Transform({ 0.5f, 0.0f, 0.5f }), parent);
	const glm::vec3 before = GetPlace(child);
	Drag({ Kind::MoveAxis, 0 }, before + glm::vec3(0.5f, 0.0f, 0.0f), before + glm::vec3(1.5f, 0.0f, 0.0f));
	CHECK(IsNear(GetPlace(child), before + glm::vec3(1.0f, 0.0f, 0.0f)));
	Handles.End();

	// The own axes are the ones that we see
	Handles.Options.Axes = GizmoOptions::Own;
	const glm::vec3 place = GetPlace(child), axis(std::cos(0.7f), 0.0f, -std::sin(0.7f));
	Drag({ Kind::MoveAxis, 0 }, place + 0.5f * axis, place + 1.5f * axis);
	CHECK(IsNear(GetPlace(child), place + axis));
	Handles.End();

	// A quarter turn: x of the world is z of the parent, and nothing else changes
	TestScene.GetRegistry().get<Transform>(parent) = Transform({}, { 0.0f, glm::half_pi<float>(), 0.0f });
	TestScene.GetRegistry().get<Transform>(child) = {};
	Handles.Options.Axes = GizmoOptions::World;
	Drag({ Kind::MoveAxis, 0 }, { 0.5f, 0.0f, 0.0f }, { 1.5f, 0.0f, 0.0f });
	CHECK(Get(child).Position.x == 0.0f);
	CHECK(Get(child).Position.y == 0.0f);
	CHECK(Get(child).Position.z == doctest::Approx(1.0f).epsilon(0.001));
	Handles.End();

	// Into a flat space, there is no way
	TestScene.GetRegistry().get<Transform>(parent).Scale.x = 0.0f;
	Update();
	CHECK(Handles.GetShapes().empty());
}

TEST_CASE_FIXTURE(GizmoFixture, "What has no handles")
{
	const entt::entity box = Add({});
	CHECK_FALSE(Handles.GetShapes().empty());
	Hidden.push(box);
	Update();
	CHECK(Handles.GetShapes().empty());
	Hidden.clear();

	Handles.Options.Tool = GizmoOptions::Select;
	Update();
	CHECK(Handles.GetShapes().empty());
	Handles.Options.Tool = GizmoOptions::Move;

	// One pixel would be many meters along an axis that points at us
	LookFrom({ 0.5f, 0.3f, -10.0f });
	Update();
	CHECK(HasShape({ Kind::MoveAxis, 0 }));
	CHECK_FALSE(HasShape({ Kind::MoveAxis, 2 }));
	CHECK(HasShape({ Kind::MovePlane, 2 }));
	CHECK_FALSE(HasShape({ Kind::MovePlane, 0 }));

	View.Camera.SetPosition({ 0.0f, 0.0f, 5.0f });  // Behind the camera
	View.Camera.SetRotation(0.0f, 0.0f);
	Update();
	CHECK(Handles.GetShapes().empty());
}

TEST_CASE_FIXTURE(GizmoFixture, "At the horizon, the last good place stays")
{
	const entt::entity box = Add({});
	Handles.Begin({ Kind::MovePlane, 1 }, *View.ToScreen({ 0.5f, 0.0f, 0.5f }));
	Handles.Drag(TestScene, View, *View.ToScreen({ 1.5f, 0.0f, 0.5f }), false);
	CHECK(IsNear(Get(box).Position, { 1.0f, 0.0f, 0.0f }));
	View.Camera.SetRotation(0.5f, 0.0f);  // Into the sky
	Handles.Drag(TestScene, View, { 500.0f, 350.0f }, false);
	CHECK(IsNear(Get(box).Position, { 1.0f, 0.0f, 0.0f }));
}

TEST_CASE_FIXTURE(GizmoFixture, "A ring turns around its axis, also further than half a turn")
{
	Handles.Options.Tool = GizmoOptions::Turn;
	const entt::entity box = Add(Transform({}, { 0.0f, 0.2f, 0.0f }));
	Handles.Begin({ Kind::TurnAxis, 1 }, *View.ToScreen({ 1.0f, 0.0f, 0.0f }));
	const auto turnTo = [&](float degrees, bool useSteps = false)
	{
		const float angle = glm::radians(degrees);  // Around y, x goes to -z
		Handles.Drag(TestScene, View, *View.ToScreen({ std::cos(angle), 0.0f, -std::sin(angle) }), useSteps);
	};
	turnTo(50.0f);
	CHECK(Get(box).Rotation.y == doctest::Approx(0.2f + glm::radians(50.0f)).epsilon(0.001));
	CHECK(Get(box).Rotation.x == 0.0f);
	CHECK(Get(box).Rotation.z == 0.0f);
	CHECK(Get(box).Position == glm::vec3(0.0f));
	CHECK(Get(box).Scale == glm::vec3(1.0f));
	turnTo(50.0f, true);
	CHECK(Handles.GetNumbers() == "45.0\xC2\xB0");

	for (float degrees = 60.0f; degrees <= 400.0f; degrees += 20.0f)
		turnTo(degrees);
	CHECK(Get(box).Rotation.y == doctest::Approx(0.2f + glm::radians(400.0f)).epsilon(0.001));
	Handles.Cancel(TestScene);
	CHECK(Get(box) == Transform({}, { 0.0f, 0.2f, 0.0f }));
}

TEST_CASE_FIXTURE(GizmoFixture, "From the side, a ring is a line")
{
	Handles.Options.Tool = GizmoOptions::Turn;
	LookFrom({ 0.0f, 0.5f, -10.0f });
	const entt::entity box = Add({});
	const float radius = Handles.Options.Size * View.GetMetersPerPixel(glm::vec3(0.0f));
	const glm::vec2 start = *View.ToScreen({ 0.0f, 0.0f, -radius });
	Handles.Begin({ Kind::TurnAxis, 1 }, start);
	REQUIRE(Handles.GetDragged());
	Handles.Drag(TestScene, View, start + glm::vec2(Handles.Options.Size, 0.0f), false);  // About as far as the radius
	CHECK(std::abs(Get(box).Rotation.y) == doctest::Approx(1.0f).epsilon(0.1));
	CHECK(Get(box).Rotation.x == 0.0f);
}

TEST_CASE_FIXTURE(GizmoFixture, "Turning below a parent")
{
	Handles.Options.Tool = GizmoOptions::Turn;
	const entt::entity parent = Add(Transform({}, { 0.5f, 0.3f, 0.0f }, glm::vec3(2.0f)), entt::null, false);
	const entt::entity child = Add(Transform({}, { 0.1f, 0.0f, 0.4f }), parent);
	const glm::mat3 before = glm::mat3(TestScene.ComputeWorldMatrix(child)) / 2.0f;
	Handles.Begin({ Kind::TurnAxis, 1 }, *View.ToScreen({ 1.0f, 0.0f, 0.0f }));
	Handles.Drag(TestScene, View, *View.ToScreen({ 0.0f, 0.0f, -1.0f }), false);
	const glm::mat3 after = glm::mat3(TestScene.ComputeWorldMatrix(child)) / 2.0f;
	const glm::mat3 turn(glm::rotate(glm::mat4(1.0f), glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f)));
	for (int i = 0; i < 3; i++)
		CHECK(IsNear(after[i], turn * before[i]));
}

TEST_CASE_FIXTURE(GizmoFixture, "The middle of several entities")
{
	Handles.Options.Tool = GizmoOptions::Turn;
	const entt::entity left = Add(Transform({ -1.0f, 0.0f, 0.0f })), right = Add(Transform({ 1.0f, 0.0f, 0.0f }));
	const auto turn = [&](const glm::vec3& middle)
	{
		Update();
		Handles.Begin({ Kind::TurnAxis, 1 }, *View.ToScreen(middle + glm::vec3(1.0f, 0.0f, 0.0f)));
		Handles.Drag(TestScene, View, *View.ToScreen(middle + glm::vec3(0.0f, 0.0f, -1.0f)), false);  // 90 degrees
		CHECK(Get(left).Rotation.y == doctest::Approx(glm::half_pi<float>()).epsilon(0.001));
		CHECK(Get(right).Rotation.y == doctest::Approx(glm::half_pi<float>()).epsilon(0.001));
	};
	turn(glm::vec3(0.0f));
	CHECK(IsNear(Get(left).Position, { 0.0f, 0.0f, 1.0f }));
	CHECK(IsNear(Get(right).Position, { 0.0f, 0.0f, -1.0f }));
	Handles.Cancel(TestScene);

	Handles.Options.Middle = GizmoOptions::Each;
	turn(Get(right).Position);
	CHECK(Get(left).Position == glm::vec3(-1.0f, 0.0f, 0.0f));
	CHECK(Get(right).Position == glm::vec3(1.0f, 0.0f, 0.0f));
	Handles.Cancel(TestScene);

	Handles.Options.Middle = GizmoOptions::Main;
	turn(Get(right).Position);
	CHECK(IsNear(Get(left).Position, { 1.0f, 0.0f, 2.0f }));
	CHECK(Get(right).Position == glm::vec3(1.0f, 0.0f, 0.0f));
}

TEST_CASE_FIXTURE(GizmoFixture, "A child of a selected entity moves only once")
{
	const entt::entity parent = Add({});
	const entt::entity child = Add(Transform({ 1.0f, 0.0f, 0.0f }), parent);
	Drag({ Kind::MoveAxis, 0 }, { 0.5f, 0.0f, 0.0f }, { 1.5f, 0.0f, 0.0f });
	CHECK(IsNear(Get(parent).Position, { 1.0f, 0.0f, 0.0f }));
	CHECK(Get(child) == Transform({ 1.0f, 0.0f, 0.0f }));
}

TEST_CASE_FIXTURE(GizmoFixture, "Scaling along the own axes")
{
	Handles.Options.Tool = GizmoOptions::Scale;
	const entt::entity box = Add(Transform({}, { 0.0f, 0.5f, 0.0f }, { 1.0f, 2.0f, 3.0f }));
	const glm::vec3 axis(std::cos(0.5f), 0.0f, -std::sin(0.5f));
	Drag({ Kind::ScaleAxis, 0 }, axis, 1.54f * axis);
	CHECK(IsNear(Get(box).Scale, { 1.54f, 2.0f, 3.0f }));
	CHECK(Get(box).Rotation == glm::vec3(0.0f, 0.5f, 0.0f));
	CHECK(Handles.GetNumbers() == "154 %");
	Handles.Cancel(TestScene);
	Drag({ Kind::ScaleAxis, 0 }, axis, 1.54f * axis, true);
	CHECK(Get(box).Scale.x == doctest::Approx(1.5f));
	Handles.Cancel(TestScene);

	Drag({ Kind::ScaleAxis, 0 }, axis, -axis);  // Not to 0, and not to the other side
	CHECK(Get(box).Scale.x > 0.0f);
	CHECK(Get(box).Scale.x < 0.01f);
	Handles.Cancel(TestScene);

	const glm::vec2 middle = *View.ToScreen(glm::vec3(0.0f));
	Handles.Begin({ Kind::ScaleAll }, middle);
	Handles.Drag(TestScene, View, middle + glm::vec2(Handles.Options.Size, 0.0f), false);
	CHECK(IsNear(Get(box).Scale, { 2.0f, 4.0f, 6.0f }));
}

TEST_CASE_FIXTURE(GizmoFixture, "Several entities grow away from their middle")
{
	Handles.Options.Tool = GizmoOptions::Scale;
	const entt::entity left = Add(Transform({ -1.0f, 0.0f, 0.0f })), right = Add(Transform({ 1.0f, 1.0f, 0.0f }));
	const glm::vec3 middle(0.0f, 0.5f, 0.0f);
	Drag({ Kind::ScaleAxis, 0 }, middle + glm::vec3(1.0f, 0.0f, 0.0f), middle + glm::vec3(2.0f, 0.0f, 0.0f));
	CHECK(IsNear(Get(left).Position, { -2.0f, 0.0f, 0.0f }));
	CHECK(IsNear(Get(right).Position, { 2.0f, 1.0f, 0.0f }));
	CHECK(IsNear(Get(right).Scale, { 2.0f, 1.0f, 1.0f }));
}

TEST_CASE_FIXTURE(GizmoFixture, "An entity that is gone during a drag")
{
	const entt::entity box = Add({});
	Handles.Begin({ Kind::MoveAxis, 0 }, *View.ToScreen({ 0.5f, 0.0f, 0.0f }));
	TestScene.Remove(box);
	Handles.Drag(TestScene, View, { 400.0f, 300.0f }, false);
	Update();
	CHECK_FALSE(Handles.GetDragged());
}

TEST_CASE_FIXTURE(GizmoFixture, "All at once: arrows, rings and boxes can be taken")
{
	Handles.Options.Tool = GizmoOptions::All;
	Add({});
	const float size = Handles.Options.Size * View.GetMetersPerPixel(glm::vec3(0.0f));
	CHECK(Handles.Find(*View.ToScreen({ 1.25f * size, 0.0f, 0.0f })) == GizmoHandle{ Kind::MoveAxis, 0 });
	CHECK(Handles.Find(*View.ToScreen({ 0.75f * size, 0.0f, 0.0f })) == GizmoHandle{ Kind::ScaleAxis, 0 });
	CHECK(Handles.Find(*View.ToScreen({ 0.7f * size, 0.0f, -0.7f * size })) == GizmoHandle{ Kind::TurnAxis, 1 });
	CHECK(Handles.Find(*View.ToScreen(glm::vec3(0.0f))) == GizmoHandle{ Kind::ScaleAll });
}

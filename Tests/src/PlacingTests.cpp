// Tests/src/PlacingTests.cpp
// Chapter 71e: Placing — rays that meet triangles, objects that stand on them, and typed numbers.

#include <doctest.h>

#include <Core/Surfaces.h>

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Mesh.h>

#include <gtc/constants.hpp>
#include <gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <deque>

using namespace VizEngine;
using namespace Editor;
using Kind = GizmoHandle::Kind;

static bool IsNear(const glm::vec3& a, const glm::vec3& b, float reach = 0.001f)
{
	return glm::all(glm::lessThan(glm::abs(a - b), glm::vec3(reach)));
}

// A square of 2 m around the origin, in the plane of x and z
static Triangles MakeSquare()
{
	return { { { -1, 0, -1 }, { 1, 0, -1 }, { 1, 0, 1 }, { -1, 0, 1 } }, { 0, 1, 2, 0, 2, 3 } };
}

static std::vector<glm::vec3> MakeCorners(const glm::vec3& center, const glm::vec3& half)
{
	std::vector<glm::vec3> corners;
	for (int i = 0; i < 8; i++)
		corners.push_back(center + half * glm::vec3(i & 1 ? 1.0f : -1.0f, i & 2 ? 1.0f : -1.0f, i & 4 ? 1.0f : -1.0f));
	return corners;
}

// ----- Triangles -----

TEST_CASE("A ray meets a triangle from both sides, but not behind itself")
{
	const Triangles square = MakeSquare();
	const auto above = square.Meet({ 0.5f, 3.0f, 0.2f }, { 0.0f, -1.0f, 0.0f });
	REQUIRE(above);
	CHECK(above->Distance == doctest::Approx(3.0f));
	CHECK(std::abs(above->Normal.y) == doctest::Approx(1.0f));
	CHECK(square.Meet({ 0.5f, -3.0f, 0.2f }, { 0.0f, 1.0f, 0.0f }));
	CHECK(square.Meet({ 0.5f, 3.0f, 0.2f }, { 0.0f, -2.0f, 0.0f })->Distance == doctest::Approx(1.5f));  // In lengths of the direction
	CHECK_FALSE(square.Meet({ 0.5f, 3.0f, 0.2f }, { 0.0f, 1.0f, 0.0f }));
	CHECK_FALSE(square.Meet({ 1.5f, 3.0f, 0.2f }, { 0.0f, -1.0f, 0.0f }));
	CHECK_FALSE(square.Meet({ 0.0f, 3.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }));
}

TEST_CASE("Triangles with a wrong index are left out")
{
	const auto at = [](float x, float z) { return Vertex(glm::vec3(x, 0.0f, z), glm::vec3(0.0f), glm::vec4(1.0f), glm::vec2(0.0f)); };
	const Triangles triangles = Triangles::FromVertices({ at(0, 0), at(1, 0), at(0, 1) }, { 0, 1, 2, 0, 1, 7, 0, 1 });
	CHECK(triangles.Points.size() == 3);
	CHECK(triangles.Indices == std::vector<unsigned int>{ 0, 1, 2 });
}

// ----- Surfaces -----

struct PlacingFixture
{
	std::deque<Triangles> Shapes;  // The finder keeps pointers
	SurfaceFinder Finder;

	void Add(const glm::mat4& world)
	{
		Shapes.push_back(MakeSquare());
		Finder.Add(Shapes.back(), Bounds{ glm::vec3(0.0f), { 1.0f, 0.0f, 1.0f } }, world);
	}
	void AddFloor(float height, const glm::vec3& place = glm::vec3(0.0f), float size = 1.0f)
	{
		Add(glm::scale(glm::translate(glm::mat4(1.0f), place + glm::vec3(0.0f, height, 0.0f)), glm::vec3(size, 1.0f, size)));
	}
};

TEST_CASE_FIXTURE(PlacingFixture, "The nearest surface counts, with its direction towards us")
{
	AddFloor(0.0f, glm::vec3(0.0f), 10.0f);
	AddFloor(1.0f);
	const auto table = Finder.Find({ { 0.5f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } });
	REQUIRE(table);
	CHECK(IsNear(table->Point, { 0.5f, 1.0f, 0.0f }));
	CHECK(IsNear(table->Normal, { 0.0f, 1.0f, 0.0f }));
	CHECK(IsNear(Finder.Find({ { 3.0f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } })->Point, { 3.0f, 0.0f, 0.0f }));
	CHECK(IsNear(Finder.Find({ { 0.5f, 0.5f, 0.0f }, { 0.0f, 1.0f, 0.0f } })->Normal, { 0.0f, -1.0f, 0.0f }));  // From below
	CHECK_FALSE(Finder.Find({ { 0.5f, 5.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } }));
}

TEST_CASE_FIXTURE(PlacingFixture, "Place and direction are right on an object with an uneven scale")
{
	// Turned by 45 degrees, then flattened to half of its height: a slope of 1 to 2
	Add(glm::scale(glm::mat4(1.0f), { 1.0f, 0.5f, 1.0f }) * glm::rotate(glm::mat4(1.0f), glm::radians(45.0f), { 0.0f, 0.0f, 1.0f }));
	const auto slope = Finder.Find({ { 0.4f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } });
	REQUIRE(slope);
	CHECK(IsNear(slope->Point, { 0.4f, 0.2f, 0.0f }));
	CHECK(IsNear(slope->Normal, glm::normalize(glm::vec3(-1.0f, 2.0f, 0.0f))));

	Add(glm::scale(glm::mat4(1.0f), { 1.0f, 0.0f, 1.0f }));  // No inverse, so it is not there
	CHECK(IsNear(Finder.Find({ { 0.4f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } })->Point, { 0.4f, 0.2f, 0.0f }));
}

TEST_CASE_FIXTURE(PlacingFixture, "An object falls until its box stands")
{
	AddFloor(0.0f, glm::vec3(0.0f), 10.0f);
	CHECK(*GetFall(Finder, MakeCorners({ 0.0f, 4.0f, 0.0f }, glm::vec3(0.5f))) == doctest::Approx(-3.5f));
	CHECK(*GetFall(Finder, MakeCorners({ 0.0f, 0.2f, 0.0f }, glm::vec3(0.5f))) == doctest::Approx(0.3f));  // Sunk a little
	CHECK(*GetFall(Finder, { { 0.0f, 2.0f, 0.0f } }) == doctest::Approx(-2.0f));                           // Without a mesh
	CHECK(*GetFall(Finder, { { 0.0f, 0.0f, 0.0f } }) == doctest::Approx(0.0f));
	CHECK_FALSE(GetFall(Finder, MakeCorners({ 20.0f, 4.0f, 0.0f }, glm::vec3(0.5f))));

	// Only its edge is above the table
	AddFloor(1.0f);
	CHECK(*GetFall(Finder, MakeCorners({ 1.4f, 4.0f, 0.0f }, glm::vec3(0.5f))) == doctest::Approx(-2.5f));
}

// ----- The handles on a surface -----

struct GizmoPlacingFixture
{
	Scene TestScene;
	Selection Selected;
	entt::sparse_set Hidden;
	Gizmo Handles;
	GizmoView View;
	static constexpr GizmoHandle Middle{ Kind::MoveView, 0 };

	GizmoPlacingFixture()
	{
		View.Size = { 800.0f, 600.0f };
		View.Camera = Camera(60.0f, 800.0f / 600.0f, 0.1f, 1000.0f);
		const glm::vec3 place(6.0f, 5.0f, -8.0f), way = glm::normalize(-place);
		View.Camera.SetPosition(place);
		View.Camera.SetRotation(std::asin(way.y), std::atan2(way.x, way.z));
		Handles.Options.Surfaces = true;
	}

	entt::entity Add(const Transform& transform, entt::entity parent = entt::null, bool isSelected = true)
	{
		const entt::entity entity = TestScene.Create("Entity");
		TestScene.GetRegistry().emplace<Transform>(entity, transform);
		TestScene.SetParent(entity, parent, false);
		if (isSelected)
			Selected.Add(TestScene.GetID(entity));
		return entity;
	}

	void Begin(const GizmoHandle& handle, const std::vector<glm::vec3>& corners = {})
	{
		Selected.Update(TestScene);
		Handles.Update(TestScene, Selected, Hidden, View);
		const float size = Handles.Options.Size * View.GetMetersPerPixel(glm::vec3(0.0f));
		Handles.Begin(handle, *View.ToScreen(handle.What == Kind::MoveView ? glm::vec3(0.0f) : glm::vec3(size, 0.0f, 0.0f)), corners);
		REQUIRE(Handles.GetDragged() == handle);
	}

	void Move(const std::optional<Surface>& surface = {}, bool useSteps = false)
	{
		Handles.Drag(TestScene, View, { 300.0f, 200.0f }, useSteps, surface);
	}

	void Type(const char* text)
	{
		for (; *text; text++)
			Handles.Type(*text);
		Move();
	}

	glm::vec3 GetPlace(entt::entity entity) { return glm::vec3(TestScene.ComputeWorldMatrix(entity)[3]); }
	glm::vec3 GetUp(entt::entity entity) { return glm::normalize(glm::vec3(TestScene.ComputeWorldMatrix(entity)[1])); }
};

TEST_CASE_FIXTURE(GizmoPlacingFixture, "The box touches floors, walls and ceilings")
{
	const entt::entity box = Add(Transform());
	Begin(Middle, MakeCorners(glm::vec3(0.0f), { 0.5f, 1.0f, 0.25f }));
	CHECK(Handles.NeedsSurface());
	Move(Surface{ { 3.0f, 2.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } });
	CHECK(IsNear(GetPlace(box), { 3.0f, 3.0f, 1.0f }));
	Move(Surface{ { 3.0f, 2.0f, 1.0f }, { 0.0f, -1.0f, 0.0f } });
	CHECK(IsNear(GetPlace(box), { 3.0f, 1.0f, 1.0f }));
	Move(Surface{ { 3.0f, 2.0f, 1.0f }, { -1.0f, 0.0f, 0.0f } });
	CHECK(IsNear(GetPlace(box), { 2.5f, 2.0f, 1.0f }));
	Move(Surface{ { 3.0f, -0.999f, 1.0f }, { 0.0f, 1.0f, 0.0f } });
	CHECK(Handles.GetNumbers() == "X 3.00  Y 0.00  Z 1.00 m");
	Move(Surface{ { 3.0f, -1.001f, 1.0f }, { 0.0f, 1.0f, 0.0f } });
	CHECK(Handles.GetNumbers() == "X 3.00  Y 0.00  Z 1.00 m");  // Not -0.00
	Move(Surface{ { 3.0f, 2.0f, 1.0f }, { -1.0f, 0.0f, 0.0f } });
	Move();  // Nothing below the mouse
	CHECK(IsNear(GetPlace(box), { 2.5f, 2.0f, 1.0f }));

	Handles.Options.Distance = 0.1f;
	Handles.Options.Touching = GizmoOptions::Pivot;
	Move(Surface{ { 3.0f, 2.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } });
	CHECK(IsNear(GetPlace(box), { 3.0f, 2.1f, 1.0f }));
	Handles.Cancel(TestScene);
	CHECK(IsNear(GetPlace(box), glm::vec3(0.0f)));
}

TEST_CASE_FIXTURE(GizmoPlacingFixture, "Below a turned and scaled parent, the place is still that of the world")
{
	const entt::entity parent = Add(Transform({ 1.0f, 0.0f, 0.0f }, { 0.3f, 1.0f, 0.2f }, glm::vec3(2.0f)), entt::null, false);
	const entt::entity child = Add(Transform({ 0.0f, 1.0f, 0.0f }), parent);
	Handles.Options.TurnToSurface = true;
	Begin(Middle);
	Move(Surface{ { 3.0f, 2.0f, 1.0f }, { 0.0f, 1.0f, 0.0f } });
	CHECK(IsNear(GetPlace(child), { 3.0f, 2.0f, 1.0f }));
	CHECK(IsNear(GetUp(child), { 0.0f, 1.0f, 0.0f }));
}

TEST_CASE_FIXTURE(GizmoPlacingFixture, "The Y axis can point away from the surface")
{
	const entt::entity box = Add(Transform());
	const entt::entity other = Add(Transform({ 1.0f, 0.0f, 0.0f }));
	Selected.Remove(TestScene.GetID(box));
	Selected.Add(TestScene.GetID(box));  // The main one
	Handles.Options.Middle = GizmoOptions::Main;
	Handles.Options.TurnToSurface = true;
	Begin(Middle, MakeCorners(glm::vec3(0.0f), { 0.5f, 1.0f, 0.25f }));
	for (const glm::vec3& normal : { glm::vec3(-1.0f, 0.0f, 0.0f), glm::normalize(glm::vec3(1.0f, 2.0f, 0.5f)), glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f) })
	{
		CAPTURE(normal.x);
		CAPTURE(normal.y);
		Move(Surface{ { 3.0f, 2.0f, 1.0f }, normal });
		CHECK(IsNear(GetUp(box), normal));
		CHECK(IsNear(GetPlace(box), glm::vec3(3.0f, 2.0f, 1.0f) + normal));  // 1 m is half of its height
		CHECK(glm::distance(GetPlace(box), GetPlace(other)) == doctest::Approx(1.0f));  // One group
	}
	CHECK(TestScene.GetRegistry().get<Transform>(box).Rotation == glm::vec3(0.0f));  // Back to the start, exactly
}

TEST_CASE_FIXTURE(GizmoPlacingFixture, "Steps stay on a slope")
{
	const entt::entity box = Add(Transform());
	Handles.Options.MoveStep = 0.5f;
	Begin(Middle);
	const glm::vec3 normal = glm::normalize(glm::vec3(-1.0f, 2.0f, 0.0f)), point(1.1f, 0.55f, 2.3f);
	Move(Surface{ point, normal }, true);
	CHECK(IsNear(GetPlace(box), { 1.0f, 0.5f, 2.5f }));
	CHECK(glm::dot(GetPlace(box) - point, normal) == doctest::Approx(0.0f));
}

// ----- Typed numbers -----

TEST_CASE_FIXTURE(GizmoPlacingFixture, "A typed number takes the place of the mouse")
{
	const entt::entity box = Add(Transform());
	Begin({ Kind::MoveAxis, 0 });
	Type("2.5");
	CHECK(IsNear(GetPlace(box), { 2.5f, 0.0f, 0.0f }));
	CHECK(Handles.GetNumbers() == "X 2.5| m");
	Type("*");  // Not complete yet
	CHECK(IsNear(GetPlace(box), { 2.5f, 0.0f, 0.0f }));
	Type("2");
	CHECK(IsNear(GetPlace(box), { 5.0f, 0.0f, 0.0f }));
	Type("x");  // No letters
	CHECK(Handles.GetNumbers() == "X 2.5*2| m");
	for (int i = 0; i < 6; i++)
		Handles.EraseLetter();
	CHECK_FALSE(Handles.IsTyping());
	Move();
	CHECK_FALSE(IsNear(GetPlace(box), { 5.0f, 0.0f, 0.0f }));  // The mouse again
}

TEST_CASE_FIXTURE(GizmoPlacingFixture, "Tab goes to the next free axis")
{
	const entt::entity box = Add(Transform());
	Begin({ Kind::MovePlane, 1 });
	Type("-1");
	Handles.TypeNextAxis();
	Type("3");
	CHECK(IsNear(GetPlace(box), { -1.0f, 0.0f, 3.0f }));
	CHECK(Handles.GetNumbers() == "X -1.00  Z 3| m");
	Handles.TypeNextAxis();
	Type("5");
	CHECK(IsNear(GetPlace(box), { -15.0f, 0.0f, 3.0f }));
	Handles.End();

	// The square in the middle has all three. Typing comes before the surface
	Handles.Options.Surfaces = true;
	const glm::vec3 before = GetPlace(box);
	Begin(Middle);
	Handles.TypeNextAxis();
	Type("4");
	CHECK_FALSE(Handles.NeedsSurface());
	CHECK(IsNear(GetPlace(box), before + glm::vec3(0.0f, 4.0f, 0.0f)));
}

TEST_CASE_FIXTURE(GizmoPlacingFixture, "Angles and factors can be typed too")
{
	const entt::entity box = Add(Transform());
	Handles.Options.Tool = GizmoOptions::Turn;
	Begin({ Kind::TurnAxis, 1 });
	Type("90");
	CHECK(TestScene.GetRegistry().get<Transform>(box).Rotation.y == doctest::Approx(glm::half_pi<float>()));
	Handles.Cancel(TestScene);

	Handles.Options.Tool = GizmoOptions::Scale;
	Begin({ Kind::ScaleAxis, 0 });
	Type("0");
	CHECK(IsNear(TestScene.GetRegistry().get<Transform>(box).Scale, glm::vec3(1.0f)));
	Type(".5");
	CHECK(IsNear(TestScene.GetRegistry().get<Transform>(box).Scale, { 0.5f, 1.0f, 1.0f }));
	CHECK(Handles.GetNumbers() == "0.5| = 50 %");
}

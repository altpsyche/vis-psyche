// Tests/src/DebugDrawTests.cpp
// Chapter 61: Debug Drawing — the shapes consist of the right lines. Works without OpenGL.

#include <doctest.h>

#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/DebugDraw.h>
#include <VizEngine/Renderer/EntityShapes.h>
#include <VizEngine/Renderer/RenderView.h>

#include <gtc/matrix_transform.hpp>

using VizEngine::DebugDraw;

static const glm::vec4 White(1.0f);

// True if a line starts or ends there
static bool HasPoint(const glm::vec3& point, const std::vector<VizEngine::DebugLine>& lines = DebugDraw::GetLines())
{
	const float tolerance = 0.01f;
	for (const auto& line : lines)
	{
		if (glm::distance(glm::vec3(line.From), point) < tolerance || glm::distance(glm::vec3(line.To), point) < tolerance)
			return true;
	}
	return false;
}

TEST_CASE("Lines stay until Clear")
{
	DebugDraw::Clear();
	DebugDraw::Line(glm::vec3(0.0f), glm::vec3(1.0f), White);
	DebugDraw::Line(glm::vec3(0.0f), glm::vec3(2.0f), White);
	CHECK(DebugDraw::GetLines().size() == 2);

	DebugDraw::Clear();
	CHECK(DebugDraw::GetLines().empty());
}

TEST_CASE("A box has 12 edges and follows its matrix")
{
	DebugDraw::Clear();
	glm::mat4 matrix = glm::translate(glm::mat4(1.0f), glm::vec3(10.0f, 0.0f, 0.0f));
	matrix = glm::rotate(matrix, glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	matrix = glm::scale(matrix, glm::vec3(2.0f, 4.0f, 6.0f));
	DebugDraw::Box(matrix, White);

	// The turn puts the long side along X
	const auto& lines = DebugDraw::GetLines();
	REQUIRE(lines.size() == 12);
	for (float x : { 7.0f, 13.0f })
		for (float y : { -2.0f, 2.0f })
			for (float z : { -1.0f, 1.0f })
				CHECK(HasPoint(glm::vec3(x, y, z)));

	// Four edges in each direction, and no diagonals
	float sum = 0.0f;
	for (const auto& line : lines)
		sum += glm::distance(line.From, line.To);
	CHECK(sum == doctest::Approx(4.0f * (2.0f + 4.0f + 6.0f)));
}

TEST_CASE("Every point of a sphere has the distance of its radius")
{
	DebugDraw::Clear();
	const glm::vec3 center(1.0f, 2.0f, 3.0f);
	DebugDraw::Sphere(center, 8.0f, White);

	CHECK(DebugDraw::GetLines().size() == 96);
	for (const auto& line : DebugDraw::GetLines())
	{
		CHECK(glm::distance(glm::vec3(line.From), center) == doctest::Approx(8.0f));
		CHECK(glm::distance(glm::vec3(line.To), center) == doctest::Approx(8.0f));
	}
}

TEST_CASE("The frustum of a camera lies between its near and its far plane")
{
	DebugDraw::Clear();
	// Looks along +Z from (0, 0, 5). 90 degrees: at the distance d, the view is 2 * d high
	VizEngine::Camera camera(90.0f, 2.0f, 1.0f, 10.0f);
	camera.SetWorldMatrix(glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, 5.0f)));
	DebugDraw::Frustum(camera.GetViewProjectionMatrix(), White);

	CHECK(DebugDraw::GetLines().size() == 12);
	CHECK(HasPoint(glm::vec3(2.0f, 1.0f, 6.0f)));
	CHECK(HasPoint(glm::vec3(-2.0f, -1.0f, 6.0f)));
	CHECK(HasPoint(glm::vec3(20.0f, 10.0f, 15.0f)));
	CHECK(HasPoint(glm::vec3(-20.0f, 10.0f, 15.0f)));
}

TEST_CASE("Axes ignore the scale, and leave out a direction that has none")
{
	DebugDraw::Clear();
	DebugDraw::Axes(glm::scale(glm::mat4(1.0f), glm::vec3(5.0f, 0.1f, 0.0f)));

	CHECK(DebugDraw::GetLines().size() == 2);
	CHECK(HasPoint(glm::vec3(1.0f, 0.0f, 0.0f)));
	CHECK(HasPoint(glm::vec3(0.0f, 1.0f, 0.0f)));
}

TEST_CASE("An arrow can point in every direction, but not nowhere")
{
	for (const glm::vec3& direction : { glm::vec3(0.0f, 5.0f, 0.0f), glm::vec3(0.0f, -5.0f, 0.0f), glm::vec3(5.0f, 0.0f, 0.0f) })
	{
		DebugDraw::Clear();
		DebugDraw::Arrow(glm::vec3(0.0f), direction, White);
		REQUIRE(DebugDraw::GetLines().size() == 5);
		for (const auto& line : DebugDraw::GetLines())
			CHECK(glm::length(line.To) > 0.0f);  // False for NaN
	}

	DebugDraw::Clear();
	DebugDraw::Arrow(glm::vec3(1.0f), glm::vec3(1.0f), White);
	CHECK(DebugDraw::GetLines().empty());
}

TEST_CASE("Which entities have a shape")
{
	DebugDraw::Clear();
	VizEngine::Scene scene;
	auto& registry = scene.GetRegistry();

	const entt::entity lamp = scene.Create("Lamp");
	registry.emplace<VizEngine::Transform>(lamp).Position = glm::vec3(0.0f, 3.0f, 0.0f);
	registry.emplace<VizEngine::PointLight>(lamp).Range = 8.0f;
	registry.emplace<VizEngine::MeshRenderer>(lamp);

	const entt::entity eye = scene.Create("Eye");
	const entt::entity camera = scene.Create("Camera");
	for (entt::entity entity : { eye, camera })
	{
		registry.emplace<VizEngine::Transform>(entity);
		registry.emplace<VizEngine::CameraLens>(entity);
	}
	scene.SetActiveCamera(eye);

	VizEngine::RenderView view("Test", 1, 1, false);  // Without a picture, it needs no window (Chapter 71c)
	VizEngine::LineList& lines = view.Lines;
	auto count = [&](entt::entity selected, bool all)
	{
		lines.Clear();
		scene.UpdateWorldTransforms();
		VizEngine::DrawEntityShapes(view, scene, { selected }, all, 1.5f, nullptr);
		return lines.GetLines().size();
	};

	CHECK(count(entt::null, false) == 0);
	CHECK(count(lamp, false) == 96);        // It has a mesh, so no axes
	CHECK(HasPoint(glm::vec3(0.0f, 11.0f, 0.0f), lines.GetLines()));
	CHECK(count(camera, false) == 12 + 3);
	CHECK(count(eye, false) == 0);          // We look through it
	CHECK(count(entt::null, true) == 96 + 12);
	CHECK(count(lamp, true) == 96 + 12);    // Not twice

	// Without light there is no range
	scene.SetEnabled(lamp, false);
	CHECK(count(lamp, false) == 0);
	scene.SetEnabled(camera, false);
	CHECK(count(camera, false) == 3);

	scene.Remove(camera);
	CHECK(count(camera, false) == 0);

	// Chapter 71b
	scene.SetEnabled(lamp, true);
	const entt::entity copy = scene.Create("Copy");
	registry.emplace<VizEngine::Transform>(copy);
	REQUIRE(scene.SetParent(lamp, copy));
	CHECK(count(copy, false) == 96);        // The light is a part of it
	VizEngine::DrawEntityShapes(view, scene, { copy, lamp }, false, 1.5f, nullptr);
	CHECK(lines.GetLines().size() == 2 * 96);  // Once for both, after the ones from before
	CHECK(DebugDraw::GetLines().empty());

	// Chapter 71c
	view.Hidden.push(lamp);
	CHECK(count(copy, false) == 0);
}

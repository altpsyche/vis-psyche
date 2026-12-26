// Tests/src/CullingTests.cpp
// Chapter 62: Bounds and Frustum Culling — boxes, planes and the averages of the timers. Works without OpenGL.

#include <doctest.h>

#include <VizEngine/Core/Bounds.h>
#include <VizEngine/Core/Mesh.h>
#include <VizEngine/Core/TimeAverages.h>

#include <gtc/matrix_transform.hpp>

#include <chrono>
#include <limits>

using VizEngine::Bounds;
using VizEngine::Frustum;
using VizEngine::TimeAverages;
using VizEngine::Vertex;

static const Bounds Cube{ glm::vec3(0.0f), glm::vec3(0.5f) };

// Looks from the origin along -Z, 90 degrees in both directions
static const glm::mat4 View = glm::perspective(glm::radians(90.0f), 1.0f, 1.0f, 100.0f);

static glm::mat4 At(float x, float y, float z)
{
	return glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z));
}

TEST_CASE("The box of a mesh is around all vertices")
{
	auto at = [](float x, float y, float z) { return Vertex(glm::vec3(x, y, z), glm::vec3(0.0f), glm::vec4(1.0f), glm::vec2(0.0f)); };
	const Bounds bounds = Bounds::FromVertices({ at(1, 2, 3), at(3, 2, -1), at(2, 6, 0) });
	CHECK(bounds.Center == glm::vec3(2, 4, 1));
	CHECK(bounds.HalfSize == glm::vec3(1, 2, 2));

	// The corner of the cube that DebugDraw::Box() draws
	CHECK(glm::vec3(bounds.GetMatrix(At(10, 0, 0)) * glm::vec4(0.5f, 0.5f, 0.5f, 1.0f)) == glm::vec3(13, 6, 3));

	CHECK(Bounds::FromVertices({}).HalfSize == glm::vec3(0.0f));
}

TEST_CASE("A box counts as inside until it is completely outside")
{
	const Frustum frustum(View);
	CHECK(frustum.Intersects(Cube, At(0, 0, -10)));
	CHECK_FALSE(frustum.Intersects(Cube, At(0, 0, 10)));
	CHECK_FALSE(frustum.Intersects(Cube, At(0, 0, -101)));
	CHECK(frustum.Intersects(Cube, At(0, 0, -100.4f)));

	// At a distance of 10, the view ends 10 to each side
	for (float side : { -1.0f, 1.0f })
	{
		CHECK(frustum.Intersects(Cube, At(side * 10.9f, 0, -10)));
		CHECK_FALSE(frustum.Intersects(Cube, At(side * 11.1f, 0, -10)));
		CHECK(frustum.Intersects(Cube, At(0, side * 10.9f, -10)));
		CHECK_FALSE(frustum.Intersects(Cube, At(0, side * 11.1f, -10)));
	}

	// The camera is inside a large box
	CHECK(frustum.Intersects(Cube, glm::scale(glm::mat4(1.0f), glm::vec3(1000.0f))));
}

TEST_CASE("The box turns with its object")
{
	const Frustum frustum(View);
	const Bounds pole{ glm::vec3(0.0f), glm::vec3(0.1f, 5.0f, 0.1f) };

	// Upright next to the view it is outside. Lying down, it reaches in
	const glm::mat4 upright = At(13, 0, -10);
	CHECK_FALSE(frustum.Intersects(pole, upright));
	CHECK(frustum.Intersects(pole, glm::rotate(upright, glm::radians(90.0f), glm::vec3(0, 0, 1))));

	// Mirrored and stretched
	CHECK(frustum.Intersects(Cube, glm::scale(upright, glm::vec3(-10, 1, 1))));
}

TEST_CASE("Without a near plane, everything towards the sun is inside")
{
	const glm::mat4 sun = glm::ortho(-5.0f, 5.0f, -5.0f, 5.0f, 1.0f, 30.0f);
	const glm::mat4 behind = At(0, 0, 50);  // The sun looks along -Z
	CHECK_FALSE(Frustum(sun).Intersects(Cube, behind));
	CHECK(Frustum(sun, false).Intersects(Cube, behind));
	CHECK_FALSE(Frustum(sun, false).Intersects(Cube, At(6, 0, 50)));
	CHECK_FALSE(Frustum(sun, false).Intersects(Cube, At(0, 0, -31)));
}

TEST_CASE("A broken matrix does not hide an object")
{
	const glm::mat4 broken(std::numeric_limits<float>::quiet_NaN());
	CHECK(Frustum(View).Intersects(Cube, broken));
}

TEST_CASE("Times are averages per frame")
{
	TimeAverages averages;
	const auto start = TimeAverages::Clock::now();

	averages.Add("A", 1.0);
	averages.Add("A", 2.0);
	averages.EndFrame(start);
	CHECK(averages.Get("A") == 0.0f);  // The half second is not over

	averages.Add("A", 1.0);
	averages.Add("B", 2.0);
	averages.EndFrame(start + std::chrono::seconds(1));
	CHECK(averages.Get("A") == 2.0f);
	CHECK(averages.Get("B") == 1.0f);
	CHECK(averages.GetTotal() == 3.0f);
	CHECK(averages.Get("C") == 0.0f);
}

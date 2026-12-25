// Tests/src/TransformTests.cpp
// Chapter 54: Debug and Release Builds — a Transform must survive the way through a matrix.

#include <doctest.h>

#include <VizEngine/Core/Transform.h>

using VizEngine::Transform;

// Compares matrices, because different angles can describe the same rotation
static float LargestDifference(const glm::mat4& a, const glm::mat4& b)
{
	float largest = 0.0f;
	for (int column = 0; column < 4; column++)
		for (int row = 0; row < 4; row++)
			largest = glm::max(largest, glm::abs(a[column][row] - b[column][row]));
	return largest;
}

static float RoundTripError(const glm::mat4& matrix)
{
	return LargestDifference(matrix, Transform::FromMatrix(matrix).GetModelMatrix());
}

TEST_CASE("GetModelMatrix scales first, then rotates, then moves")
{
	Transform transform(glm::vec3(10.0f, 0.0f, 0.0f));
	transform.SetRotationDegrees(glm::vec3(0.0f, 90.0f, 0.0f));
	transform.Scale = glm::vec3(2.0f);

	// (0, 0, 1) becomes (0, 0, 2), then (2, 0, 0), then (12, 0, 0)
	const glm::vec3 point = transform.GetModelMatrix() * glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
	CHECK(point.x == doctest::Approx(12.0f));
	CHECK(point.y == doctest::Approx(0.0f));
	CHECK(point.z == doctest::Approx(0.0f));
}

TEST_CASE("FromMatrix is the opposite of GetModelMatrix")
{
	Transform transform(glm::vec3(1.0f, -2.0f, 3.0f));
	transform.SetRotationDegrees(glm::vec3(20.0f, 130.0f, -70.0f));

	SUBCASE("unevenly scaled") { transform.Scale = glm::vec3(2.0f, 0.5f, 3.0f); }
	SUBCASE("mirrored") { transform.Scale = glm::vec3(-1.0f, 1.0f, 1.0f); }

	CHECK(RoundTripError(transform.GetModelMatrix()) < 0.001f);
}

TEST_CASE("FromMatrix can read an object that points straight down")
{
	// Parent and child are both tilted by 45 degrees. Yaw and roll now turn around the same axis
	Transform parent, child;
	parent.SetRotationDegrees(glm::vec3(45.0f, 30.0f, 0.0f));
	child.SetRotationDegrees(glm::vec3(45.0f, 0.0f, 0.0f));

	CHECK(RoundTripError(parent.GetModelMatrix() * child.GetModelMatrix()) < 0.001f);
}

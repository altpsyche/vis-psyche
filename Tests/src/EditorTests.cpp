// Tests/src/EditorTests.cpp
// Chapter 67b: The Editor Program — the parts of the editor that need no window.

#include <doctest.h>

#include <Core/EditorCamera.h>
#include <Core/LogHistory.h>

#include <spdlog/logger.h>

using Editor::CameraInput;
using Editor::EditorCamera;
using Editor::LogHistory;
using Editor::LogLine;

static bool IsNear(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 0.001f; }

TEST_CASE("The camera of the editor flies with one speed in all directions")
{
	EditorCamera camera;
	const VizEngine::Camera start = camera.GetCamera(1.0f);

	CameraInput input;
	input.Direction = { 0.0f, 0.0f, 1.0f };
	camera.Update(input, 1.0f);
	CHECK(IsNear(camera.GetCamera(1.0f).GetPosition(), start.GetPosition()));  // Keys without the mouse button

	input.Flying = true;
	camera.Update(input, 1.0f);
	CHECK(IsNear(camera.GetCamera(1.0f).GetPosition(), start.GetPosition() + start.GetForward() * camera.GetSpeed()));

	const glm::vec3 before = camera.GetCamera(1.0f).GetPosition();
	input.Direction = { 1.0f, 1.0f, 1.0f };
	camera.Update(input, 1.0f);
	CHECK(glm::length(camera.GetCamera(1.0f).GetPosition() - before) == doctest::Approx(camera.GetSpeed()));
}

TEST_CASE("The mouse to the right turns the camera to the right, and never over the top")
{
	EditorCamera camera;
	const VizEngine::Camera start = camera.GetCamera(1.0f);

	CameraInput input;
	input.Flying = true;
	input.Turn = { 100.0f, 0.0f };
	camera.Update(input, 0.0f);
	CHECK(glm::dot(camera.GetCamera(1.0f).GetForward(), start.GetRight()) > 0.0f);

	input.Turn = { 0.0f, -100000.0f };
	camera.Update(input, 0.0f);
	CHECK(camera.GetCamera(1.0f).GetPitch() == doctest::Approx(1.5f));
}

TEST_CASE("The wheel moves the camera, or sets its speed while it flies")
{
	EditorCamera camera;
	const VizEngine::Camera start = camera.GetCamera(1.0f);
	const float speed = camera.GetSpeed();

	CameraInput input;
	input.Wheel = 1.0f;
	camera.Update(input, 0.0f);
	CHECK(camera.GetSpeed() == speed);
	CHECK(glm::dot(camera.GetCamera(1.0f).GetPosition() - start.GetPosition(), start.GetForward()) > 0.0f);

	const glm::vec3 place = camera.GetCamera(1.0f).GetPosition();
	input.Flying = true;
	camera.Update(input, 0.0f);
	CHECK(camera.GetSpeed() > speed);
	CHECK(IsNear(camera.GetCamera(1.0f).GetPosition(), place));

	input.Wheel = -1000.0f;
	camera.Update(input, 0.0f);
	CHECK(camera.GetSpeed() > 0.0f);  // Or it could never move again
}

TEST_CASE("The scene follows the mouse when the camera is shifted")
{
	EditorCamera camera;
	const VizEngine::Camera start = camera.GetCamera(1.0f);

	CameraInput input;
	input.Shift = { 50.0f, 0.0f };
	camera.Update(input, 0.0f);
	CHECK(glm::dot(camera.GetCamera(1.0f).GetPosition() - start.GetPosition(), start.GetRight()) < 0.0f);
}

TEST_CASE("The camera of the editor takes over another one")
{
	VizEngine::Camera other(60.0f, 1.0f);
	other.SetRotation(0.3f, 2.0f);
	other.SetPosition({ 1.0f, 2.0f, 3.0f });

	EditorCamera camera;
	camera.MoveTo(other, 0.1f, 100.0f);
	CHECK(IsNear(camera.GetCamera(1.0f).GetPosition(), other.GetPosition()));
	CHECK(IsNear(camera.GetCamera(1.0f).GetForward(), other.GetForward()));
	CHECK(camera.GetCamera(1.0f).GetFOV() == doctest::Approx(60.0f));
}

TEST_CASE("The history of the log keeps the last lines, and warnings longer")
{
	const auto history = std::make_shared<LogHistory>();
	spdlog::logger logger("Test", history);
	std::deque<LogLine> lines;
	uint64_t version = 0;

	logger.warn("one\ntwo");
	history->Read(lines, version);
	REQUIRE(lines.size() == 2);  // A line of the panel for each line of the text
	CHECK(lines[1].Text == "two");
	CHECK(lines[1].Level == spdlog::level::warn);
	CHECK(lines[1].Logger == "Test");

	// Nothing new, so nothing is copied
	lines.clear();
	history->Read(lines, version);
	CHECK(lines.empty());

	for (size_t i = 0; i <= LogHistory::MaxLines; i++)
		logger.info("{}", i);
	history->Read(lines, version);
	CHECK(lines.size() == LogHistory::MaxLines);
	CHECK(lines[1].Text == "two");  // The warnings stay
	CHECK(lines[2].Text == "3");
	CHECK(lines.back().Text == std::to_string(LogHistory::MaxLines));

	for (size_t i = 0; i <= LogHistory::MaxLines; i++)
		logger.warn("{}", i);
	history->Read(lines, version);
	CHECK(lines.size() == LogHistory::MaxLines);  // Or it would grow without an end

	history->Clear();
	history->Read(lines, version);
	CHECK(lines.empty());
}

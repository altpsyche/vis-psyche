// Tests/src/EditorTests.cpp
// Chapter 67b: The Editor Program — the parts of the editor that need no window.
// Chapter 67c: Preferences — options, smooth movement, equal lines and the idle timer.

#include <doctest.h>

#include <Core/EditorCamera.h>
#include <Core/IdleTimer.h>
#include <Core/LogHistory.h>
#include <Core/RenderingOptions.h>

#include <spdlog/logger.h>

using Editor::CameraInput;
using Editor::EditorCamera;
using Editor::LogHistory;
using Editor::LogLine;

static bool IsNear(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 0.001f; }

TEST_CASE("The camera of the editor flies with one speed in all directions")
{
	EditorCamera camera;
	camera.Options.Smoothing = 0.0f;  // Chapter 67c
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

// =============================================================================
// Chapter 67c
// =============================================================================

TEST_CASE("The camera gets equally far with any frame rate, and comes to rest")
{
	const auto fly = [](int framesPerSecond)
	{
		EditorCamera camera;
		camera.Place = { glm::vec3(0.0f), 0.0f, 0.0f };
		CameraInput input;
		input.Flying = true;
		input.Direction = { 0.0f, 0.0f, 1.0f };
		for (int i = 0; i < framesPerSecond; i++)
			camera.Update(input, 1.0f / framesPerSecond);
		CHECK(camera.IsMoving());

		input = {};
		for (int i = 0; i < 2 * framesPerSecond; i++)
			camera.Update(input, 1.0f / framesPerSecond);
		CHECK_FALSE(camera.IsMoving());
		return glm::length(camera.Place.Position);
	};
	CHECK(fly(10) == doctest::Approx(5.0f).epsilon(0.01));  // One second with 5 m/s
	CHECK(fly(30) == doctest::Approx(fly(144)).epsilon(0.001));
}

TEST_CASE("The options of the camera change what the mouse does")
{
	CameraInput input;
	input.Flying = true;
	input.Turn = { 0.0f, 10.0f };

	EditorCamera camera, inverted;
	inverted.Options.InvertMouse = true;
	const float start = camera.GetCamera(1.0f).GetPitch();
	camera.Update(input, 0.0f);
	inverted.Update(input, 0.0f);
	const float down = start - camera.GetCamera(1.0f).GetPitch();
	CHECK(down > 0.0f);
	CHECK(inverted.GetCamera(1.0f).GetPitch() - start == doctest::Approx(down));

	CHECK(camera.GetCamera(1.0f).GetFOV() == doctest::Approx(45.0f));
	camera.Options.SceneLens = false;
	CHECK(camera.GetCamera(1.0f).GetFOV() == doctest::Approx(camera.Options.FOV));
}

TEST_CASE("Of equal lines, the last one stays with their number")
{
	const LogLine a{ spdlog::level::info, "1", "Engine", "same" }, b{ spdlog::level::info, "2", "Engine", "other" };
	const LogLine c{ spdlog::level::info, "3", "Engine", "same" }, d{ spdlog::level::info, "4", "Game", "same" };
	const auto merged = Editor::MergeEqual({ { &a }, { &b }, { &c }, { &d } });
	REQUIRE(merged.size() == 3);
	CHECK(merged[0].Line == &b);
	CHECK(merged[1].Line == &c);
	CHECK(merged[1].Count == 2);
	CHECK(merged[2].Count == 1);  // Somebody else has written it
}

TEST_CASE("The history can get another limit")
{
	const auto history = std::make_shared<LogHistory>();
	spdlog::logger logger("Test", history);
	for (int i = 0; i < 10; i++)
		logger.info("{}", i);
	history->SetLimit(3);

	std::deque<LogLine> lines;
	uint64_t version = 0;
	history->Read(lines, version);
	REQUIRE(lines.size() == 3);
	CHECK(lines[0].Text == "7");
}

TEST_CASE("The editor slows down without input or without the focus")
{
	Editor::IdleTimer timer;
	timer.Update(10.0, true, true);
	CHECK_FALSE(timer.IsIdle());
	CHECK(timer.GetWait() == 0.0);
	timer.Update(12.0, false, true);
	CHECK_FALSE(timer.IsIdle());
	timer.Update(13.0, false, true);
	CHECK(timer.IsIdle());
	CHECK(timer.GetWait() == doctest::Approx(0.1));

	timer.Update(13.1, true, true);
	CHECK_FALSE(timer.IsIdle());
	timer.Update(13.2, false, false);  // At once
	CHECK(timer.IsIdle());

	timer.Options.SlowDown = false;
	timer.Update(99.0, false, false);
	CHECK_FALSE(timer.IsIdle());
}

TEST_CASE("A single value leaves the quality level, a level sets all values")
{
	VizEngine::Settings settings;
	Editor::RenderingOptions options;
	options.Read(settings);
	CHECK_FALSE(options.Write(settings.Graphics));

	options.SSAO = false;
	CHECK(options.Write(settings.Graphics));
	CHECK(settings.Graphics.Level == VizEngine::QualityLevel::Custom);
	CHECK_FALSE(settings.Graphics.SSAO);

	options.Read(settings);
	options.Level = static_cast<int>(VizEngine::QualityLevel::High);
	CHECK(options.Write(settings.Graphics));
	CHECK(settings.Graphics.SSAO);
	CHECK(settings.Graphics.ShadowMapSize == 4096);
}

// Tests/src/GameClockTests.cpp
// Chapter 63: Time — limit, pause, scale and single steps. Works without a window.
// Chapter 71f: Play Mode — holding and speed, which the game does not see.

#include <doctest.h>

#include <VizEngine/Core/GameClock.h>

#include <limits>

using VizEngine::GameClock;

TEST_CASE("Game time follows the measured time")
{
	GameClock clock;
	clock.Advance(0.02);
	clock.Advance(0.03);

	CHECK(clock.GetDelta() == doctest::Approx(0.03));
	CHECK(clock.GetUnscaledDelta() == doctest::Approx(0.03));
	CHECK(clock.GetTime() == doctest::Approx(0.05));
}

TEST_CASE("A long frame counts only up to the limit")
{
	GameClock clock;
	clock.Advance(5.0);
	CHECK(clock.GetDelta() == doctest::Approx(GameClock::MaxFrameTime));
	CHECK(clock.GetUnscaledDelta() == doctest::Approx(GameClock::MaxFrameTime));

	// The scale comes after the limit
	clock.SetScale(2.0f);
	clock.Advance(5.0);
	CHECK(clock.GetDelta() == doctest::Approx(2.0 * GameClock::MaxFrameTime));

	clock.Advance(-1.0);
	CHECK(clock.GetDelta() == 0.0f);
}

TEST_CASE("A pause stops the game, but not the unscaled time")
{
	GameClock clock;
	clock.SetScale(0.5f);
	clock.SetPaused(true);
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == 0.0f);
	CHECK(clock.GetUnscaledDelta() == doctest::Approx(0.02));
	CHECK(clock.GetTime() == 0.0);

	// The scale is still there
	clock.SetPaused(false);
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == doctest::Approx(0.01));
}

TEST_CASE("Single steps move a paused game on")
{
	GameClock clock;
	clock.SetScale(0.0f);  // Has no effect on them
	clock.SetPaused(true);
	clock.Step();
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == doctest::Approx(GameClock::StepTime));
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == 0.0f);

	// A slow frame can contain more than one press
	clock.Step();
	clock.Step();
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == doctest::Approx(2.0 * GameClock::StepTime));

	// While the game runs they are ignored, and do not wait for the next pause
	clock.SetScale(1.0f);
	clock.SetPaused(false);
	clock.Step();
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == doctest::Approx(0.02));
	clock.SetPaused(true);
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == 0.0f);
}

TEST_CASE("The scale is never negative")
{
	GameClock clock;
	clock.SetScale(-1.0f);
	CHECK(clock.GetScale() == 0.0f);
	clock.SetScale(std::numeric_limits<float>::quiet_NaN());
	CHECK(clock.GetScale() == 0.0f);
}

TEST_CASE("Holding the clock is no pause of the game")
{
	GameClock clock;
	clock.SetHeld(true);
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == 0.0f);
	CHECK(clock.GetUnscaledDelta() == 0.0f);
	CHECK_FALSE(clock.IsPaused());

	// Exactly one fixed step, however long the frame was
	clock.StepHeld();
	clock.Advance(0.09);
	CHECK(clock.GetDelta() == doctest::Approx(GameClock::StepTime));
	CHECK(clock.TakeStep());
	CHECK_FALSE(clock.TakeStep());
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == 0.0f);

	// The own scale and pause of the game still count
	clock.SetScale(0.5f);
	clock.StepHeld();
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == doctest::Approx(0.5 * GameClock::StepTime));
	clock.SetPaused(true);
	clock.StepHeld();
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == 0.0f);
	CHECK(clock.GetUnscaledDelta() == doctest::Approx(GameClock::StepTime));

	// A step without holding does not wait for later
	clock.SetPaused(false);
	clock.SetHeld(false);
	clock.StepHeld();
	clock.Advance(0.02);
	CHECK(clock.GetUnscaledDelta() == doctest::Approx(0.02));
}

TEST_CASE("The speed changes all times")
{
	GameClock clock;
	clock.SetSpeed(4.0f);
	clock.SetScale(0.5f);
	clock.Advance(0.02);
	CHECK(clock.GetUnscaledDelta() == doctest::Approx(0.08));
	CHECK(clock.GetDelta() == doctest::Approx(0.04));
	CHECK(clock.GetScale() == 0.5f);
	clock.SetSpeed(-1.0f);
	clock.Advance(0.02);
	CHECK(clock.GetDelta() == 0.0f);
}

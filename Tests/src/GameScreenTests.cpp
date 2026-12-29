// Tests/src/GameScreenTests.cpp
// Chapter 71g: Game View — where the picture of the game is in its panel, and how many pixels it has.

#include <doctest.h>

#include <Core/GameScreen.h>

using namespace Editor;

TEST_CASE("Without a shape, the picture fills the panel")
{
	const ScreenPlace place = PlaceScreen({ "Free" }, { 10.0f, 20.0f }, { 701.0f, 333.0f }, glm::vec2(1.0f));
	CHECK(place.Corner == glm::vec2(10.0f, 20.0f));
	CHECK(place.Size == glm::vec2(701.0f, 333.0f));
	CHECK(place.Pixels == glm::ivec2(701, 333));
}

TEST_CASE("A shape leaves bars at two sides")
{
	const GameScreen wide{ "16:9", 16, 9 };
	const ScreenPlace high = PlaceScreen(wide, { 10.0f, 20.0f }, { 640.0f, 600.0f }, glm::vec2(1.0f));
	CHECK(high.Pixels == glm::ivec2(640, 360));
	CHECK(high.Corner == glm::vec2(10.0f, 140.0f));

	const ScreenPlace broad = PlaceScreen(wide, { 10.0f, 20.0f }, { 1000.0f, 360.0f }, glm::vec2(1.0f));
	CHECK(broad.Pixels == glm::ivec2(640, 360));
	CHECK(broad.Corner == glm::vec2(190.0f, 20.0f));
}

TEST_CASE("A panel with the size of a screen shows it without a lost pixel")
{
	for (const GameScreen& screen : GetGameScreens())
	{
		if (!screen.IsExact) continue;
		const glm::vec2 size(screen.Width, screen.Height);
		for (const float pixels : { 1.0f, 2.0f })
		{
			const ScreenPlace place = PlaceScreen(screen, glm::vec2(0.0f), size / pixels, glm::vec2(pixels));
			CHECK(place.Corner == glm::vec2(0.0f));
			CHECK(place.Size == size / pixels);
			CHECK(place.Pixels == glm::ivec2(size));
		}
	}
}

TEST_CASE("An exact size keeps its pixels in a small panel")
{
	const ScreenPlace place = PlaceScreen({ "1920 x 1080", 1920, 1080, true }, glm::vec2(0.0f), { 480.0f, 400.0f }, glm::vec2(1.0f));
	CHECK(place.Pixels == glm::ivec2(1920, 1080));
	CHECK(place.Size == glm::vec2(480.0f, 270.0f));
	CHECK(place.Corner == glm::vec2(0.0f, 65.0f));
}

TEST_CASE("A fine display has more pixels than units, and the picture starts on one")
{
	const ScreenPlace place = PlaceScreen({ "4:3", 4, 3 }, { 0.0f, 0.0f }, { 400.0f, 305.5f }, glm::vec2(2.0f));
	CHECK(place.Pixels == glm::ivec2(800, 600));
	CHECK(place.Size == glm::vec2(400.0f, 300.0f));
	CHECK(place.Corner == glm::vec2(0.0f, 2.5f));
}

TEST_CASE("A panel without room has no picture")
{
	CHECK(PlaceScreen({ "Free" }, glm::vec2(0.0f), { 100.0f, 0.0f }, glm::vec2(1.0f)).Pixels == glm::ivec2(0));
	CHECK(PlaceScreen({ "16:9", 16, 9 }, glm::vec2(0.0f), { -4.0f, 50.0f }, glm::vec2(1.0f)).Pixels == glm::ivec2(0));
}

// Tests/src/SkyAtmosphereTests.cpp
// Chapter 58c: Sky and Atmosphere — what the air leaves of the sunlight.
// Chapter 58d: Day and Night — where the sun is, and when the moon shines.

#include <doctest.h>

#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/SkyAtmosphere.h>
#include <cmath>

using namespace VizEngine;

static glm::vec3 SunlightAt(float degrees, const Atmosphere& atmosphere = {})
{
	const float height = glm::radians(degrees);
	return SkyAtmosphere::GetSunlight(atmosphere, glm::vec3(0.0f, std::sin(height), std::cos(height)));
}

static void CheckColor(const glm::vec3& color, const glm::vec3& expected)
{
	CHECK(color.r == doctest::Approx(expected.r).epsilon(0.02));
	CHECK(color.g == doctest::Approx(expected.g).epsilon(0.02));
	CHECK(color.b == doctest::Approx(expected.b).epsilon(0.02));
}

TEST_CASE("A low sun is weaker and redder than a high one")
{
	CheckColor(SunlightAt(60.0f), { 0.93f, 0.85f, 0.74f });
	CheckColor(SunlightAt(10.0f), { 0.72f, 0.47f, 0.23f });

	const glm::vec3 sunset = SunlightAt(0.0f);
	CHECK(sunset.r > 5.0f * sunset.g);
	CHECK(sunset.g > sunset.b);
}

TEST_CASE("There is no sunlight below the horizon")
{
	CHECK(SunlightAt(-1.0f) == glm::vec3(0.0f));
	CHECK(SkyAtmosphere::GetSunlight({}, { 0.0f, -1.0f, 0.0f }) == glm::vec3(0.0f));
}

TEST_CASE("Without air and haze, all of the light arrives")
{
	Atmosphere space;
	space.Air = 0.0f;
	space.Haze = 0.0f;
	CheckColor(SunlightAt(5.0f, space), glm::vec3(1.0f));
}

TEST_CASE("The sunset color changes a low sun, but not a high one")
{
	Atmosphere pink;
	pink.SunsetColor = { 1.0f, 0.2f, 0.6f };
	CHECK(SunlightAt(2.0f, pink) == SunlightAt(2.0f));  // The amount is still 0

	pink.Sunset = 1.0f;
	CHECK(SunlightAt(2.0f, pink).b > SunlightAt(2.0f, pink).g);
	CHECK(SunlightAt(40.0f, pink) == SunlightAt(40.0f));

	pink.SunsetColor = glm::vec3(0.0f);
	CHECK(SunlightAt(2.0f, pink) == SunlightAt(2.0f));
}

static void CheckDirection(float hour, const glm::vec3& expected, float north = 0.0f)
{
	Atmosphere atmosphere;
	atmosphere.Hour = hour;
	atmosphere.NoonHeight = 30.0f;
	atmosphere.North = north;
	const glm::vec3 toSun = SkyAtmosphere::GetSunDirection(atmosphere);
	CHECK(glm::length(toSun - expected) < 0.001f);
}

TEST_CASE("The hour decides where the sun is")
{
	const float side = std::cos(glm::radians(30.0f));
	CheckDirection(6.0f, { 1.0f, 0.0f, 0.0f });
	CheckDirection(12.0f, { 0.0f, 0.5f, side });
	CheckDirection(18.0f, { -1.0f, 0.0f, 0.0f });
	CheckDirection(0.0f, { 0.0f, -0.5f, -side });
	CheckDirection(24.0f, { 0.0f, -0.5f, -side });

	// North turns counterclockwise, seen from above
	CheckDirection(6.0f, { 0.0f, 0.0f, -1.0f }, 90.0f);
	CheckDirection(12.0f, { side, 0.5f, 0.0f }, 90.0f);
}

TEST_CASE("The moon shines only when the sun does not")
{
	Atmosphere atmosphere;
	for (float sunSize : { 0.53f, 10.0f })
	{
		atmosphere.SunSize = sunSize;
		for (float degrees = -90.0f; degrees <= 90.0f; degrees += 0.1f)
		{
			const float height = glm::radians(degrees);
			const glm::vec3 toSun(0.0f, std::sin(height), std::cos(height));
			// Red, because it is the last color at the horizon
			const float sun = SkyAtmosphere::GetSunlight(atmosphere, toSun).r;
			const float moon = SkyAtmosphere::GetMoonlight(atmosphere, toSun).r;
			CHECK((sun < 0.00001f || moon < 0.00001f));
		}
	}
	CHECK(SkyAtmosphere::GetMoonlight(atmosphere, { 0.0f, -1.0f, 0.0f }).g > 0.05f);

	atmosphere.MoonPhase = 0.0f;
	CHECK(SkyAtmosphere::GetMoonlight(atmosphere, { 0.0f, -1.0f, 0.0f }) == glm::vec3(0.0f));
}

TEST_CASE("Time runs only where it should")
{
	Scene scene;
	const entt::entity entity = scene.Create("Environment");
	auto& atmosphere = scene.GetRegistry().emplace<Atmosphere>(entity);
	atmosphere.UseTime = true;
	atmosphere.Hour = 23.0f;

	SkyAtmosphere::AdvanceTime(scene, 10.0f);
	CHECK(atmosphere.Hour == 23.0f);  // A day of 0 minutes stands still

	atmosphere.DayMinutes = 2.0f;     // 5 seconds per hour
	SkyAtmosphere::AdvanceTime(scene, 10.0f);
	CHECK(atmosphere.Hour == doctest::Approx(1.0f));

	atmosphere.UseTime = false;
	SkyAtmosphere::AdvanceTime(scene, 10.0f);
	CHECK(atmosphere.Hour == doctest::Approx(1.0f));

	atmosphere.UseTime = true;
	scene.SetEnabled(entity, false);
	scene.UpdateWorldTransforms();
	SkyAtmosphere::AdvanceTime(scene, 10.0f);
	CHECK(atmosphere.Hour == doctest::Approx(1.0f));
}

// Tests/src/StatisticsTests.cpp
// Chapter 71c: Hiding and Locking — what a scene consists of, and the list of times.

#include <doctest.h>

#include "Core/SceneStatistics.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/TimeAverages.h>

#include <chrono>

using namespace VizEngine;

TEST_CASE("Statistics: what a scene has")
{
	Scene scene;
	auto& registry = scene.GetRegistry();
	const entt::entity house = scene.Create("House"), roof = scene.Create("Roof"), chimney = scene.Create("Chimney"), lamp = scene.Create("Lamp");
	for (entt::entity entity : { house, roof, chimney, lamp })
		registry.emplace<Transform>(entity);
	scene.SetParent(roof, house);
	scene.SetParent(chimney, roof);
	registry.emplace<PointLight>(lamp);
	registry.emplace<MeshRenderer>(house);
	registry.emplace<MeshRenderer>(roof);
	scene.SetEnabled(roof, false);
	scene.UpdateWorldTransforms();

	const Editor::SceneStatistics statistics = Editor::CountScene(scene);
	CHECK(statistics.Entities == 4);
	CHECK(statistics.Objects == 1);
	CHECK(statistics.Lights == 1);
	CHECK(statistics.Off == 2);
	CHECK(Editor::CountTriangles(scene, { house }) == 0);  // Without a mesh, but it must not crash

	CHECK(Editor::FormatCount(0) == "0");
	CHECK(Editor::FormatCount(999) == "999");
	CHECK(Editor::FormatCount(1000) == "1 000");
	CHECK(Editor::FormatCount(1234567) == "1 234 567");
}

TEST_CASE("Statistics: all times, in the order of the frame")
{
	TimeAverages averages;
	averages.Add("Shadows", 1.0);
	averages.Add("Bloom", 2.0);
	averages.Add("Shadows", 1.0);
	CHECK(averages.GetAll().empty());  // Only finished half seconds count
	averages.EndFrame(TimeAverages::Clock::now() + std::chrono::seconds(1));
	REQUIRE(averages.GetAll().size() == 2);
	CHECK(averages.GetAll()[0].Name == "Shadows");
	CHECK(averages.GetAll()[0].Milliseconds == 2.0);
	CHECK(averages.GetAll()[1].Name == "Bloom");
}

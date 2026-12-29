// Tests/src/PreviewTests.cpp
// Chapter 72b: Previews — the camera of the studio, what comes into it, and which picture is next.
// Chapter 72c: Thumbnails — a stamp that nobody knows yet, and pictures that are visible.
// Chapter 72g: Materials — turning the studio.

#include <doctest.h>

#include <Core/Previews.h>
#include <Core/Studio.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

TEST_CASE("The camera sees all points, and none closer would do")
{
	// Long, flat and far away from the middle of the world
	const std::vector<glm::vec3> points = { { 10, 0, 0 }, { 14, 0, 0 }, { 10, 1, 0 }, { 14, 1, 2 }, { 12, 0, -3 } };
	for (const StudioAngle angle : { StudioAngle(), StudioAngle{ 0, 0 }, StudioAngle{ 200, -40 }, StudioAngle{ -90, 85 } })
	{
		const glm::mat4 view = FitCamera(points, angle).GetViewProjectionMatrix();
		glm::vec2 low(9.0f), high(-9.0f);
		for (const glm::vec3& point : points)
		{
			const glm::vec4 clip = view * glm::vec4(point, 1.0f);
			CHECK(clip.w > 0.0f);
			low = glm::min(low, glm::vec2(clip) / clip.w);
			high = glm::max(high, glm::vec2(clip) / clip.w);
		}
		// The border is 1 / 1.08. The longer side touches it at both ends
		const glm::vec2 far = glm::max(-low, high);
		CHECK(std::max(far.x, far.y) == doctest::Approx(1.0f / 1.08f).epsilon(0.001));
		const int side = far.x > far.y ? 0 : 1;
		CHECK(-low[side] == doctest::Approx(high[side]).epsilon(0.001));
	}
}

TEST_CASE("The camera stands where the angle says")
{
	const std::vector<glm::vec3> points = { { -1, -1, -1 }, { 1, 1, 1 } };
	CHECK(FitCamera(points, { 0, 0 }).GetPosition().z > 2.0f);
	CHECK(FitCamera(points, { 90, 0 }).GetPosition().x > 2.0f);
	CHECK(FitCamera(points, { 0, 80 }).GetPosition().y > 2.0f);
}

struct PreviewFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsychePreviewTests";
	PreviewFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "assets");
		fs::create_directories(Folder / "resources/shaders");
		std::ofstream(Folder / "Game.vizproject") << R"({ "name": "VizPsyche Tests", "assets": "assets" })";
		std::ofstream(Folder / "paths.json") << R"({ "engine": "resources", "project": "Game.vizproject" })";
		REQUIRE(Paths::Init(Folder / "paths.json").empty());
	}
	~PreviewFixture()
	{
		Assets::Clear();
		fs::remove_all(Folder);
	}
};

TEST_CASE_FIXTURE(PreviewFixture, "What has no mesh has no picture, and its lights do not stay in the studio")
{
	Scene model;
	const entt::entity lamp = model.Create("Lamp");
	model.GetRegistry().emplace<Transform>(lamp);
	model.GetRegistry().emplace<PointLight>(lamp);
	REQUIRE(SaveAsPrefab(model, lamp, "assets/lamp.prefab"));

	Scene studio;
	std::vector<glm::vec3> points;
	CHECK(FillStudio(studio, "assets/lamp.prefab", points) == "There is nothing to see in assets/lamp.prefab.");
	CHECK(studio.GetRegistry().view<PointLight>().empty());
	CHECK_FALSE(FillStudio(studio, "assets/none.prefab", points).empty());
	studio.Clear();
}

TEST_CASE_FIXTURE(PreviewFixture, "The angles come back, for each asset")
{
	PreviewAngles angles(Folder / "angles.json");
	angles.Set("assets/a.glb", { 120.0f, -10.0f });
	angles.Set("assets/b.glb#mesh/0", { 5.0f, 6.0f });
	angles.Set("assets/c.glb", { 1.0f, 1.0f });
	angles.Reset("assets/c.glb");

	PreviewAngles next(Folder / "angles.json");
	next.Load();
	CHECK(next.Get("assets/a.glb") == StudioAngle{ 120.0f, -10.0f });
	CHECK(next.Get("assets/b.glb#mesh/0") == StudioAngle{ 5.0f, 6.0f });
	CHECK(next.Get("assets/c.glb") == StudioAngle());
	CHECK_FALSE(next.IsChanged("assets/c.glb"));
}

using Texts = std::vector<std::string>;

TEST_CASE("Only what somebody sees is waiting, and only if it is missing or old")
{
	PreviewList list;
	std::string stamp = "1";
	const auto check = [&](const Texts& seen)
	{
		list.EndFrame();
		for (const std::string& id : seen)
			list.Want(id, 0.0);
		list.Check([&](const std::string&) { return stamp; });
		return list.GetWaiting();
	};
	CHECK(check({ "b", "a", "b" }) == Texts{ "b", "a" });
	list.Set("b", { nullptr, "1", false, 0.0 });
	CHECK(list.GetWaiting() == Texts{ "a" });
	CHECK(check({ "b", "c" }) == Texts{ "c" });  // Nobody sees a any more

	// An old picture stays until there is a new one
	stamp = "2";
	CHECK(check({ "b" }) == Texts{ "b" });
	CHECK(list.Want("b", 0.0) != nullptr);

	// A fault is an answer too
	list.Set("b", { nullptr, "2", true, 0.0 });
	CHECK(check({ "b" }).empty());
	CHECK(list.Want("b", 0.0)->IsFaulty);

	// Without a stamp, nobody knows yet whether the picture is old (Chapter 72c)
	stamp = "";
	CHECK(check({ "b", "c" }).empty());
}

TEST_CASE("The pictures that nobody has seen for the longest time go first")
{
	PreviewList list;
	for (const char* id : { "a", "b", "c" })
		list.Set(id, { nullptr, "", false, 1.0 });
	list.Want("a", 2.0);
	list.Want("c", 3.0);
	list.Shrink(2, 9.0);
	CHECK(list.GetCount() == 2);
	CHECK(list.Want("b", 4.0) == nullptr);
	CHECK(list.Want("a", 4.0) != nullptr);

	// Both are visible now, so none of them goes (Chapter 72c)
	list.Want("c", 4.0);
	list.Shrink(1, 4.0);
	CHECK(list.GetCount() == 2);
}

// Chapter 72g
TEST_CASE("The studio can be turned all around, but not over the top")
{
	StudioAngle angle{ 170.0f, 80.0f };
	angle.Turn(20.0f, 30.0f);
	CHECK(angle == StudioAngle{ -170.0f, 85.0f });
}

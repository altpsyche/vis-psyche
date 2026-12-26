// Tests/src/SceneRuntimeTests.cpp
// Chapter 65: Scene Runtime — order of the systems, stop, and switching to another scene. Works without a window.

#include <doctest.h>

#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Core/SceneRuntime.h>

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace VizEngine;

struct TestAlarm { bool IsLoud = true; };
static int s_RemovedAlarms = 0;
static void OnAlarmRemoved(entt::registry&, entt::entity) { s_RemovedAlarms++; }

// Two scene files with one entity each. The folder is deleted at the end of each test
struct RuntimeFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheRuntimeTests";
	SceneRuntime Runtime;
	std::string Order;

	RuntimeFixture()
	{
		fs::remove_all(Folder);
		for (const char* name : { "Day", "Night" })
		{
			Scene scene;
			scene.GetRegistry().emplace<Transform>(scene.Create(name));
			REQUIRE(SaveScene(GetPath(name), scene));
		}
	}
	~RuntimeFixture() { fs::remove_all(Folder); }

	std::string GetPath(const std::string& name) const { return (Folder / (name + ".scene")).string(); }

	void AddLetter(const std::string& letter, Phase phase, bool whenStopped = false)
	{
		Runtime.AddSystem(letter, phase, [this, letter](Scene&, float) { Order += letter; }, whenStopped);
	}

	// The name of the only entity
	std::string GetContent()
	{
		const auto roots = Runtime.GetScene().GetRoots();
		return roots.size() == 1 ? Runtime.GetScene().GetRegistry().get<Name>(roots[0]).Value : "";
	}
};

TEST_CASE_FIXTURE(RuntimeFixture, "Systems run in the order of their phases, and then as they were added")
{
	AddLetter("L", Phase::LateUpdate);
	AddLetter("B", Phase::Update);
	AddLetter("A", Phase::Update);
	AddLetter("F", Phase::FixedStep);
	AddLetter("A", Phase::LateUpdate);  // Refused, the name exists
	Runtime.Update(0.1f, 1.0f);
	CHECK(Order == "BAL");

	Runtime.RunSystems(Phase::FixedStep, 0.1f);
	CHECK(Order == "BALF");
}

TEST_CASE_FIXTURE(RuntimeFixture, "While the game is stopped, only the tools run")
{
	Scene& scene = Runtime.GetScene();
	const entt::entity sky = scene.Create("Sky");
	auto& atmosphere = scene.GetRegistry().emplace<Atmosphere>(sky);
	atmosphere.UseTime = true;
	atmosphere.DayMinutes = 1.0f;
	const float hour = atmosphere.Hour;

	AddLetter("G", Phase::Update);
	AddLetter("T", Phase::Update, RunWhenStopped);
	Runtime.SetRunning(false);
	Runtime.Update(1.0f, 1.0f);
	CHECK(Order == "T");
	CHECK(atmosphere.Hour == hour);

	Runtime.SetRunning(true);
	Runtime.Update(1.0f, 1.0f);
	CHECK(Order == "TGT");
	CHECK(atmosphere.Hour > hour);
}

TEST_CASE_FIXTURE(RuntimeFixture, "Late systems see the world transforms of this frame")
{
	const entt::entity entity = Runtime.GetScene().Create("Object");
	Runtime.GetScene().GetRegistry().emplace<Transform>(entity);

	float seen = 0.0f;
	Runtime.AddSystem("Move", Phase::Update, [=](Scene& scene, float time) { scene.GetRegistry().get<Transform>(entity).Position.x += time; });
	Runtime.AddSystem("Look", Phase::LateUpdate, [&](Scene& scene, float) { seen = scene.GetRegistry().get<WorldTransform>(entity).GetPosition().x; });
	Runtime.Update(2.0f, 1.0f);
	CHECK(seen == 2.0f);
}

TEST_CASE_FIXTURE(RuntimeFixture, "A system can ask for another scene in the middle of a loop")
{
	CHECK_FALSE(Runtime.LoadWantedScene());  // Nobody has asked

	Runtime.SwitchScene(GetPath("Day"));
	REQUIRE(Runtime.LoadWantedScene());
	const entt::entity old = Runtime.GetScene().GetRoots()[0];

	Runtime.AddSystem("Door", Phase::Update, [this](Scene& scene, float)
	{
		for (auto [entity, name] : scene.GetRegistry().view<Name>().each())
		{
			Runtime.SwitchScene(GetPath("Night"));
			CHECK(name.Value == "Day");
		}
	});
	Runtime.Update(0.1f, 1.0f);
	CHECK(GetContent() == "Day");

	REQUIRE(Runtime.LoadWantedScene());
	CHECK(GetContent() == "Night");
	CHECK(Runtime.GetScenePath() == GetPath("Night"));
	CHECK_FALSE(Runtime.GetScene().GetRegistry().valid(old));
	CHECK_FALSE(Runtime.LoadWantedScene());  // Only once
}

TEST_CASE_FIXTURE(RuntimeFixture, "The last request counts, and a bad file changes nothing")
{
	Runtime.SwitchScene(GetPath("Night"));
	Runtime.SwitchScene(GetPath("Day"));
	REQUIRE(Runtime.LoadWantedScene());
	CHECK(GetContent() == "Day");

	SUBCASE("Missing") { Runtime.SwitchScene(GetPath("Nowhere")); }
	SUBCASE("Broken")
	{
		std::ofstream(GetPath("Night")) << "{ oops";
		Runtime.SwitchScene(GetPath("Night"));
	}
	CHECK_FALSE(Runtime.LoadWantedScene());
	CHECK(GetContent() == "Day");
	CHECK(Runtime.GetScenePath() == GetPath("Day"));
}

TEST_CASE_FIXTURE(RuntimeFixture, "The function of a component runs when the scene is replaced")
{
	ComponentRegistry::Register<TestAlarm>("TestAlarm").OnRemoved<&OnAlarmRemoved>();
	entt::registry& registry = Runtime.GetScene().GetRegistry();
	registry.emplace<TestAlarm>(Runtime.GetScene().Create("Clock"));
	ComponentRegistry::ConnectHooks(registry);
	ComponentRegistry::ConnectHooks(registry);  // No second connection

	Runtime.SwitchScene(GetPath("Day"));
	REQUIRE(Runtime.LoadWantedScene());
	CHECK(s_RemovedAlarms == 1);
}

// Tests/src/PlayModeTests.cpp
// Chapter 71f: Play Mode — the game changes the scene, and the stop brings it back. Works without a window.

#include <doctest.h>

#include <Core/History.h>
#include <Core/PlayMode.h>
#include <Core/SceneDocument.h>
#include <Core/SceneEditing.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Behaviour.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Material.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

struct TestRunner : Behaviour
{
	float Way = 0.0f;
	std::string Fault;  // Where it throws

	static inline int s_Started = 0, s_Updated = 0, s_Destroyed = 0;

	void OnStart() override { s_Started++; }
	void OnUpdate(float deltaTime) override
	{
		s_Updated++;
		Way += deltaTime;
		if (Fault == "update") throw std::runtime_error("no road");
	}
	void OnDestroy() override
	{
		s_Destroyed++;
		if (Fault == "destroy") throw std::runtime_error("no end");
	}
};

struct PlayFixture
{
	static constexpr const char* Brick = "assets/brick.material";
	static constexpr const char* Post = "assets/post.prefab";

	fs::path Folder = fs::temp_directory_path() / "VizPsychePlayTests";
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	entt::registry& Registry = TestScene.GetRegistry();
	GameClock Clock;
	SceneDocument Document{ Runtime };
	bool WantsReload = false;
	std::string LastFault;
	bool IsBack = false;
	PlayMode Play{ Runtime, Clock, [this] { WantsReload = true; } };

	PlayFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<TestRunner>("TestRunner").Field("Way", &TestRunner::Way).Field("Fault", &TestRunner::Fault);
			return true;
		}();
		(void)s_Once;
		TestRunner::s_Started = TestRunner::s_Updated = TestRunner::s_Destroyed = 0;
		fs::remove_all(Folder);
		fs::create_directories(Folder / "resources/shaders");
		fs::create_directories(Folder / "assets");
		std::ofstream(Folder / "Test.vizproject") << R"({ "name": "VizPsyche Tests", "assets": "assets" })";
		std::ofstream(Folder / "Test.paths.json") << R"({ "engine": "resources", "project": "Test.vizproject" })";
		REQUIRE(Paths::Init(Folder / "Test.paths.json") == "");
		std::ofstream(Folder / Brick) << R"({ "roughness": 0.75 })";

		Add("Second level");
		REQUIRE(SaveScene(Paths::Resolve("assets/b.scene"), TestScene));
		TestScene.Clear();
		Registry.emplace<TestRunner>(Add("Runner"));
		Registry.emplace<PointLight>(Add("Lamp")).Range = 8.0f;
		Registry.emplace<MeshRenderer>(Add("Box")).Surface = Assets::GetMaterial(Brick);
		const entt::entity post = Add("Post");
		TestScene.SetParent(Add("Sign"), post, false);
		REQUIRE(SaveAsPrefab(TestScene, post, Post));
		Runtime.SetRunning(false);
		REQUIRE(Document.Save("assets/a.scene"));
	}
	~PlayFixture()
	{
		Runtime.SetRunning(false);
		for (auto [entity, runner] : Registry.view<TestRunner>().each()) runner.Fault.clear();
		Registry.clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}

	entt::entity Add(const std::string& name)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		return entity;
	}
	entt::entity Get(const std::string& name)
	{
		for (const auto [entity, each] : Registry.view<Name>().each())
			if (each.Value == name) return entity;
		return entt::null;
	}
	TestRunner& GetRunner() { return Registry.get<TestRunner>(Get("Runner")); }

	void Start(const std::string& scene = "")
	{
		Document.Compare();
		Play.Start({ Document.GetText(), Document.GetPath(), Document.GetMaterialText(), {} }, scene);
	}

	template <typename Function>
	void RunGame(Function function)
	{
		try { function(); }
		catch (const std::exception& e)
		{
			LastFault = e.what();
			Play.OnFault();
		}
	}
	// As in Engine::Run()
	void Frame(double time = 0.02)
	{
		const auto load = [this]
		{
			bool isNew = false;
			RunGame([&] { isNew = Runtime.LoadWantedScene(); });
			if (isNew) IsBack |= Play.OnSceneLoaded();
		};
		load();
		if (std::exchange(WantsReload, false))
		{
			const std::string text = Play.KeepScene();
			Runtime.RestoreScene(text, Runtime.GetScenePath());
			load();
		}
		Clock.Advance(time);
		RunGame([&] { Runtime.SwitchBehaviours(); while (Clock.TakeStep()) Runtime.RunSystems(Phase::FixedStep, static_cast<float>(GameClock::StepTime)); });
		RunGame([&] { Runtime.Update(Clock.GetDelta(), Clock.GetStepFraction()); });
		Play.EndFrame();
	}
	std::string GetText() { return WriteSceneText(TestScene); }
};

TEST_CASE_FIXTURE(PlayFixture, "The stop brings back the scene, with and without a fresh library")
{
	SUBCASE("Fresh") { Play.Options.FreshLibrary = true; }
	SUBCASE("Not fresh") { Play.Options.FreshLibrary = false; }
	const std::string before = GetText();
	Start();
	CHECK(Play.IsPlaying());
	Frame();
	Frame();
	CHECK(TestRunner::s_Started == 1);
	CHECK(GetRunner().Way == doctest::Approx(0.04f));
	TestScene.Remove(Get("Lamp"));
	Add("Made by the game");
	Clock.SetScale(0.5f);
	Clock.SetPaused(true);

	Play.Stop();
	CHECK_FALSE(IsBack);
	Frame();
	CHECK(IsBack);
	CHECK(Play.GetState() == PlayState::Editing);
	CHECK(TestRunner::s_Destroyed == 1);
	CHECK_FALSE(Runtime.IsRunning());
	CHECK(GetText() == before);
	CHECK_FALSE(Clock.IsPaused());
	CHECK(Clock.GetScale() == 1.0f);

	// Nothing starts by itself
	Frame();
	CHECK(TestRunner::s_Started == 1);
}

TEST_CASE_FIXTURE(PlayFixture, "The game can open another scene, and play can begin with another one")
{
	const std::string before = GetText();
	SUBCASE("In the game")
	{
		Start();
		Frame();
		Runtime.SwitchScene("assets/b.scene");
	}
	SUBCASE("From the beginning")
	{
		Start("assets/b.scene");
		CHECK(Play.GetState() == PlayState::Starting);
		CHECK_FALSE(Runtime.IsRunning());  // Nothing of the open scene may start
	}
	Frame();
	CHECK(Play.IsPlaying());
	CHECK(Get("Second level") != entt::null);
	CHECK(Runtime.GetScenePath() == "assets/b.scene");
	Runtime.SwitchScene("assets/b.scene");  // Asked for in the last frame
	Play.Stop();
	Frame();
	CHECK(Runtime.GetScenePath() == "assets/a.scene");
	CHECK(GetText() == before);
	Frame();
	CHECK(GetText() == before);
}

TEST_CASE_FIXTURE(PlayFixture, "A scene that cannot be loaded starts nothing")
{
	const std::string before = GetText();
	Start("assets/none.scene");
	Frame();
	Frame();
	CHECK(Play.GetState() == PlayState::Editing);
	CHECK(TestRunner::s_Started == 0);
	CHECK(GetText() == before);
}

TEST_CASE_FIXTURE(PlayFixture, "Materials go back to their values from before the start, saved or not")
{
	const auto material = Assets::GetMaterial(Brick);
	SUBCASE("Saved") {}
	SUBCASE("Not saved") { material->Roughness = 0.5f; }
	const float before = material->Roughness;
	Start();
	Frame();
	material->Roughness = 0.1f;
	Play.Stop();
	Frame();
	CHECK(Registry.get<MeshRenderer>(Get("Box")).Surface->Roughness == doctest::Approx(before));
}

TEST_CASE_FIXTURE(PlayFixture, "Hold, one step, and on")
{
	Start();
	Frame();
	Play.Hold(true);
	const int updates = TestRunner::s_Updated;
	Frame();
	Frame();
	CHECK(TestRunner::s_Updated == updates);
	CHECK(TestRunner::s_Destroyed == 0);

	const float way = GetRunner().Way;
	Play.Step();
	Frame(0.09);
	Frame(0.09);
	CHECK(TestRunner::s_Updated == updates + 1);
	CHECK(GetRunner().Way == doctest::Approx(way + GameClock::StepTime));

	Play.Hold(false);
	Frame();
	CHECK(TestRunner::s_Updated == updates + 2);
	CHECK(TestRunner::s_Started == 1);

	// A step also holds a game that plays
	Play.Step();
	Frame();
	Frame();
	CHECK(Play.GetState() == PlayState::Held);
	CHECK(TestRunner::s_Updated == updates + 3);
	Play.Speed = 2.0f;
	Play.Hold(false);
	Frame();
	const float slow = GetRunner().Way;
	Frame(0.02);
	CHECK(GetRunner().Way == doctest::Approx(slow + 0.04f));
}

TEST_CASE_FIXTURE(PlayFixture, "An exception holds the game for good, and says who it was")
{
	const std::string before = GetText();
	SUBCASE("Hold")
	{
		Start();
		Frame();
		GetRunner().Fault = "update";
		Frame();
		CHECK(LastFault == "TestRunner of \"Runner\": no road");
		CHECK(Play.GetState() == PlayState::Broken);
		CHECK_FALSE(Play.CanStep());
		Play.Hold(false);
		Play.Step();
		const int updates = TestRunner::s_Updated;
		Frame();
		CHECK(TestRunner::s_Updated == updates);
		CHECK(Get("Runner") != entt::null);
		Play.Stop();
	}
	SUBCASE("Stop")
	{
		Play.Options.StopAtError = true;
		Start();
		Frame();
		GetRunner().Fault = "update";
		Frame();
	}
	SUBCASE("While it stops")
	{
		Play.Options.FreshLibrary = false;
		Start();
		Frame();
		GetRunner().Fault = "destroy";
		Play.Stop();
		Frame();
		CHECK(LastFault == "no end");
	}
	SUBCASE("A system")
	{
		Runtime.AddSystem("Rain", Phase::Update, [](Scene&, float) { throw std::runtime_error("no clouds"); });
		Start();
		Frame();
		CHECK(LastFault == "System \"Rain\": no clouds");
		Play.Stop();
	}
	Frame();
	CHECK(Play.GetState() == PlayState::Editing);
	CHECK(GetText() == before);
}

TEST_CASE_FIXTURE(PlayFixture, "A new build of the game while it plays")
{
	const std::string before = GetText();
	std::string first;
	CHECK(Play.CanReloadGame());
	Start("assets/b.scene");
	Frame();
	SUBCASE("Start again") { CHECK(Play.CanReloadGame()); }
	SUBCASE("Stop") { Play.Options.NewBuild = PlayOptions::Stop; }
	SUBCASE("Wait")
	{
		Play.Options.NewBuild = PlayOptions::Wait;
		CHECK_FALSE(Play.CanReloadGame());
	}
	const bool isAgain = Play.Options.NewBuild == PlayOptions::StartAgain;
	WantsReload = true;
	Frame();
	CHECK(Play.GetState() == PlayState::Editing);
	CHECK(GetText() == before);
	CHECK(Play.TakeRestart(first) == isAgain);
	CHECK(first == "assets/b.scene");
	CHECK_FALSE(Play.TakeRestart(first));  // Once
}

TEST_CASE_FIXTURE(PlayFixture, "Values can be kept, also those of a part of a prefab copy")
{
	Start();
	Frame();
	Registry.get<PointLight>(Get("Lamp")).Range = 3.0f;
	Registry.get<Transform>(Get("Sign")).Position.x = 7.0f;
	Registry.get<Transform>(Get("Box")).Position.x = 9.0f;  // Not kept
	const entt::entity made = Add("Made by the game");
	Play.Keep({ Get("Lamp"), Get("Sign"), made });
	Registry.get<PointLight>(Get("Lamp")).Range = 1.0f;  // Too late
	CHECK(Play.GetKeptCount() == 3);
	Play.Stop();
	Frame();
	CHECK(Registry.get<PointLight>(Get("Lamp")).Range == 8.0f);
	CHECK(Play.ApplyKept().size() == 2);
	CHECK(Registry.get<PointLight>(Get("Lamp")).Range == 3.0f);
	CHECK(Registry.get<Transform>(Get("Sign")).Position.x == 7.0f);
	CHECK(Registry.get<Transform>(Get("Box")).Position.x == 0.0f);
	CHECK(Get("Made by the game") == entt::null);
	CHECK(Play.ApplyKept().empty());
}

TEST_CASE_FIXTURE(PlayFixture, "The history goes on after the stop as if nothing had happened")
{
	Editor::History history(Runtime);
	Selection selection;
	history.Clear(GetText());
	Registry.get<PointLight>(Get("Lamp")).Range = 5.0f;
	history.Look(GetText(), selection, true);
	Start();
	Frame();
	TestScene.Remove(Get("Lamp"));
	Play.Stop();
	Frame();
	history.OnSceneRestored(GetText(), selection);
	CHECK_FALSE(history.Look(GetText(), selection, true));
	history.GoTo(0);
	Frame();
	CHECK(Registry.get<PointLight>(Get("Lamp")).Range == 8.0f);
}

TEST_CASE_FIXTURE(PlayFixture, "Fifty plays leave nothing behind")
{
	const std::string before = GetText();
	const size_t entities = Registry.view<Name>().size();
	for (int i = 0; i < 50; i++)
	{
		Start();
		Frame();
		Add("Made by the game");
		Play.Stop();
		Frame();
	}
	CHECK(TestRunner::s_Started == 50);
	CHECK(TestRunner::s_Destroyed == 50);
	CHECK(GetText() == before);
	CHECK(Registry.view<Name>().size() == entities);
}

// Tests/src/GameLibraryTests.cpp
// Chapter 66d: The Game as a Library — loads the small game in Tests/game, and nothing of it may be left. Works without a window.

#include <doctest.h>

#include "../game/TestGame.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/GameLibrary.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Messages.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/UUID.h>
#include <VizEngine/Log.h>
#include <spdlog/sinks/ostream_sink.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

// A component of the application, which was there before the game
struct TestHostValue { int Value = 0; };
static int s_RemovedHostValues = 0;
static void OnHostValueRemoved(entt::registry&, entt::entity) { s_RemovedHostValues++; }

static entt::registry* s_CalledWith = nullptr;
static void OnHostEntity(entt::registry& registry, entt::entity) { s_CalledWith = &registry; }

struct GameFixture
{
	fs::path Folder = fs::temp_directory_path() / ("VizPsycheGameTests-" + UUID::Create().ToText());
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	entt::registry& Registry = TestScene.GetRegistry();
	GameLibrary Game{ Runtime };
	TestGameOrder Order;
	int HostCalls = 0;
	std::ostringstream Log;
	std::shared_ptr<spdlog::sinks::ostream_sink_mt> Sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(Log);

	GameFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<TestHostValue>("TestHostValue").OnRemoved<&OnHostValueRemoved>();
			return true;
		}();
		(void)s_Once;
		fs::remove_all(Folder);
		fs::create_directories(Folder);
		Runtime.AddSystem("Host", Phase::Update, [this](Scene&, float) { HostCalls++; });
		VizEngine::Log::GetCoreLogger()->sinks().push_back(Sink);
	}
	~GameFixture()
	{
		VizEngine::Log::GetCoreLogger()->sinks().pop_back();
		fs::remove_all(Folder);
	}

	bool Load(const std::string& what = "")
	{
		Order.What = what;
		Order.Calls.clear();
		Registry.ctx().insert_or_assign(&Order);  // It goes with the game
		return Game.Load(TEST_GAME);
	}

	bool HasLogged(const std::string& text) const { return Log.str().find(text) != std::string::npos; }
	bool HasCalled(char letter) const { return Order.Calls.find(letter) != std::string::npos; }

	// Everything that would call into the library if something were left
	void UseScene()
	{
		Order.Calls.clear();
		const int hostCalls = HostCalls;
		const int removed = s_RemovedHostValues;

		const entt::entity parent = TestScene.Create("Parent"), child = TestScene.Create("Child");
		for (entt::entity entity : { parent, child })
		{
			Registry.emplace<PointLight>(entity);
			Registry.emplace<Transform>(entity);
			Registry.emplace<TestHostValue>(entity);
		}
		CHECK(TestScene.SetParent(child, parent));
		Runtime.SwitchBehaviours();
		Runtime.Update(0.1f, 1.0f);
		CHECK(Registry.valid(TestScene.Duplicate(parent)));
		TestScene.Remove(child);
		CHECK(TestScene.GetChildren(parent).empty());  // The own functions of Scene are connected
		TestScene.Clear();

		CHECK(HostCalls == hostCalls + 1);
		CHECK(s_RemovedHostValues == removed + 4);
		CHECK(Order.Calls == "");
	}

	void CheckIsGone()
	{
		CHECK(!Game.IsLoaded());
		CHECK(!HasLogged("still in memory"));
		CHECK(!ComponentRegistry::Find("GameValue"));
		CHECK(!ComponentRegistry::Find("GameStory"));
		CHECK(Messages::GetAll().size() == m_Messages);
		CHECK(Runtime.GetSystems().size() == 1);
		UseScene();
	}

private:
	size_t m_Messages = Messages::GetAll().size();
};

TEST_CASE_FIXTURE(GameFixture, "Load, use and unload a game, ten times")
{
	const entt::entity old = TestScene.Create("Before the game");
	const std::string material = Paths::ToUtf8(Folder / "game.material");
	for (int i = 0; i < 10; i++)
	{
		CAPTURE(i);
		Order.MaterialFile = material;
		REQUIRE(Load());
		CHECK(Order.Loads == 1);  // Else the old library was still there
		REQUIRE(ComponentRegistry::Find("GameValue"));

		// Everything of the game works: system, message, function of a component
		Runtime.SwitchBehaviours();
		Runtime.Update(0.1f, 1.0f);
		CHECK(HasCalled('s'));
		for (entt::entity entity : TestScene.GetRoots())
			Messages::Send(TestScene, entity, MessageName{ "GameMessage" });
		CHECK(HasCalled('m'));
		TestScene.Remove(TestScene.Duplicate(TestScene.GetRoots().back()));
		CHECK(HasCalled('v'));

		Order.Calls.clear();
		Game.Unload();
		CHECK(HasCalled('t'));  // The local object of a coroutine that waits
		CHECK(HasCalled('d'));
		CHECK(HasCalled('c'));
		CHECK(!Registry.valid(old));
		CheckIsGone();
		CHECK(!Registry.valid(old));  // Also not when its number has been used again

		const auto assets = Assets::GetList();
		CHECK(std::none_of(assets.begin(), assets.end(), [&](const auto& asset) { return asset.ID == material; }));
	}
}

TEST_CASE_FIXTURE(GameFixture, "The functions of the game are connected without a scene file")
{
	REQUIRE(Load());
	Order.Calls.clear();
	Registry.clear();  // Not through Scene, which ends the behaviours itself
	CHECK(HasCalled('v'));
}

TEST_CASE_FIXTURE(GameFixture, "The new registry keeps the entities and knows itself")
{
	const entt::entity old = TestScene.Create("Old");
	Registry.ctx().emplace<int>(5);
	Registry.on_destroy<entt::entity>().connect<&OnHostEntity>();
	TestScene.Renew();

	CHECK(!Registry.valid(old));  // Also without Clear() before
	CHECK(TestScene.GetRoots().empty());
	CHECK(!Registry.ctx().contains<int>());
	CHECK(s_CalledWith == nullptr);

	// EnTT gives each function the registry from a pointer in the list of the entities
	Registry.on_construct<entt::entity>().connect<&OnHostEntity>();
	CHECK(TestScene.Create("New") != old);
	CHECK(s_CalledWith == &Registry);
	s_CalledWith = nullptr;
}

TEST_CASE_FIXTURE(GameFixture, "A game that throws leaves nothing behind")
{
	SUBCASE("At the start") { CHECK(!Load("throw")); CHECK(HasLogged("thrown at the start")); }
	SUBCASE("At the start, with a class of its own") { CHECK(!Load("throw own class")); CHECK(HasLogged("own class of the game")); }
	SUBCASE("At the start, and no exception class") { CHECK(!Load("throw a number")); CHECK(HasLogged("Unknown exception")); }
	SUBCASE("At the end")
	{
		REQUIRE(Load("throw at the end"));
		Order.Calls.clear();
		Game.Unload();
		CHECK(HasLogged("own class of the game"));
		CHECK(HasCalled('v'));  // The second Clear() still calls the functions of the components
	}
	CheckIsGone();

	REQUIRE(Load());  // And the next one works
	CHECK(Order.Loads == 1);
}

TEST_CASE_FIXTURE(GameFixture, "A file that is no fitting game is refused")
{
	fs::path file = Folder / "game.so";
	std::string reason = "Cannot load the game";
	SUBCASE("Missing") {}
	SUBCASE("Empty") { std::ofstream{ file }; }
	SUBCASE("Something else") { std::ofstream{ file } << "This is a text, and not a library"; }
	SUBCASE("A library without VP_GAME()") { file = TEST_ENGINE; reason = "is not a game"; }
	SUBCASE("From another build") { file = TEST_WRONG_GAME; reason = "engine 0.1, GCC 1.0, Release"; }

	CHECK(!Game.Load(file));
	CHECK(HasLogged(reason));
	CHECK(!Game.IsLoaded());
	Game.Unload();  // Does nothing
	CHECK(Runtime.GetSystems().size() == 1);
}

TEST_CASE_FIXTURE(GameFixture, "A second Load() unloads the first game, and so does the destructor")
{
	REQUIRE(Load());
	Registry.ctx().insert_or_assign(&Order);
	{
		GameLibrary other(Runtime);
		CHECK(!other.IsLoaded());
	}
	CHECK(Game.IsLoaded());
	CHECK(!Game.Load(Folder / "missing.so"));
	CheckIsGone();
}

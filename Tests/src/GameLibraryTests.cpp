// Tests/src/GameLibraryTests.cpp
// Chapter 66d: The Game as a Library — loads the small game in Tests/game, and nothing of it may be left. Works without a window.
// Chapter 66e: Reloading the Game — a new build replaces the game, and one that does not work changes nothing.
// Chapter 67f: Never Losing Work — the application hears of it before the scene goes.
// Chapter 71f: Play Mode — the same build again, with new static variables.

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
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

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
	TestGameOrder Order;
	int LetGo = 0;
	GameLibrary Game{ Runtime, [this]
	{
		LetGo++;
		Order.Kept.reset();
		Registry.ctx().insert_or_assign(&Order);  // For the next version (Chapter 66e)
	} };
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
		Game.Unload();  // Windows does not delete a loaded library
		fs::remove_all(Folder);
	}

	bool Load(const std::string& what = "")
	{
		Order.What = what;
		Order.Calls.clear();
		Registry.ctx().insert_or_assign(&Order);  // It goes with the game
		return Game.Load(TEST_GAME);
	}

	// What a build does, without a compiler (Chapter 66e)
	fs::path Built = Folder / "build" / "game.so", Stamp = Folder / "build" / "game.so.stamp", Copies = Folder / "copies";
	int Builds = 0;
	void Build(const char* library)
	{
		fs::create_directories(Built.parent_path());
		fs::remove(Stamp);
		fs::copy_file(library, Built, fs::copy_options::overwrite_existing);
		std::ofstream{ Stamp };
		fs::last_write_time(Stamp, fs::last_write_time(Stamp) + std::chrono::seconds(++Builds));
	}
	bool LoadBuild(const std::string& what = "")
	{
		Order.What = what;
		Registry.ctx().insert_or_assign(&Order);
		return Game.Load(Built, Copies);
	}
	// Two calls, because FileWatch waits until a file is quiet
	bool Reload()
	{
		CHECK(!Game.ReloadChanged());
		return Game.ReloadChanged();
	}
	size_t CountCopies() const
	{
		size_t count = 0;
		if (!fs::exists(Copies)) return 0;
		for (const auto& entry : fs::recursive_directory_iterator(Copies)) count += entry.is_regular_file();
		return count;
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

// ----- Chapter 66e -----

TEST_CASE_FIXTURE(GameFixture, "A new build replaces the game, ten times")
{
	Build(TEST_GAME);
	REQUIRE(LoadBuild());
	CHECK(Order.Version == 1);
	CHECK(!Reload());  // Nothing new

	for (int i = 0; i < 10; i++)
	{
		CAPTURE(i);
		const int version = i % 2 == 0 ? 2 : 1;
		const entt::entity old = TestScene.Create("Old");
		Order.Calls.clear();
		LetGo = 0;
		Build(version == 2 ? TEST_GAME_2 : TEST_GAME);
		REQUIRE(Reload());
		CHECK(Order.Version == version);
		CHECK(Order.Loads == 1);
		CHECK(HasCalled('k'));  // While the old library was still there
		CHECK(LetGo == 1);
		CHECK(!Registry.valid(old));
		CHECK(CountCopies() == 1);

		Order.Calls.clear();
		Runtime.SwitchBehaviours();
		Runtime.Update(0.1f, 1.0f);
		CHECK(Order.Calls == "s");
		CHECK(!Game.ReloadChanged());
	}

	Game.Unload();
	CheckIsGone();
	CHECK(CountCopies() == 0);
	CHECK(fs::exists(Built));
}

TEST_CASE_FIXTURE(GameFixture, "A new build that cannot be loaded changes nothing")
{
	Build(TEST_GAME);
	REQUIRE(LoadBuild());
	const entt::entity entity = TestScene.Create("Still there");
	Order.Calls.clear();

	std::string reason;
	SUBCASE("From another engine") { Build(TEST_WRONG_GAME); reason = "The engine has changed"; }
	SUBCASE("No library") { Build(__FILE__); reason = "Cannot load the game"; }
	SUBCASE("The linker is still writing") { fs::remove(Stamp); std::ofstream{ Built } << "the first half"; }
	SUBCASE("The library is missing") { Build(TEST_GAME_2); fs::remove(Built); reason = "Cannot copy the game"; }

	CHECK(!Reload());
	CHECK(HasLogged(reason));
	CHECK(Registry.valid(entity));
	CHECK(CountCopies() == 1);
	Runtime.Update(0.1f, 1.0f);
	CHECK(HasCalled('s'));

	Build(TEST_GAME_2);  // Repaired
	CHECK(Reload());
	CHECK(Order.Version == 2);
}

TEST_CASE_FIXTURE(GameFixture, "The application can still read the scene before the old game goes")
{
	Build(TEST_GAME);
	REQUIRE(LoadBuild());
	const entt::entity entity = TestScene.Create("Mine");
	int calls = 0;
	const auto look = [&]
	{
		calls++;
		CHECK(Registry.valid(entity));
		CHECK(ComponentRegistry::Find("GameValue"));
		CHECK(Order.Version == 1);
	};

	Build(TEST_WRONG_GAME);  // Refused, so nothing goes
	CHECK(!Game.ReloadChanged(look));
	CHECK(!Game.ReloadChanged(look));
	CHECK(calls == 0);

	Build(TEST_GAME_2);
	CHECK(!Game.ReloadChanged(look));
	CHECK(Game.ReloadChanged(look));
	CHECK(calls == 1);
	CHECK(!Registry.valid(entity));
	CHECK(Order.Version == 2);
}

TEST_CASE_FIXTURE(GameFixture, "If the new game throws, the old one comes back")
{
	// An empty scene
	const fs::path scene = Folder / "asked.scene";
	std::ofstream(scene) << R"({ "Version": 2, "Entities": [] })";
	Order.SceneFile = Paths::ToUtf8(scene);
	Build(TEST_GAME);

	SUBCASE("The old one still works")
	{
		REQUIRE(LoadBuild("throw in version 2"));
		Order.Calls.clear();
		Build(TEST_GAME_2);
		CHECK(Reload());
		CHECK(HasLogged("thrown by the new one"));
		CHECK(Game.IsLoaded());
		CHECK(Order.Version == 1);
		CHECK(Order.Loads == 1);  // A fresh one, without the old values
		CHECK(CountCopies() == 1);
	}
	SUBCASE("The old one throws too")
	{
		REQUIRE(LoadBuild());
		Order.What = "throw";
		Build(TEST_GAME_2);
		CHECK(Reload());
		CheckIsGone();
		CHECK(CountCopies() == 0);

		Build(TEST_GAME);  // There is no old one now
		CHECK(Reload());
		CHECK(!HasLogged("Cannot load the game"));
	}
	CHECK(!Runtime.LoadWantedScene());  // Nobody wants what the new one has asked for

	Order.What = "ask for a scene";
	Build(TEST_GAME_2);
	CHECK(Reload());
	CHECK(Order.Version == 2);
	CHECK(Runtime.LoadWantedScene());
	CHECK(Runtime.GetScenePath() == Order.SceneFile);

	Build(TEST_GAME);
	CHECK(Reload());
	CHECK(Runtime.GetScenePath() == Order.SceneFile);  // The engine loads this one again
}

TEST_CASE_FIXTURE(GameFixture, "A game is only copied when it is complete")
{
	SUBCASE("At the start")
	{
		Build(TEST_GAME);
		fs::remove(Stamp);
		CHECK(!LoadBuild());
		CHECK(HasLogged("There is no complete game"));
		CHECK(CountCopies() == 0);
	}
	SUBCASE("While one build follows the other")
	{
		Build(TEST_GAME);
		REQUIRE(LoadBuild());
		std::atomic<bool> isDone = false;
		std::thread linker([&]
		{
			for (int i = 0; !isDone; i++)
			{
				fs::remove(Stamp);
				std::ofstream{ Built } << "the first half";
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
				Build(TEST_GAME_2);
				std::this_thread::sleep_for(std::chrono::milliseconds(i % 8 * 2));  // So the next one comes at any moment of a copy
			}
		});
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
		while (std::chrono::steady_clock::now() < end) Game.ReloadChanged();
		isDone = true;
		linker.join();
		if (!Game.ReloadChanged()) Game.ReloadChanged();
		CHECK(Order.Version == 2);
		CHECK(!HasLogged("Cannot"));
		CHECK(CountCopies() == 1);
	}
}

TEST_CASE_FIXTURE(GameFixture, "Copies of players that have crashed are deleted")
{
	const fs::path dead = Copies / "999999999" / "game-1.so", other = Copies / "1" / "game-1.so";
	for (const fs::path& copy : { dead, other })
	{
		fs::create_directories(copy.parent_path());
		std::ofstream{ copy };
	}
	Build(TEST_GAME);
	REQUIRE(LoadBuild());
	CHECK(!fs::exists(dead.parent_path()));
#ifndef _WIN32  // There, the system protects the files that are in use
	CHECK(fs::exists(other));  // The first process of the system still runs
#endif
}

TEST_CASE_FIXTURE(GameFixture, "Without a folder for copies, nothing is copied or loaded again")
{
	Build(TEST_GAME);
	REQUIRE(LoadBuild());
	REQUIRE(Game.Load(Built));  // From now on
	CHECK(CountCopies() == 0);
	fs::last_write_time(Stamp, fs::last_write_time(Stamp) + std::chrono::seconds(5));
	CHECK(!Reload());
	CHECK(!HasLogged("Cannot"));
	Game.Unload();
	CHECK(fs::exists(Built));
}

TEST_CASE_FIXTURE(GameFixture, "Loading the same build again makes its static variables new")
{
	Build(TEST_GAME);
	REQUIRE(LoadBuild());
	bool isAsked = false;
	const auto ask = [&]
	{
		isAsked = true;
		CHECK(Game.IsLoaded());
		CHECK_FALSE(Registry.view<Name>().empty());  // The scene is still there
	};
	Game.LoadAgain(ask);
	CHECK(isAsked);
	CHECK(Game.IsLoaded());
	CHECK(Order.Loads == 1);
	CHECK(CountCopies() == 1);
	CHECK(LetGo == 1);

	// A new build is still found
	Build(TEST_GAME_2);
	CHECK(Reload());
	CHECK(Order.Version == 2);
	CHECK(CountCopies() == 1);
	Game.Unload();
	UseScene();
}

TEST_CASE_FIXTURE(GameFixture, "Without a game, only the question comes")
{
	bool isAsked = false;
	Game.LoadAgain([&] { isAsked = true; });
	CHECK(isAsked);
	CHECK_FALSE(Game.IsLoaded());
}

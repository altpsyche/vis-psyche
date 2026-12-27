// Tests/game/TestGame.cpp
// Chapter 66d: A game that leaves something in every place where the engine keeps something.
// Chapter 66e: Compiled twice, as version 1 and 2.

#include "TestGame.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Behaviour.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/GameLibrary.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Messages.h>

#include <memory>
#include <stdexcept>
#include <string>

using namespace VizEngine;

inline int s_Loads = 0;  // "inline": GCC would keep the library in memory because of this one
static TestGameOrder* s_Order = nullptr;

struct GameValue { std::string Text = "long enough to have its own memory"; };
struct GameSecret { std::string Text = "nobody has registered this component"; };
struct GameContext
{
	~GameContext() { s_Order->Calls += "c"; }
};
struct GameMessage {};

static void OnValueRemoved(entt::registry&, entt::entity) { s_Order->Calls += "v"; }
static void OnLight(entt::registry&, entt::entity) { s_Order->Calls += "l"; }
static void OnEntity(entt::registry&, entt::entity) { s_Order->Calls += "e"; }

// Its class exists only in the library
struct GameError : std::exception
{
	const char* what() const noexcept override { return "own class of the game"; }
};

struct GameStory : Behaviour
{
	struct Local { ~Local() { s_Order->Calls += "t"; } };

	void OnStart() override
	{
		Run(WaitForever());
		After(1000.0f, [text = std::string("long enough to have its own memory")] { (void)text; });
	}
	void OnGameMessage(const GameMessage&, entt::entity) { s_Order->Calls += "m"; }
	void OnDestroy() override
	{
		s_Order->Calls += "d";
		if (s_Order->What == "throw at the end") throw GameError();
	}

	Task WaitForever()
	{
		const Local local;
		co_await Seconds{ 1000.0f };
	}
};

VP_GAME(SceneRuntime& runtime)
{
	Scene& scene = runtime.GetScene();
	entt::registry& registry = scene.GetRegistry();
	s_Order = registry.ctx().get<TestGameOrder*>();
	s_Order->Loads = ++s_Loads;
	s_Order->Version = TEST_GAME_VERSION;
	s_Order->Kept = std::shared_ptr<void>(nullptr, [](void*) { s_Order->Calls += "k"; });

	ComponentRegistry::Register<GameValue>("GameValue").Field("Text", &GameValue::Text).OnRemoved<&OnValueRemoved>();
	ComponentRegistry::Register<GameStory>("GameStory").Receives<&GameStory::OnGameMessage>();
	ComponentRegistry::Register<GameValue>("GameValue").Field("Text", &GameValue::Text);  // Refused, but the engine keeps it
	Messages::Register<GameMessage>("GameMessage");
	runtime.AddSystem("Game", Phase::Update, [text = std::string("long enough to have its own memory")](Scene&, float)
		{ s_Order->Calls += "s"; });

	const entt::entity entity = scene.Create("Entity of the game");
	registry.emplace<GameValue>(entity);
	registry.emplace<GameSecret>(entity);
	registry.emplace<GameStory>(entity);

	registry.ctx().emplace<GameContext>();
	registry.on_construct<PointLight>().connect<&OnLight>();
	registry.on_construct<entt::entity>().connect<&OnEntity>();
	registry.on_destroy<entt::entity>().connect<&OnEntity>();
	registry.group<PointLight>(entt::get<Transform>);

	if (!s_Order->MaterialFile.empty()) Assets::SaveMaterial(std::make_shared<Material>(), s_Order->MaterialFile);

	if (s_Order->What == "ask for a scene") runtime.SwitchScene(s_Order->SceneFile);
	if (s_Order->What == "throw in version 2" && TEST_GAME_VERSION == 2)
	{
		runtime.SwitchScene(s_Order->SceneFile);
		throw std::runtime_error("thrown by the new one");
	}
	if (s_Order->What == "throw") throw std::runtime_error("thrown at the start");
	if (s_Order->What == "throw own class") throw GameError();
	if (s_Order->What == "throw a number") throw 5;
	if (s_Order->What == "throw at the end") runtime.SwitchBehaviours();  // OnDestroy() only comes after OnStart()
}

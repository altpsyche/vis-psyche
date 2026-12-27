// Tests/src/MessageTests.cpp
// Chapter 66b: Messages — who receives them and when, circles, and names in files. Works without a window.

#include <doctest.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Behaviour.h>
#include <VizEngine/Core/ComponentFile.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Messages.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Core/SceneRuntime.h>
#include <VizEngine/Log.h>
#include <spdlog/sinks/ostream_sink.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

struct TestPush {};
struct TestPull {};
struct TestHit { int Damage = 0; };
struct TestNobody {};

static std::string s_Calls;

// Writes a letter for each call. A test can put more into the functions
struct TestReceiver : Behaviour
{
	entt::entity Target = entt::null;
	MessageName Message;
	int Damage = 0;
	entt::entity Sender = entt::null;
	std::function<void(TestReceiver&)> InStart, InPush, InDestroy;

	void OnStart() override { s_Calls += "S"; if (InStart) InStart(*this); }
	void OnEnable() override { s_Calls += "E"; }
	void OnDisable() override { s_Calls += "D"; }
	void OnDestroy() override { s_Calls += "X"; if (InDestroy) InDestroy(*this); }

	void OnPush(const TestPush&, entt::entity sender) { s_Calls += "p"; Sender = sender; if (InPush) InPush(*this); }
	void OnHit(const TestHit& hit, entt::entity) { s_Calls += "h"; Damage += hit.Damage; }
};

// Two classes that receive the same message, the second one with a function of its base class
struct TestBell : Behaviour
{
	int Rings = 0;
	std::function<void()> InPush;
	void OnPush(const TestPush&, entt::entity) { s_Calls += "b"; Rings++; if (InPush) InPush(); }
};
struct TestOther { int Value = 7; };
struct TestGong : TestOther, TestBell {};

struct MessageFixture
{
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	entt::registry& Registry = TestScene.GetRegistry();
	std::ostringstream Log;
	std::shared_ptr<spdlog::sinks::ostream_sink_mt> Sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(Log);

	MessageFixture()
	{
		static const bool s_Once = []
		{
			Messages::Register<TestPush>("TestPush");
			Messages::Register<TestPull>("TestPull");
			ComponentRegistry::Register<TestReceiver>("TestReceiver")
				.Field("Target", &TestReceiver::Target)
				.Field("Message", &TestReceiver::Message)
				.Receives<&TestReceiver::OnPush>()
				.Receives<&TestReceiver::OnHit>();
			ComponentRegistry::Register<TestBell>("TestBell").Receives<&TestBell::OnPush>();
			ComponentRegistry::Register<TestGong>("TestGong").Receives<&TestGong::OnPush>();
			return true;
		}();
		(void)s_Once;
		ComponentRegistry::ConnectHooks(Registry);
		VizEngine::Log::GetCoreLogger()->sinks().push_back(Sink);
		s_Calls.clear();
	}
	~MessageFixture() { VizEngine::Log::GetCoreLogger()->sinks().pop_back(); }

	entt::entity Create(entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create("Entity");
		Registry.emplace<Transform>(entity);
		TestScene.SetParent(entity, parent);
		return entity;
	}

	entt::entity CreateReceiver(entt::entity parent = entt::null)
	{
		const entt::entity entity = Create(parent);
		Registry.emplace<TestReceiver>(entity);
		return entity;
	}

	TestReceiver& Get(entt::entity entity) { return Registry.get<TestReceiver>(entity); }
	int Push(entt::entity entity) { return Messages::Send(TestScene, entity, TestPush{}); }

	int CountInLog(const std::string& text)
	{
		int count = 0;
		const std::string log = Log.str();
		for (size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) count++;
		return count;
	}
};

// ----- Delivery (decisions 1, 2 and 4) -----

TEST_CASE_FIXTURE(MessageFixture, "A message arrives at once, with its data and its sender")
{
	const entt::entity receiver = CreateReceiver();
	const entt::entity sender = Create();
	Runtime.SwitchBehaviours();
	s_Calls.clear();
	CHECK(Messages::Send(TestScene, receiver, TestHit{ 3 }, sender) == 1);
	CHECK(Get(receiver).Damage == 3);
	CHECK(Messages::Send(TestScene, receiver, TestPush{}, sender) == 1);
	CHECK(Get(receiver).Sender == sender);
	CHECK(Push(receiver) == 1);
	CHECK((Get(receiver).Sender == entt::null));
	CHECK(s_Calls == "hpp");
}

TEST_CASE_FIXTURE(MessageFixture, "Send() says how many have received it")
{
	const entt::entity receiver = CreateReceiver();
	Registry.emplace<TestBell>(receiver);
	Registry.emplace<TestGong>(receiver);
	CHECK(Push(receiver) == 3);
	CHECK(s_Calls == "SEpbb");  // In the order of Register()
	CHECK(Registry.get<TestGong>(receiver).Rings == 1);
	CHECK(Registry.get<TestGong>(receiver).Value == 7);

	CHECK(Messages::Send(TestScene, receiver, TestNobody{}) == 0);
	CHECK(Push(Create()) == 0);
	CHECK(Push(entt::null) == 0);
	TestScene.Remove(receiver);
	CHECK(Push(receiver) == 0);
}

TEST_CASE_FIXTURE(MessageFixture, "Children do not get the message")
{
	const entt::entity parent = CreateReceiver();
	CreateReceiver(parent);
	CHECK(Push(parent) == 1);
	CHECK(s_Calls == "SEp");
}

// ----- The state of the receiver (decisions 2 and 10) -----

TEST_CASE_FIXTURE(MessageFixture, "A receiver that is New starts first, and only once")
{
	const entt::entity receiver = CreateReceiver();
	CHECK(Push(receiver) == 1);
	CHECK(s_Calls == "SEp");
	CHECK(Get(receiver).GetEntity() == receiver);
	Runtime.SwitchBehaviours();
	CHECK(s_Calls == "SEp");
}

TEST_CASE_FIXTURE(MessageFixture, "A receiver that is Off comes on first, if nothing switches it off any more")
{
	const entt::entity parent = Create();
	const entt::entity receiver = CreateReceiver(parent);
	Runtime.SwitchBehaviours();
	const auto set = [&](bool on)
	{
		SUBCASE("Field") { Get(receiver).Enabled = on; }
		SUBCASE("Entity") { TestScene.SetEnabled(receiver, on); }
		SUBCASE("Parent") { TestScene.SetEnabled(parent, on); }
	};
	set(false);
	s_Calls.clear();
	CHECK(Push(receiver) == 0);  // Switched off in this frame, but its state is still On
	CHECK(Get(receiver).GetState() == BehaviourState::On);
	Runtime.SwitchBehaviours();
	CHECK(Push(receiver) == 0);
	CHECK(s_Calls == "D");

	Get(receiver).Enabled = true;
	TestScene.SetEnabled(receiver, true);
	TestScene.SetEnabled(parent, true);
	CHECK(Push(receiver) == 1);
	CHECK(s_Calls == "DEp");
}

TEST_CASE_FIXTURE(MessageFixture, "New and switched off: no start and no message")
{
	const entt::entity receiver = CreateReceiver();
	Get(receiver).Enabled = false;
	CHECK(Push(receiver) == 0);
	CHECK(s_Calls == "");
	CHECK(Get(receiver).GetState() == BehaviourState::New);
}

TEST_CASE_FIXTURE(MessageFixture, "A receiver in state Starting gets the message")
{
	const entt::entity receiver = CreateReceiver();
	Get(receiver).InStart = [this](TestReceiver& self) { CHECK(Push(self.GetEntity()) == 1); };
	Runtime.SwitchBehaviours();
	CHECK(s_Calls == "SpE");
}

TEST_CASE_FIXTURE(MessageFixture, "A receiver that switches itself off at its start gets nothing")
{
	const entt::entity receiver = CreateReceiver();
	Get(receiver).InStart = [](TestReceiver& self) { self.Enabled = false; };
	CHECK(Push(receiver) == 0);
	CHECK(s_Calls == "SE");
}

TEST_CASE_FIXTURE(MessageFixture, "A receiver can switch off the next one")
{
	const entt::entity receiver = CreateReceiver();
	Registry.emplace<TestBell>(receiver);
	Runtime.SwitchBehaviours();
	Get(receiver).InPush = [&](TestReceiver&) { Registry.get<TestBell>(receiver).Enabled = false; };
	CHECK(Push(receiver) == 1);
	CHECK(Registry.get<TestBell>(receiver).Rings == 0);
}

// ----- Circles and exceptions (decisions 2 and 11) -----

TEST_CASE_FIXTURE(MessageFixture, "A circle ends after 32 messages, also with two sends per function")
{
	const entt::entity first = CreateReceiver();
	const entt::entity second = CreateReceiver();
	Runtime.SwitchBehaviours();
	Get(first).InPush = [=, this](TestReceiver&) { Push(second); Push(second); };
	Get(second).InPush = [=, this](TestReceiver&) { Push(first); Push(first); };
	s_Calls.clear();
	CHECK(Push(first) == 1);
	CHECK(s_Calls == std::string(Messages::MaxDepth, 'p'));
	CHECK(CountInLog("messages inside of each other") == 1);
	CHECK(CountInLog("TestPush") == 1);

	// Afterwards everything works again
	Get(second).InPush = nullptr;
	s_Calls.clear();
	CHECK(Push(first) == 1);
	CHECK(s_Calls == "ppp");
}

TEST_CASE_FIXTURE(MessageFixture, "32 messages inside of each other are fine")
{
	const entt::entity receiver = CreateReceiver();
	Runtime.SwitchBehaviours();
	int left = Messages::MaxDepth - 1;
	Get(receiver).InPush = [&](TestReceiver&) { if (left-- > 0) CHECK(Push(receiver) == 1); };
	s_Calls.clear();
	Push(receiver);
	CHECK(s_Calls.size() == Messages::MaxDepth);
	CHECK(Log.str().empty());
}

TEST_CASE_FIXTURE(MessageFixture, "After an exception in a receiver, messages and removing still work")
{
	const entt::entity receiver = CreateReceiver();
	const entt::entity other = CreateReceiver();
	Runtime.SwitchBehaviours();
	Get(receiver).InPush = [](TestReceiver&) { throw std::runtime_error("oops"); };
	for (int i = 0; i < Messages::MaxDepth + 1; i++)
		CHECK_THROWS_AS(Push(receiver), std::runtime_error);
	CHECK(Push(other) == 1);
	CHECK(Log.str().empty());
	TestScene.Remove(other);
	CHECK_FALSE(Registry.valid(other));
}

// ----- Stopped, and at the end (decisions 2, 7 and 9) -----

TEST_CASE_FIXTURE(MessageFixture, "While the game is stopped, nobody gets a message")
{
	const entt::entity receiver = CreateReceiver();
	Runtime.SetRunning(false);
	CHECK(Push(receiver) == 0);
	CHECK(Messages::Send(TestScene, receiver, MessageName{ "TestPush" }) == 0);
	CHECK(s_Calls == "");
	Runtime.SetRunning(true);
	CHECK(Push(receiver) == 1);
	Runtime.SetRunning(false);
	Runtime.Clear();
	CHECK(Runtime.IsRunning());
}

TEST_CASE_FIXTURE(MessageFixture, "While the scene is being cleared, nobody gets a message")
{
	const entt::entity one = CreateReceiver();
	const entt::entity two = CreateReceiver();
	Runtime.SwitchBehaviours();
	int received = 0;
	Get(one).InDestroy = [&](TestReceiver&) { received += Push(two); };
	Get(two).InDestroy = [&](TestReceiver&) { received += Push(one); };
	SUBCASE("Clear")
	{
		s_Calls.clear();
		TestScene.Clear();
		CHECK(s_Calls == "DXDX");
	}
	SUBCASE("With an exception")
	{
		Get(CreateReceiver()).InDestroy = [](TestReceiver&) { throw std::runtime_error("oops"); };
		Runtime.SwitchBehaviours();
		CHECK_THROWS_AS(TestScene.EndBehaviours(), std::runtime_error);
	}
	CHECK(received == 0);
	CHECK(Push(CreateReceiver()) == 1);  // In the next scene
}

TEST_CASE_FIXTURE(MessageFixture, "A behaviour that ends can send, but starts nobody")
{
	const entt::entity parent = CreateReceiver();
	const entt::entity counter = CreateReceiver();
	Runtime.SwitchBehaviours();
	const entt::entity brandNew = CreateReceiver();
	const entt::entity child = CreateReceiver(parent);
	int toCounter = 0, toNew = 0, toChild = 0, toItself = 0;
	Get(parent).InDestroy = [&](TestReceiver& self)
	{
		toCounter = Push(counter);
		toNew = Push(brandNew);
		toChild = Push(child);
		toItself = Push(self.GetEntity());
	};
	s_Calls.clear();
	SUBCASE("Entity") { TestScene.Remove(parent); }
	SUBCASE("Behaviour") { TestScene.RemoveBehaviour<TestReceiver>(parent); }
	SUBCASE("Inspector") { ComponentRegistry::Find("TestReceiver")->Remove(Registry, parent); }
	CHECK(s_Calls == "DXp");
	CHECK(toCounter == 1);
	CHECK(toNew == 0);
	CHECK(toChild == 0);
	CHECK(toItself == 0);
	CHECK(Get(brandNew).GetState() == BehaviourState::New);
	CHECK(Push(brandNew) == 1);
}

// ----- Sending from outside of a behaviour (decision 8) -----

TEST_CASE_FIXTURE(MessageFixture, "A receiver removes its entity, and the message came from a system")
{
	const entt::entity receiver = CreateReceiver();
	Registry.emplace<TestBell>(receiver);
	Get(receiver).InPush = [this](TestReceiver& self) { TestScene.Remove(self.GetEntity()); };
	Runtime.AddSystem("Test", Phase::Update, [&](Scene&, float)
	{
		if (!Registry.valid(receiver)) return;
		CHECK(Push(receiver) == 2);  // The second one also gets it
		CHECK(Registry.valid(receiver));
	});
	Runtime.RunSystems(Phase::Update, 0.1f);
	CHECK(Registry.valid(receiver));
	CHECK(s_Calls == "SEpb");
	Runtime.RunSystems(Phase::LateUpdate, 0.1f);
	CHECK_FALSE(Registry.valid(receiver));
	CHECK(s_Calls == "SEpbDX");
}

TEST_CASE_FIXTURE(MessageFixture, "A receiver adds many others of its class")
{
	const entt::entity receiver = CreateReceiver();
	Get(receiver).InPush = [this](TestReceiver& self)
	{
		for (int i = 0; i < 3000; i++) CreateReceiver();
		self.Damage = 42;  // Only correct if "this" still is
	};
	CHECK(Push(receiver) == 1);
	CHECK(Get(receiver).Damage == 42);
}

// ----- Names (decisions 1 and 3) -----

TEST_CASE_FIXTURE(MessageFixture, "A message can be sent by its name")
{
	const entt::entity receiver = CreateReceiver();
	const entt::entity sender = Create();
	CHECK(Messages::Send(TestScene, receiver, MessageName{ "TestPush" }, sender) == 1);
	CHECK(Get(receiver).Sender == sender);
	CHECK(Messages::Send(TestScene, receiver, MessageName{ "TestPull" }) == 0);
	CHECK(Messages::Send(TestScene, receiver, MessageName{}) == 0);
	CHECK(s_Calls == "SEp");
	CHECK(Log.str().empty());

	const size_t count = Messages::GetAll().size();
	Messages::Register<TestNobody>("TestPush");
	CHECK(Messages::GetAll().size() == count);
	CHECK(CountInLog("already a message with the name \"TestPush\"") == 1);
	CHECK(Push(receiver) == 1);
}

TEST_CASE_FIXTURE(MessageFixture, "An unknown name in a file is kept, does nothing, and is in the log once")
{
	const fs::path file = fs::temp_directory_path() / "VizPsycheMessageTests.scene";
	const entt::entity camera = Create();
	TestScene.SetActiveCamera(camera);
	for (int i = 0; i < 2; i++)
		Get(CreateReceiver()).Message.Value = "TestFromTheFuture";
	CreateReceiver();  // Without a message
	REQUIRE(SaveScene(file, TestScene));
	REQUIRE(LoadScene(file, TestScene));
	REQUIRE(SaveScene(file, TestScene));
	REQUIRE(LoadScene(file, TestScene));
	fs::remove(file);
	CHECK(CountInLog("Nobody has registered the message") == 1);

	int count = 0;
	for (auto [entity, receiver] : Registry.view<TestReceiver>().each())
	{
		count += receiver.Message.Value == "TestFromTheFuture";
		CHECK(Messages::Send(TestScene, entity, receiver.Message) == 0);
	}
	CHECK(count == 2);
	CHECK(s_Calls == "");
	CHECK(CountInLog("Nobody has registered the message") == 1);
}

TEST_CASE_FIXTURE(MessageFixture, "A message that is not a text stays as it was")
{
	const entt::entity receiver = CreateReceiver();
	Get(receiver).Message.Value = "TestPush";
	REQUIRE(FromJson(R"({ "TestReceiver": { "Message": 5 } })", Registry, receiver));
	CHECK(Get(receiver).Message.Value == "TestPush");
	CHECK(CountInLog("\"Message\" must be a text") == 1);
}

TEST_CASE_FIXTURE(MessageFixture, "Duplicate() copies the name of the message, and the target if it is outside")
{
	const entt::entity target = CreateReceiver();
	const entt::entity sender = CreateReceiver();
	Get(sender).Target = target;
	Get(sender).Message.Value = "TestPush";
	const entt::entity copy = TestScene.Duplicate(sender);
	CHECK(Get(copy).Target == target);
	CHECK(Get(copy).Message.Value == "TestPush");
}

TEST_CASE_FIXTURE(MessageFixture, "The message of a prefab copy is saved only if it is another one")
{
	const fs::path folder = fs::temp_directory_path() / "VizPsycheMessageTests";
	fs::remove_all(folder);
	const std::string file = (folder / "switch.prefab").generic_string();
	const entt::entity root = CreateReceiver();
	Get(root).Message.Value = "TestPush";
	REQUIRE(SaveAsPrefab(TestScene, root, file));
	CHECK(GetOwnValues(TestScene, root).empty());

	std::string wanted;
	SUBCASE("Another one") { wanted = "TestPull"; }
	SUBCASE("None") { wanted = ""; }
	SUBCASE("Unknown") { wanted = "TestUnknownInPrefab"; }
	Get(root).Message.Value = wanted;
	CHECK(GetOwnValues(TestScene, root) == std::vector<std::string>{ "TestReceiver.Message" });

	// Survives a change of the prefab file, saving and loading
	TestScene.SetActiveCamera(Create());
	Assets::LoadPrefab(file);
	UpdatePrefabs(TestScene);
	CHECK(Get(root).Message.Value == wanted);
	REQUIRE(SaveScene(folder / "test.scene", TestScene));
	REQUIRE(LoadScene(folder / "test.scene", TestScene));
	for (auto [entity, receiver] : Registry.view<TestReceiver>().each())
		CHECK(receiver.Message.Value == wanted);

	TestScene.Clear();
	Assets::Clear();
	fs::remove_all(folder);
}

TEST_CASE_FIXTURE(MessageFixture, "While a prefab changes, no message starts a behaviour of the copy again")
{
	const fs::path folder = fs::temp_directory_path() / "VizPsycheMessageTests";
	fs::remove_all(folder);
	const std::string file = (folder / "door.prefab").generic_string();
	const entt::entity root = CreateReceiver();
	const entt::entity part = CreateReceiver(root);
	const entt::entity outside = CreateReceiver();
	REQUIRE(SaveAsPrefab(TestScene, root, file));
	Runtime.SwitchBehaviours();
	Get(part).InDestroy = [&](TestReceiver&)
	{
		CHECK(Push(root) == 0);
		TestScene.RemoveBehaviour<TestReceiver>(outside);  // Goes after both have ended
	};
	Get(outside).InDestroy = [&](TestReceiver&) { CHECK(Push(root) == 0); };
	s_Calls.clear();
	Assets::LoadPrefab(file);
	UpdatePrefabs(TestScene);
	CHECK(s_Calls == "DXDXDX");
	CHECK(Get(root).GetState() == BehaviourState::New);

	TestScene.Clear();
	Assets::Clear();
	fs::remove_all(folder);
}

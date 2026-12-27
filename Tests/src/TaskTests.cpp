// Tests/src/TaskTests.cpp
// Chapter 66c: Timers and Coroutines — when they go on, who ends them, and what a stop destroys. Works without a window.

#include <doctest.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Behaviour.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Messages.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneRuntime.h>
#include <VizEngine/Core/Task.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace fs = std::filesystem;
using namespace VizEngine;

static std::string s_Calls;

struct TestNudge {};

// Writes what happens as letters. It has neither OnUpdate() nor OnFixedUpdate(), as the barrier of the Sandbox
struct TestTeller : Behaviour
{
	int Value = 0;
	bool TellsAtStart = false;
	std::function<void(TestTeller&)> InNudge, InDisable, InDestroy;

	void OnStart() override { s_Calls += "S"; if (TellsAtStart) Run(Letters()); }
	void OnEnable() override { s_Calls += "E"; }
	void OnDisable() override { s_Calls += "D"; if (InDisable) InDisable(*this); }
	void OnDestroy() override { s_Calls += "X"; if (InDestroy) InDestroy(*this); }
	void OnNudge(const TestNudge&, entt::entity) { if (InNudge) InNudge(*this); }

	// A local object of a coroutine
	struct Local
	{
		std::function<void()> AtEnd = [] {};
		~Local() { s_Calls += "~"; AtEnd(); }
	};

	Task Letters()
	{
		const Local local;
		s_Calls += "a";
		co_await NextFrame{};
		s_Calls += "b";
		co_await Seconds{ 1.0f };
		s_Calls += "c";
	}

	// Calls a function after the first wait, and goes on after it
	Task Calls(std::function<void(TestTeller&)> function)
	{
		const Local local;
		co_await NextFrame{};
		s_Calls += "(";
		function(*this);
		s_Calls += ")";
		co_await NextFrame{};
		s_Calls += "!";
	}

	Task Endless(std::function<void()> atEnd)
	{
		const Local local{ std::move(atEnd) };
		while (true) co_await NextFrame{};
	}

	Task Frames() { while (true) { s_Calls += "n"; co_await NextFrame{}; } }
	Task Steps() { while (true) { co_await NextStep{}; s_Calls += "s"; } }

	Task Until(const bool& isDone) { co_await VizEngine::Until{ [&isDone] { s_Calls += "?"; return isDone; } }; s_Calls += "u"; }

	Task Inner(std::string letter) { const Local local; co_await NextFrame{}; s_Calls += letter; }
	Task Outer() { co_await Inner("1"); co_await Inner("2"); s_Calls += "3"; }

	Task Throws() { co_await NextFrame{}; throw std::runtime_error("inner"); }
	Task Catches()
	{
		try { co_await Throws(); }
		catch (const std::runtime_error& error) { s_Calls += error.what(); }
		co_await NextFrame{};
		s_Calls += "+";
	}
	Task Passes() { co_await Throws(); s_Calls += "never"; }
};

// To see what comes first
struct TestBusy : Behaviour
{
	void OnFixedUpdate(float) override { s_Calls += "f"; }
	void OnUpdate(float) override { s_Calls += "u"; }
	void OnLateUpdate(float) override { s_Calls += "l"; }
	Task Both() { while (true) { co_await NextStep{}; s_Calls += "s"; co_await NextFrame{}; s_Calls += "n"; } }
};

struct TaskFixture
{
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	entt::registry& Registry = TestScene.GetRegistry();

	TaskFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<TestTeller>("TestTeller")
				.Field("Value", &TestTeller::Value)
				.Field("TellsAtStart", &TestTeller::TellsAtStart)
				.Receives<&TestTeller::OnNudge>();
			ComponentRegistry::Register<TestBusy>("TestBusy");
			return true;
		}();
		(void)s_Once;
		ComponentRegistry::ConnectHooks(Registry);
		s_Calls.clear();
	}
	~TaskFixture()
	{
		Runtime.Clear();
		CHECK_FALSE(Behaviour::IsAnyWaiting());  // After each test, nothing is left
	}

	// Already on
	TestTeller& Create()
	{
		const entt::entity entity = TestScene.Create("Entity");
		Registry.emplace<Transform>(entity);
		TestTeller& teller = Registry.emplace<TestTeller>(entity);
		Runtime.SwitchBehaviours();
		s_Calls.clear();
		return teller;
	}

	// What happened since the last question
	std::string Switch() { s_Calls.clear(); Runtime.SwitchBehaviours(); return s_Calls; }
	std::string Step() { s_Calls.clear(); Runtime.RunSystems(Phase::FixedStep, 0.1f); return s_Calls; }
	std::string Frame(float deltaTime = 0.25f) { s_Calls.clear(); Runtime.RunSystems(Phase::Update, deltaTime); return s_Calls; }
};

// ----- Task alone -----

TEST_CASE("The call of a coroutine runs nothing, and it goes on where it stopped")
{
	s_Calls.clear();
	TestTeller teller;
	{
		Task task = teller.Letters();
		CHECK(s_Calls == "");
		CHECK_FALSE(task.GoOn(0.0f, true));  // Not from a fixed step
		CHECK(s_Calls == "");
		CHECK_FALSE(task.GoOn(0.0f, false));
		CHECK(s_Calls == "a");
		CHECK_FALSE(task.GoOn(0.0f, false));
		CHECK_FALSE(task.GoOn(0.5f, false));
		CHECK(s_Calls == "ab");
		CHECK(task.GoOn(0.5f, false));
		CHECK(s_Calls == "abc~");
	}
	s_Calls.clear();
	{
		const Task never = teller.Letters();
	}
	CHECK(s_Calls == "");  // Its local object has never existed
	static_assert(!std::is_copy_constructible_v<Task>);
}

TEST_CASE("A task that ends at once, 10000 times in one other task")
{
	struct Empty { static Task Run() { co_return; } static Task Many(int& count) { for (; count < 10000; count++) co_await Run(); } };
	int count = 0;
	Task task = Empty::Many(count);
	CHECK(task.GoOn(0.0f, false));
	CHECK(count == 10000);
}

// ----- What a task waits for, and when it goes on (decisions 3, 4 and 5) -----

TEST_CASE_FIXTURE(TaskFixture, "Seconds and NextFrame, also in a class without OnUpdate()")
{
	TestTeller& teller = Create();
	CHECK_FALSE(ComponentRegistry::Find("TestTeller")->HasUpdate);
	teller.Run(teller.Letters());
	CHECK(s_Calls == "");
	CHECK(Step() == "");
	CHECK(Frame() == "a");
	CHECK(Frame() == "b");
	CHECK(Frame(0.5f) == "");
	CHECK(Frame(0.5f) == "c~");
	CHECK(Frame() == "");
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

TEST_CASE_FIXTURE(TaskFixture, "NextStep goes on before OnFixedUpdate(), all others before OnUpdate()")
{
	Create();
	const entt::entity entity = TestScene.Create("Busy");
	TestBusy& busy = Registry.emplace<TestBusy>(entity);
	Runtime.SwitchBehaviours();
	busy.Run(busy.Both());
	CHECK(Step() == "f");
	CHECK(Frame() == "u");  // It has started, and waits for a step
	CHECK(Frame() == "u");
	CHECK(Step() == "sf");
	CHECK(Step() == "f");
	s_Calls.clear();
	Runtime.RunSystems(Phase::LateUpdate, 0.1f);
	CHECK(s_Calls == "l");  // Waits for the next frame, but nothing goes on here
	CHECK(Frame() == "nu");
}

TEST_CASE_FIXTURE(TaskFixture, "Several fixed steps in one frame, or none")
{
	TestTeller& teller = Create();
	teller.Run(teller.Steps());
	CHECK(Frame() == "");
	CHECK(Step() == "s");
	CHECK(Step() == "s");
	CHECK(Frame() == "");
	CHECK(Frame() == "");
	CHECK(Step() == "s");
}

TEST_CASE_FIXTURE(TaskFixture, "Until asks once per frame")
{
	TestTeller& teller = Create();
	bool isDone = false;
	teller.Run(teller.Until(isDone));
	CHECK(Frame() == "");
	CHECK(Step() == "");
	CHECK(Frame() == "?");
	CHECK(Frame() == "?");
	isDone = true;
	CHECK(Frame() == "?u");
	CHECK(Frame() == "");
}

TEST_CASE_FIXTURE(TaskFixture, "In a pause, only NextFrame and Until go on")
{
	TestTeller& teller = Create();
	const bool isDone = false;
	teller.Run(teller.Letters());
	Frame();
	CHECK(Frame() == "b");
	teller.Run(teller.Frames());
	teller.Run(teller.Until(isDone));
	teller.After(0.1f, [] { s_Calls += "A"; });
	teller.Every(0.1f, [] { s_Calls += "R"; });
	CHECK(Frame(0.0f) == "n");
	CHECK(Frame(0.0f) == "n?");
	CHECK(Frame(0.0f) == "n?");
	CHECK(Frame(1.0f) == "c~n?AR");
	CHECK(Frame(0.0f) == "n?");
}

TEST_CASE_FIXTURE(TaskFixture, "A task waits for others, and only the one inside goes on")
{
	TestTeller& teller = Create();
	teller.Run(teller.Outer());
	CHECK(Frame() == "");
	CHECK(Frame() == "1~");
	CHECK(Frame() == "2~3");  // From the end of the first one straight to the next wait
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

TEST_CASE_FIXTURE(TaskFixture, "What is started by a task or a timer waits for the next frame")
{
	TestTeller& teller = Create();
	SUBCASE("Task") { teller.Run(teller.Calls([](TestTeller& self) { self.Run(self.Letters()); })); Frame(); }
	SUBCASE("Timer") { teller.After(0.0f, [&] { s_Calls += "("; teller.Run(teller.Letters()); s_Calls += ")"; }); }
	CHECK(Frame() == "()");
	CHECK(Frame().find('a') != std::string::npos);
}

// ----- Timers (decisions 2 and 4) -----

TEST_CASE_FIXTURE(TaskFixture, "After() calls once, after the time of the game")
{
	TestTeller& teller = Create();
	teller.After(0.5f, [] { s_Calls += "A"; });
	for (int i = 0; i < 10; i++) CHECK(Step() == "");  // The time of a fixed step is part of that of a frame
	CHECK(Frame() == "");
	CHECK(Frame() == "A");
	CHECK(Frame() == "");
	teller.After(0.0f, [] { s_Calls += "0"; });
	CHECK(s_Calls == "");
	CHECK(Frame(0.0f) == "0");
}

TEST_CASE_FIXTURE(TaskFixture, "Every() keeps the rest of the time")
{
	TestTeller& teller = Create();
	int calls = 0;
	teller.Every(0.1f, [&] { calls++; });
	for (int i = 0; i < 1000; i++) Frame(0.0625f);  // 62.5 seconds. Without the rest: one call every two frames
	CHECK(calls >= 624);
	CHECK(calls <= 625);
}

TEST_CASE_FIXTURE(TaskFixture, "Every() calls at most once per frame, and does not catch up later")
{
	TestTeller& teller = Create();
	int calls = 0;
	teller.Every(0.1f, [&] { calls++; });
	Frame(10.0f);
	CHECK(calls == 1);
	Frame(0.0f);
	Frame(0.05f);
	CHECK(calls == 1);
	Frame(0.05f);
	CHECK(calls == 2);

	teller.StopAll();
	calls = 0;
	teller.Every(0.0f, [&] { calls++; });
	Frame();
	Frame();
	CHECK(calls == 2);
}

// ----- Off and on again (decision 1) -----

TEST_CASE_FIXTURE(TaskFixture, "While a behaviour is off, what waits stands still")
{
	TestTeller& teller = Create();
	const entt::entity entity = teller.GetEntity();
	teller.Run(teller.Letters());
	Frame();
	Frame();
	Frame(0.5f);
	teller.After(0.5f, [] { s_Calls += "A"; });
	teller.Run(teller.Steps());

	const auto set = [&](bool on)
	{
		SUBCASE("Field") { teller.Enabled = on; }
		SUBCASE("Entity") { TestScene.SetEnabled(entity, on); }
	};
	set(false);
	CHECK(Switch() == "D");  // The local object still exists
	CHECK(Frame(5.0f) == "");
	CHECK(Step() == "");
	teller.Enabled = true;
	TestScene.SetEnabled(entity, true);
	CHECK(Switch() == "E");
	CHECK(Frame(0.25f) == "");
	CHECK(Frame(0.25f) == "c~A");
	CHECK(Step() == "s");
}

TEST_CASE_FIXTURE(TaskFixture, "What is started before OnStart() waits for it")
{
	const entt::entity entity = TestScene.Create("Entity");
	TestTeller& teller = Registry.emplace<TestTeller>(entity);
	teller.Run(teller.Letters());
	CHECK(Frame() == "");
	CHECK(Switch() == "SE");
	CHECK(Frame() == "a");
	SUBCASE("Goes on") { CHECK(Frame() == "b"); }
	SUBCASE("Never started")
	{
		TestTeller& other = Registry.emplace<TestTeller>(TestScene.Create("Other"));
		other.Run(other.Letters());
		CHECK_NOTHROW(TestScene.Remove(entity));
	}
}

// ----- Stop (decision 7) -----

TEST_CASE_FIXTURE(TaskFixture, "Stop() ends one, and its local objects at once")
{
	TestTeller& teller = Create();
	const int first = teller.Run(teller.Letters());
	const int second = teller.Run(teller.Frames());
	const int timer = teller.Every(0.1f, [] { s_Calls += "R"; });
	CHECK((first != 0 && second != 0 && timer != 0));
	CHECK((first != second && second != timer));
	CHECK(Frame() == "anR");
	s_Calls.clear();
	teller.Stop(first);
	CHECK(s_Calls == "~");
	CHECK(Frame() == "nR");
	teller.Stop(first);  // Already over
	teller.Stop(0);
	teller.Stop(timer);
	CHECK(Frame() == "n");
}

TEST_CASE_FIXTURE(TaskFixture, "Stop() destroys the task inside first")
{
	TestTeller& teller = Create();
	std::string order;
	struct Nested
	{
		static Task Inner(std::string& order) { const TestTeller::Local local{ [&] { order += "i"; } }; co_await NextFrame{}; }
		static Task Outer(std::string& order) { const TestTeller::Local local{ [&] { order += "o"; } }; co_await Inner(order); }
	};
	const int number = teller.Run(Nested::Outer(order));
	Frame();
	teller.Stop(number);
	CHECK(order == "io");
}

TEST_CASE_FIXTURE(TaskFixture, "A task or a timer that stops itself comes to its next wait")
{
	TestTeller& teller = Create();
	int number = 0;
	std::string text = "long enough for a place on the heap, so that a tool sees it";
	const auto function = [&number, text](TestTeller& self) { self.Stop(number); s_Calls += std::to_string(text.size()); };
	SUBCASE("Task") { number = teller.Run(teller.Calls(function)); Frame(); CHECK(Frame() == "(59)~"); }
	SUBCASE("Timer") { number = teller.Every(0.0f, [&, function] { function(teller); }); CHECK(Frame() == "59"); }
	CHECK(Frame() == "");
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

TEST_CASE_FIXTURE(TaskFixture, "StopAll() in a task or a timer: the one that runs ends after it")
{
	TestTeller& teller = Create();
	teller.Run(teller.Frames());
	const auto function = [text = std::string(100, 'x')](TestTeller& self) { self.StopAll(); s_Calls += std::to_string(text.size()); };
	SUBCASE("Task") { teller.Run(teller.Calls(function)); Frame(); }
	SUBCASE("Timer") { teller.Every(0.0f, [&, function] { function(teller); }); }
	teller.Run(teller.Frames());
	Frame();
	CHECK(s_Calls.find("100") != std::string::npos);
	CHECK(s_Calls.back() != 'n');  // The last one came after it, and was stopped before
	CHECK(Frame() == "");
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

TEST_CASE_FIXTURE(TaskFixture, "A message further down stops the task that has sent the first one, and starts another")
{
	TestTeller& teller = Create();
	TestTeller& other = Create();
	int number = 0;
	// Task -> message to the other one -> message back -> stop
	const auto nudge = [this](entt::entity to) { return [this, to](TestTeller& self) { Messages::Send(TestScene, to, TestNudge{}, self.GetEntity()); }; };
	other.InNudge = nudge(teller.GetEntity());
	teller.InNudge = [&](TestTeller& self) { self.Stop(number); number = self.Run(self.Letters()); };
	number = teller.Run(teller.Calls(nudge(other.GetEntity())));
	Frame();
	CHECK(Frame() == "()~");
	CHECK(Frame() == "a");
	CHECK(Frame() == "b");
}

TEST_CASE_FIXTURE(TaskFixture, "A local object can stop the next one in the list, or all, at its end")
{
	TestTeller& teller = Create();
	int timer = 0;
	const auto atEnd = [&] { SUBCASE("One") { teller.Stop(timer); } SUBCASE("All") { teller.StopAll(); } };
	int number = 0;
	number = teller.Run(teller.Endless(atEnd));
	timer = teller.Every(0.0f, [] { s_Calls += "R"; });
	CHECK(Frame() == "R");
	teller.Stop(number);
	CHECK(Frame() == "");
	CHECK_FALSE(Behaviour::IsAnyWaiting());

	// The same when the task ends by itself
	struct Short { static Task Run(std::function<void()> atEnd) { const TestTeller::Local local{ std::move(atEnd) }; co_await NextFrame{}; } };
	teller.Run(Short::Run([&] { teller.StopAll(); }));
	teller.Every(0.0f, [] { s_Calls += "R"; });
	CHECK(Frame() == "R");
	CHECK(Frame() == "~");
	CHECK_FALSE(Behaviour::IsAnyWaiting());

	// And when it has stopped itself, so that GoOn() destroys it
	struct Self
	{
		static Task Run(TestTeller& teller, const int& number, std::function<void()> atEnd)
		{
			const TestTeller::Local local{ std::move(atEnd) };
			co_await NextFrame{};
			teller.Stop(number);
			co_await NextFrame{};
		}
	};
	number = teller.Run(Self::Run(teller, number, atEnd));
	timer = teller.Every(0.0f, [] { s_Calls += "R"; });
	CHECK(Frame() == "R");
	CHECK(Frame() == "~");
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

TEST_CASE_FIXTURE(TaskFixture, "What a timer has captured can stop all when it goes")
{
	TestTeller& teller = Create();
	std::shared_ptr<int> captured(new int(0), [&](int* value) { delete value; teller.StopAll(); });
	teller.After(0.0f, [captured = std::move(captured)] { s_Calls += "A"; });
	teller.Every(0.0f, [] { s_Calls += "R"; });
	CHECK(Frame() == "A");
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

// ----- The end (decisions 6 and 8) -----

TEST_CASE_FIXTURE(TaskFixture, "What waits is destroyed after OnDisable() and before OnDestroy()")
{
	using Way = std::function<void(entt::entity)>;
	const Way ways[] = {
		[&](entt::entity entity) { TestScene.Remove(entity); },
		[&](entt::entity entity) { TestScene.RemoveBehaviour<TestTeller>(entity); },
		[&](entt::entity entity) { Registry.destroy(entity); },
		[&](entt::entity) { TestScene.Clear(); },
	};
	for (const Way& remove : ways)
	{
		TestTeller& teller = Create();
		bool isThere = false;
		teller.Run(teller.Endless([&] { isThere = Registry.all_of<Name>(teller.GetEntity()) && teller.GetState() == BehaviourState::Ended; }));
		teller.Every(0.0f, [] { s_Calls += "R"; });
		Frame();
		s_Calls.clear();
		const bool isPolite = &remove != &ways[2];  // The registry promises nothing about the other components
		remove(teller.GetEntity());
		CHECK(s_Calls == "D~X");
		if (isPolite) CHECK(isThere);
		CHECK_FALSE(Behaviour::IsAnyWaiting());
	}
}

TEST_CASE_FIXTURE(TaskFixture, "At the end, nothing new can start")
{
	TestTeller& teller = Create();
	int number = -1;
	const auto start = [&](TestTeller& self) { number = self.Run(self.Letters()) + self.After(0.0f, [] {}); };
	SUBCASE("OnDisable") { teller.InDisable = start; }
	SUBCASE("Local object") { teller.Run(teller.Endless([&, start] { start(teller); })); Frame(); }
	SUBCASE("OnDestroy") { teller.InDestroy = start; }
	TestScene.Remove(teller.GetEntity());
	CHECK(number == 0);
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

TEST_CASE_FIXTURE(TaskFixture, "A task that removes its own entity comes to its next wait")
{
	TestTeller& teller = Create();
	const entt::entity entity = teller.GetEntity();
	SUBCASE("Entity") { teller.Run(teller.Calls([](TestTeller& self) { self.GetScene().Remove(self.GetEntity()); self.Value = 7; })); }
	SUBCASE("Behaviour") { teller.Run(teller.Calls([](TestTeller& self) { self.GetScene().RemoveBehaviour<TestTeller>(self.GetEntity()); self.Value = 7; })); }
	int value = 0;
	teller.InDestroy = [&](TestTeller& self) { value = self.Value; };
	Frame();
	CHECK(Frame() == "()D~X");
	CHECK(value == 7);
	CHECK((!Registry.valid(entity) || !Registry.all_of<TestTeller>(entity)));
}

TEST_CASE_FIXTURE(TaskFixture, "After an exception in OnDisable(), what waits still goes while the behaviour is there")
{
	TestTeller& teller = Create();
	bool isThere = false;
	teller.Run(teller.Endless([&] { isThere = teller.Value == 3; }));
	Frame();
	teller.Value = 3;
	teller.InDisable = [](TestTeller&) { throw std::runtime_error("oops"); };
	CHECK_THROWS_AS(TestScene.EndBehaviours(), std::runtime_error);
	CHECK_NOTHROW(TestScene.Clear());
	CHECK(isThere);
}

// ----- Exceptions (decision 9) -----

TEST_CASE_FIXTURE(TaskFixture, "An exception goes to the task outside, or out of the behaviour")
{
	TestTeller& teller = Create();
	SUBCASE("Caught")
	{
		teller.Run(teller.Catches());
		Frame();
		CHECK(Frame() == "inner");
		CHECK(Frame() == "+");
	}
	SUBCASE("Not caught") { teller.Run(teller.Passes()); Frame(); CHECK_THROWS_AS(Frame(), std::runtime_error); }
	SUBCASE("Timer") { teller.Every(0.0f, [] { throw std::runtime_error("oops"); }); CHECK_THROWS_AS(Frame(), std::runtime_error); }
	SUBCASE("Condition")
	{
		struct Bad { static Task Run() { co_await Until{ []() -> bool { throw std::runtime_error("oops"); } }; } };
		teller.Run(Bad::Run());
		Frame();
		CHECK_THROWS_AS(Frame(), std::runtime_error);
	}
	CHECK_NOTHROW(Frame());  // It is gone
	CHECK_FALSE(Behaviour::IsAnyWaiting());
}

// ----- Copies and prefabs (decisions 6 and 10) -----

TEST_CASE_FIXTURE(TaskFixture, "A copy has nothing that waits, and starts for itself")
{
	TestTeller& teller = Create();
	teller.Value = 5;
	const int number = teller.Run(teller.Letters());
	Frame();
	TestTeller& copy = Registry.get<TestTeller>(TestScene.Duplicate(teller.GetEntity()));
	CHECK(copy.Value == 5);
	Switch();
	CHECK(Frame() == "b");  // Only one of them
	copy.Stop(number);  // Belongs to the other one
	copy.StopAll();
	CHECK(Frame(1.0f) == "c~");

	copy.TellsAtStart = true;
	TestScene.Duplicate(copy.GetEntity());
	CHECK(Switch() == "SE");
	CHECK(Frame() == "a");
}

TEST_CASE_FIXTURE(TaskFixture, "When the prefab file changes, OnStart() begins again")
{
	const fs::path folder = fs::temp_directory_path() / "VizPsycheTaskTests";
	fs::remove_all(folder);
	const std::string file = (folder / "teller.prefab").generic_string();
	TestTeller& teller = Create();
	teller.TellsAtStart = true;
	const entt::entity entity = teller.GetEntity();
	REQUIRE(SaveAsPrefab(TestScene, entity, file));
	teller.Run(teller.Letters());
	Frame();
	Frame();
	s_Calls.clear();
	SUBCASE("Update") { Assets::LoadPrefab(file); UpdatePrefabs(TestScene); }
	SUBCASE("Revert") { RevertPrefab(TestScene, entity); }
	CHECK(s_Calls == "D~X");
	CHECK_FALSE(Behaviour::IsAnyWaiting());
	CHECK(Switch() == "SE");
	CHECK(Frame() == "a");
	Runtime.Clear();
	Assets::Clear();
	fs::remove_all(folder);
}

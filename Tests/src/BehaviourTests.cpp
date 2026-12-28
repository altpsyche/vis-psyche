// Tests/src/BehaviourTests.cpp
// Chapter 66: Behaviours — when each function is called, and removing while they run. Works without a window.

#include <doctest.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Behaviour.h>
#include <VizEngine/Core/ComponentFile.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Core/SceneRuntime.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

static std::string s_Calls;

// Writes a letter for each call. A test can put more into the functions
struct TestTracer : Behaviour
{
	int Value = 0;
	std::function<void(TestTracer&)> InStart, InUpdate, InDestroy;

	void OnStart() override { s_Calls += "S"; if (InStart) InStart(*this); }
	void OnEnable() override { s_Calls += "E"; }
	void OnFixedUpdate(float) override { s_Calls += "f"; }
	void OnUpdate(float) override
	{
		s_Calls += "u";
		if (InUpdate) InUpdate(*this);
		Value++;  // Only correct if "this" still is
	}
	void OnLateUpdate(float) override { s_Calls += "l"; }
	void OnDisable() override { s_Calls += "D"; }
	void OnDestroy() override { s_Calls += "X"; if (InDestroy) InDestroy(*this); }
};

// Private functions and a class in between
struct TestShutter : Behaviour
{
	float Width = 1.0f;
private:
	void OnUpdate(float) override { s_Calls += "d"; }
};
struct TestGate : TestShutter {};
struct TestSilent : Behaviour {};

struct BehaviourFixture
{
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	entt::registry& Registry = TestScene.GetRegistry();

	BehaviourFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<TestTracer>("TestTracer").Field("Value", &TestTracer::Value);
			ComponentRegistry::Register<TestShutter>("TestShutter");
			ComponentRegistry::Register<TestGate>("TestGate").Field("Width", &TestGate::Width);
			ComponentRegistry::Register<TestSilent>("TestSilent");
			return true;
		}();
		(void)s_Once;
		ComponentRegistry::ConnectHooks(Registry);
		s_Calls.clear();
	}

	entt::entity Create(entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create("Entity");
		Registry.emplace<Transform>(entity);
		TestScene.SetParent(entity, parent);
		return entity;
	}

	entt::entity CreateTracer(entt::entity parent = entt::null)
	{
		const entt::entity entity = Create(parent);
		Registry.emplace<TestTracer>(entity);
		return entity;
	}

	TestTracer& Get(entt::entity entity) { return Registry.get<TestTracer>(entity); }

	// What happened since the last question
	std::string Switch() { s_Calls.clear(); Runtime.SwitchBehaviours(); return s_Calls; }
	std::string Update() { s_Calls.clear(); Runtime.RunSystems(Phase::Update, 0.1f); return s_Calls; }
};

// ----- States -----

TEST_CASE_FIXTURE(BehaviourFixture, "New: a behaviour that is not active waits for its start")
{
	const entt::entity tracer = CreateTracer();
	CHECK(Get(tracer).GetState() == BehaviourState::New);
	CHECK(Update() == "");

	SUBCASE("Enabled") { Get(tracer).Enabled = false; }
	SUBCASE("Disabled") { TestScene.SetEnabled(tracer, false); }
	CHECK(Switch() == "");
	CHECK(Get(tracer).GetState() == BehaviourState::New);
}

TEST_CASE_FIXTURE(BehaviourFixture, "Starting: OnStart() comes before OnEnable(), and only once")
{
	const entt::entity tracer = CreateTracer();
	BehaviourState during = BehaviourState::New;
	entt::entity seen = entt::null;
	Get(tracer).InStart = [&](TestTracer& self) { during = self.GetState(); seen = self.GetEntity(); };
	CHECK(Switch() == "SE");
	CHECK(during == BehaviourState::Starting);
	CHECK(seen == tracer);
	CHECK(Switch() == "");
}

TEST_CASE_FIXTURE(BehaviourFixture, "On: the only state with updates")
{
	const entt::entity tracer = CreateTracer();
	Switch();
	s_Calls.clear();
	Runtime.RunSystems(Phase::FixedStep, 0.1f);
	Runtime.RunSystems(Phase::Update, 0.1f);
	Runtime.RunSystems(Phase::LateUpdate, 0.1f);
	CHECK(s_Calls == "ful");
	CHECK(Get(tracer).GetState() == BehaviourState::On);
}

TEST_CASE_FIXTURE(BehaviourFixture, "Off: by its own field, by the entity or by a parent")
{
	const entt::entity parent = Create();
	const entt::entity tracer = CreateTracer(parent);
	Switch();

	const auto set = [&](bool on)
	{
		SUBCASE("Field") { Get(tracer).Enabled = on; }
		SUBCASE("Entity") { TestScene.SetEnabled(tracer, on); }
		SUBCASE("Parent") { TestScene.SetEnabled(parent, on); }
	};
	set(false);
	CHECK(Update() == "u");  // Until the next point
	CHECK(Switch() == "D");
	CHECK(Get(tracer).GetState() == BehaviourState::Off);
	CHECK(Update() == "");
	Get(tracer).Enabled = true;
	TestScene.SetEnabled(tracer, true);
	TestScene.SetEnabled(parent, true);
	CHECK(Switch() == "E");  // Without OnStart()
}

TEST_CASE_FIXTURE(BehaviourFixture, "Ended: what is called depends on the state before")
{
	using Way = std::function<void(entt::entity)>;
	const Way ways[] = {
		[&](entt::entity tracer) { TestScene.Remove(tracer); },
		[&](entt::entity tracer) { TestScene.RemoveBehaviour<TestTracer>(tracer); },
		[&](entt::entity tracer) { ComponentRegistry::Find("TestTracer")->Remove(Registry, tracer); },  // The inspector
		[&](entt::entity tracer) { Registry.destroy(tracer); },
		[&](entt::entity) { TestScene.Clear(); },
		[&](entt::entity) { Runtime.Clear(); },
	};
	for (const Way& remove : ways)
	{
		const auto end = [&](BehaviourState before)
		{
			const entt::entity tracer = CreateTracer();
			if (before != BehaviourState::New) Switch();
			Get(tracer).Enabled = before != BehaviourState::Off;
			if (before == BehaviourState::Off) Switch();
			CHECK(Get(tracer).GetState() == before);

			s_Calls.clear();
			remove(tracer);
			CHECK((!Registry.valid(tracer) || !Registry.all_of<TestTracer>(tracer)));
			return s_Calls;
		};
		CHECK(end(BehaviourState::New) == "");
		CHECK(end(BehaviourState::On) == "DX");
		CHECK(end(BehaviourState::Off) == "X");
	}
}

// ----- The frame -----

TEST_CASE_FIXTURE(BehaviourFixture, "Behaviours run before the systems, and start before the world transforms")
{
	const entt::entity tracer = CreateTracer();
	Get(tracer).InStart = [](TestTracer& self) { self.Get<Transform>().Position.x = 5.0f; };
	Runtime.AddSystem("Test", Phase::Update, [](Scene&, float) { s_Calls += "1"; });
	Runtime.AddSystem("Late", Phase::LateUpdate, [](Scene&, float) { s_Calls += "2"; });

	Runtime.Update(0.1f, 1.0f);  // It was not there before the fixed steps
	CHECK(s_Calls == "1SEl2");
	CHECK(Registry.get<WorldTransform>(tracer).GetPosition().x == 5.0f);

	s_Calls.clear();
	Runtime.Update(0.1f, 1.0f);
	CHECK(s_Calls == "u1l2");
}

TEST_CASE_FIXTURE(BehaviourFixture, "While the game is stopped, no behaviour runs")
{
	const entt::entity started = CreateTracer();
	Switch();
	CreateTracer();
	Get(started).Enabled = false;
	Runtime.SetRunning(false);
	s_Calls.clear();
	Runtime.SwitchBehaviours();
	Runtime.RunSystems(Phase::FixedStep, 0.1f);
	Runtime.Update(0.1f, 1.0f);
	CHECK(s_Calls == "");

	Runtime.SetRunning(true);
	Switch();
	CHECK((s_Calls == "DSE" || s_Calls == "SED"));
}

TEST_CASE_FIXTURE(BehaviourFixture, "Only classes with a function are visited for it")
{
	const ComponentType& tracer = *ComponentRegistry::Find("TestTracer");
	CHECK((tracer.HasFixedUpdate && tracer.HasUpdate && tracer.HasLateUpdate));
	const ComponentType& gate = *ComponentRegistry::Find("TestGate");  // From the class in between
	CHECK((!gate.HasFixedUpdate && gate.HasUpdate && !gate.HasLateUpdate));
	const ComponentType& silent = *ComponentRegistry::Find("TestSilent");
	CHECK((!silent.HasFixedUpdate && !silent.HasUpdate && !silent.HasLateUpdate));
	CHECK(ComponentRegistry::Find("Transform")->FindBehaviour == nullptr);

	Registry.emplace<TestGate>(Create());
	Registry.emplace<TestSilent>(Create());
	Switch();
	CHECK(Update() == "d");
}

TEST_CASE_FIXTURE(BehaviourFixture, "IsActive() knows a parent that was switched off just now")
{
	const entt::entity parent = Create();
	const entt::entity child = Create(parent);
	CHECK(TestScene.IsActive(child));
	TestScene.SetEnabled(parent, false);
	CHECK_FALSE(TestScene.IsActive(child));
	CHECK(TestScene.IsEnabled(child));
}

// ----- Adding and removing while they run -----

TEST_CASE_FIXTURE(BehaviourFixture, "A behaviour can add many others of its class")
{
	const entt::entity tracer = CreateTracer();
	Get(tracer).Value = 41;
	Get(tracer).InUpdate = [this](TestTracer& self)
	{
		for (int i = 0; i < 3000; i++) CreateTracer();
		CHECK(self.Value == 41);
	};
	Switch();
	CHECK(Update() == "u");  // The new ones have not started
	CHECK(Get(tracer).Value == 42);
}

TEST_CASE_FIXTURE(BehaviourFixture, "A behaviour removes itself")
{
	const entt::entity tracer = CreateTracer();
	const entt::entity child = CreateTracer(tracer);
	Get(child).Enabled = false;
	int value = 0;
	bool isWhole = false;
	bool onlyBehaviour = false;
	SUBCASE("Entity") {}
	SUBCASE("Behaviour") { onlyBehaviour = true; }
	Get(tracer).InUpdate = [&](TestTracer& self)
	{
		if (onlyBehaviour) self.GetScene().RemoveBehaviour<TestTracer>(self.GetEntity());
		else self.GetScene().Remove(self.GetEntity());
		CHECK(Registry.valid(tracer));
		self.Value = 7;
	};
	Get(tracer).InDestroy = [&](TestTracer& self)
	{
		value = self.Value;
		isWhole = Registry.all_of<Name, Identity, Transform>(tracer) && TestScene.GetChildren(tracer).size() == 1;
	};
	Switch();
	CHECK(Update() == "uDX");
	CHECK(value == 8);  // The function came to its end
	CHECK(isWhole);
	CHECK(Registry.valid(tracer) == onlyBehaviour);
	CHECK(Registry.valid(child) == onlyBehaviour);
}

TEST_CASE_FIXTURE(BehaviourFixture, "A behaviour removes itself at its start")
{
	const entt::entity tracer = CreateTracer();
	Get(tracer).InStart = [this](TestTracer& self)
	{
		TestScene.Remove(self.GetEntity());
		CHECK(Registry.valid(self.GetEntity()));
	};
	CHECK(Switch() == "SEDX");
	CHECK_FALSE(Registry.valid(tracer));
}

TEST_CASE_FIXTURE(BehaviourFixture, "A behaviour removes another one that runs later in the same phase")
{
	const entt::entity first = CreateTracer();
	const entt::entity second = CreateTracer();
	for (entt::entity tracer : { first, second })
	{
		Get(tracer).InUpdate = [=, this](TestTracer& self)
		{
			TestScene.Remove(tracer == first ? second : first);
			CHECK(self.Find<TestTracer>(tracer == first ? second : first) != nullptr);
		};
	}
	Switch();
	CHECK(Update() == "uuDXDX");  // Both are there until the phase is over
	CHECK_FALSE(Registry.valid(first));
	CHECK_FALSE(Registry.valid(second));
}

TEST_CASE_FIXTURE(BehaviourFixture, "OnDestroy() can remove, add and move entities")
{
	const entt::entity tracer = CreateTracer();
	const entt::entity other = CreateTracer();
	const entt::entity moved = CreateTracer();
	Switch();
	Get(tracer).InDestroy = [=, this](TestTracer& self)
	{
		TestScene.Remove(tracer);
		TestScene.Remove(other);
		CreateTracer(self.GetEntity());
		TestScene.SetParent(moved, tracer);
	};
	bool isWhole = false;
	Get(moved).InDestroy = [&](TestTracer&) { isWhole = Registry.all_of<Name, Identity, Transform>(moved); };
	s_Calls.clear();
	TestScene.Remove(tracer);
	CHECK(isWhole);
	CHECK(s_Calls == "DXDXDX");  // The new one has never started
	CHECK(TestScene.GetRoots().empty());
}

TEST_CASE_FIXTURE(BehaviourFixture, "Clear() ends all behaviours while everything is there, and forgets what waits")
{
	const entt::entity tracer = CreateTracer();
	const entt::entity other = CreateTracer();
	Switch();
	bool isThere = false;
	Get(tracer).InDestroy = [&](TestTracer& self)
	{
		isThere = self.Find<Name>(other) && self.Find<TestTracer>(other);
		TestScene.Remove(other);
		Create();
	};
	TestScene.Clear();
	CHECK(isThere);
	CHECK(TestScene.GetRoots().empty());
	const entt::entity next = Create();
	Update();
	CHECK(Registry.valid(next));
}

// ----- Copies and files -----

TEST_CASE_FIXTURE(BehaviourFixture, "A copy starts for itself")
{
	const entt::entity tracer = CreateTracer();
	Get(tracer).Value = 5;
	Switch();
	entt::entity copy = TestScene.Duplicate(tracer);
	CHECK(Get(copy).GetState() == BehaviourState::New);
	CHECK(Get(copy).Value == 5);
	CHECK(Switch() == "SE");
	CHECK(Get(copy).GetEntity() == copy);

	Get(tracer).Enabled = false;
	copy = TestScene.Duplicate(tracer);
	CHECK_FALSE(Get(copy).Enabled);
}

TEST_CASE_FIXTURE(BehaviourFixture, "Enabled and the fields of a base class are in files")
{
	const entt::entity gate = Create();
	Registry.emplace<TestGate>(gate).Width = 3.0f;
	Registry.get<TestGate>(gate).Enabled = false;
	const entt::entity other = Create();
	REQUIRE(FromJson(ToJson(Registry, gate), Registry, other));
	CHECK(Registry.get<TestGate>(other).Width == 3.0f);
	CHECK_FALSE(Registry.get<TestGate>(other).Enabled);
}

TEST_CASE_FIXTURE(BehaviourFixture, "A new behaviour in the place of one that runs")
{
	const entt::entity tracer = CreateTracer();
	Get(tracer).Value = 5;
	Switch();
	s_Calls.clear();
	ComponentRegistry::Find("TestTracer")->Add(Registry, tracer);
	CHECK(s_Calls == "DX");
	CHECK(Get(tracer).Value == 0);
	CHECK(Switch() == "SE");
}

// A prefab with a behaviour at the root and one at a part
struct BehaviourPrefabFixture : BehaviourFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheBehaviourTests";
	std::string File = (Folder / "door.prefab").generic_string();
	entt::entity Root = entt::null;
	entt::entity Part = entt::null;

	BehaviourPrefabFixture()
	{
		fs::remove_all(Folder);
		Root = CreateTracer();
		Part = CreateTracer(Root);
		REQUIRE(SaveAsPrefab(TestScene, Root, File));
		Get(Root).Value = 9;  // Its own value
		Get(Part).Value = 9;
		Switch();
		s_Calls.clear();
	}
	~BehaviourPrefabFixture()
	{
		TestScene.Clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}
};

TEST_CASE_FIXTURE(BehaviourPrefabFixture, "When the prefab file changes, the behaviours of a copy end first and start again")
{
	const entt::entity other = CreateTracer();  // Not in the copy, so it goes on
	const entt::entity added = CreateTracer(Root);  // Not a part either
	Registry.emplace<TestShutter>(Root);  // Not in the file
	Switch();
	bool isWhole = false;
	Get(Part).InDestroy = [&](TestTracer& self)
	{
		isWhole = TestScene.GetParent(self.GetEntity()) == Root && Registry.all_of<Name, PrefabPart>(Part);
		TestScene.Remove(other);  // Waits until all of the copy have ended
		CHECK(Registry.valid(other));
	};
	s_Calls.clear();
	Assets::LoadPrefab(File);
	UpdatePrefabs(TestScene);
	CHECK(s_Calls == "DXDXDX");  // Root, part and the other one
	CHECK(isWhole);
	CHECK_FALSE(Registry.valid(other));
	CHECK(Get(added).GetState() == BehaviourState::On);

	CHECK(Get(Root).Value == 9);
	CHECK(Get(Part).Value == 9);  // A part keeps its values too (Chapter 69c)
	CHECK(Get(Root).GetState() == BehaviourState::New);
	CHECK(Registry.get<TestShutter>(Root).GetState() == BehaviourState::New);
	CHECK(Switch() == "SESE");
	CHECK(Update() == "uuud");
}

TEST_CASE_FIXTURE(BehaviourPrefabFixture, "A behaviour can remove its copy or a part while the prefab changes")
{
	bool wholeCopy = false;
	bool revert = false;
	SUBCASE("Update, copy") { wholeCopy = true; }
	SUBCASE("Update, part") {}
	SUBCASE("Revert, copy") { revert = true; wholeCopy = true; }
	SUBCASE("Revert, part") { revert = true; }
	Get(Root).InDestroy = [&](TestTracer&) { TestScene.Remove(wholeCopy ? Root : Part); };
	if (revert) RevertPrefab(TestScene, Root);
	else { Assets::LoadPrefab(File); UpdatePrefabs(TestScene); }
	CHECK(s_Calls == "DXDX");
	CHECK(Registry.valid(Root) != wholeCopy);
	CHECK_FALSE(Registry.valid(Part));
	if (!wholeCopy)
		CHECK(TestScene.GetChildren(Root).size() == (revert ? 1 : 0));  // That it is gone is a change too (Chapter 69c)
}

TEST_CASE_FIXTURE(BehaviourPrefabFixture, "Two copies can remove each other while their prefab changes")
{
	const entt::entity other = TestScene.Duplicate(Root);
	Switch();
	Get(Root).InDestroy = [=, this](TestTracer&) { TestScene.Remove(other); };
	Get(other).InDestroy = [this](TestTracer&) { TestScene.Remove(Root); };
	Assets::LoadPrefab(File);
	UpdatePrefabs(TestScene);
	CHECK(TestScene.GetRoots().empty());
}

TEST_CASE_FIXTURE(BehaviourPrefabFixture, "The behaviours of a missing prefab start when its file is back")
{
	const std::string scene = WriteSceneText(TestScene);
	const fs::path away = Folder / "away";
	TestScene.Clear();
	Assets::Clear();
	fs::rename(File, away);
	REQUIRE(ReadSceneText(scene, "test", TestScene));
	s_Calls.clear();
	Switch();
	Update();
	CHECK(s_Calls == "");
	CHECK(WriteSceneText(TestScene) == scene);

	fs::rename(away, File);
	Assets::LoadPrefab(File);
	UpdatePrefabs(TestScene);
	CHECK(Switch() == "SESE");
	CHECK(Get(TestScene.GetRoots().at(0)).Value == 9);
	CHECK(WriteSceneText(TestScene) == scene);
}

// ----- Exceptions -----

TEST_CASE_FIXTURE(BehaviourFixture, "An exception at the end does not stop the others, and comes out only once")
{
	for (int i = 0; i < 3; i++)
		Get(CreateTracer()).InDestroy = [](TestTracer&) { throw std::runtime_error("oops"); };
	Switch();
	s_Calls.clear();
	CHECK_THROWS_AS(TestScene.EndBehaviours(), std::runtime_error);
	CHECK(s_Calls == "DXDXDX");
	CHECK_NOTHROW(Runtime.Clear());  // What the engine does next, without a try block
	CHECK(s_Calls == "DXDXDX");
}

TEST_CASE_FIXTURE(BehaviourFixture, "After an exception in an update, removing still works")
{
	const entt::entity tracer = CreateTracer();
	Get(tracer).InUpdate = [](TestTracer& self) { self.GetScene().Remove(self.GetEntity()); throw std::runtime_error("oops"); };
	Switch();
	CHECK_THROWS_AS(Update(), std::runtime_error);
	CHECK(Registry.valid(tracer));
	TestScene.RemoveWaiting();
	CHECK_FALSE(Registry.valid(tracer));
}

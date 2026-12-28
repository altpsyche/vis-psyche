// Tests/src/InspectorTests.cpp
// Chapter 70: Inspector — calculations, one value of several entities, and components as text.
// Chapter 70b: Values of Copies — the list of changes.

#include <doctest.h>

#include <Core/Calculation.h>
#include <Core/ComponentEditing.h>
#include <Core/CopyChanges.h>
#include <Core/FieldEditing.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Behaviour.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <filesystem>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

TEST_CASE("Calculations")
{
	const auto value = [](const char* text) { return ReadCalculation(text).value().Apply(10.0); };
	CHECK(value("3") == 3.0);
	CHECK(value(" 3*0.25 ") == 0.75);
	CHECK(value("1 + 2 * 3 - 4 / 2") == 5.0);
	CHECK(value("(1 + 2) * -3") == -9.0);
	CHECK(value("-(2 - -1)") == -3.0);
	CHECK(value("1e3") == 1000.0);
	CHECK(value("-2") == -2.0);  // A new value, not a difference
	CHECK(value("+= 2") == 12.0);
	CHECK(value("-=2*3") == 4.0);
	CHECK(value("*= 1.5") == 15.0);
	CHECK(value("/=4") == 2.5);
	for (const char* text : { "", "=", "+=", "2 +", "2 3", "(2", "2)", "x", "1/0", "/=0", "nan", "inf", "%=2", "1.2.3", "()" })
	{
		CAPTURE(text);
		CHECK_FALSE(ReadCalculation(text));
	}
}

TEST_CASE("Names as words")
{
	CHECK(ToWords("PointLight") == "Point Light");
	CHECK(ToWords("IBLIntensity") == "IBL Intensity");
	CHECK(ToWords("FOV") == "FOV");
	CHECK(ToWords("LUTContribution") == "LUT Contribution");
	CHECK(ToWords("isOpen") == "is Open");
	CHECK(ToWords("Two Words") == "Two Words");
	CHECK(ToWords("") == "");
}

struct InspectorValues
{
	float Speed = 2.0f;
	int Count = 3;
	int Mode = 1;
	glm::vec3 Size{ 1.0f, 2.0f, 4.0f };
	glm::vec3 Angle{ 0.0f };
	glm::vec3 Paint{ 1.0f };
	std::string Text = "new";
	entt::entity Target = entt::null;
	std::shared_ptr<Material> Surface;
};

struct InspectorBehaviour : Behaviour
{
	static inline int s_Ended = 0;
	float Height = 1.5f;
	void OnDestroy() override { s_Ended++; }
};

struct InspectorFixture
{
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();
	entt::entity A, B, C;

	InspectorFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<InspectorValues>("InspectorValues")
				.Field("Speed", &InspectorValues::Speed, { 0.0f, 10.0f })
				.Field("Count", &InspectorValues::Count)
				.Choice("Mode", &InspectorValues::Mode, { "Off", "On" })
				.Field("Size", &InspectorValues::Size)
				.Degrees("Angle", &InspectorValues::Angle)
				.Color("Paint", &InspectorValues::Paint)
				.Field("Text", &InspectorValues::Text)
				.Field("Target", &InspectorValues::Target)
				.Field("Surface", &InspectorValues::Surface);
			ComponentRegistry::Register<InspectorBehaviour>("InspectorBehaviour").Field("Height", &InspectorBehaviour::Height);
			return true;
		}();
		(void)s_Once;
		for (auto [entity, name] : { std::pair(&A, "A"), std::pair(&B, "B"), std::pair(&C, "C") })
		{
			*entity = TestScene.Create(name);
			Registry.emplace<Transform>(*entity);
			Registry.emplace<InspectorValues>(*entity);
		}
	}

	InspectorValues& Get(entt::entity entity) { return Registry.get<InspectorValues>(entity); }

	static FieldPlace Place(const std::string& name, const char* component = "InspectorValues")
	{
		const ComponentType* type = ComponentRegistry::Find(component);
		for (const ComponentField& field : type->Fields)
			if (field.Name == name) return { type, &field };
		return {};
	}
};

TEST_CASE_FIXTURE(InspectorFixture, "Equal and different values")
{
	CHECK(HasSameValue(Registry, { A, B, C }, Place("Size")));
	Get(C).Size.y = 9.0f;
	CHECK_FALSE(HasSameValue(Registry, { A, B, C }, Place("Size")));
	CHECK(HasSameValue(Registry, { A, B }, Place("Size")));
	CHECK(HasSameNumber(Registry, { A, B, C }, Place("Size"), 0));
	CHECK_FALSE(HasSameNumber(Registry, { A, B, C }, Place("Size"), 1));

	SetValue(Registry, { A, B, C }, Place("Size"), glm::vec3(5.0f));
	CHECK(HasSameValue(Registry, { A, B, C }, Place("Size")));
	SetValue(Registry, { A }, Place("Size"), 7.0f);  // Another type
	CHECK(Get(A).Size == glm::vec3(5.0f));

	CHECK(CountNumbers(Place("Size"), Place("Size").Get(Registry, A)) == 3);
	CHECK(CountNumbers(Place("Speed"), Place("Speed").Get(Registry, A)) == 1);
	CHECK(CountNumbers(Place("Paint"), Place("Paint").Get(Registry, A)) == 0);
	CHECK(CountNumbers(Place("Mode"), Place("Mode").Get(Registry, A)) == 0);
	CHECK(CountNumbers(Place("Text"), Place("Text").Get(Registry, A)) == 0);
}

TEST_CASE_FIXTURE(InspectorFixture, "Dragging keeps the distances")
{
	Get(A).Speed = 2.0f;
	Get(B).Speed = 7.0f;
	Get(C).Speed = 20.0f;  // Outside of the range, as only code can do it
	NumberChange change;
	change.Begin(Registry, { A, B, C }, Place("Speed"), 0);
	change.Drag(Registry, 6.0, true, false);
	CHECK(Get(A).Speed == 6.0f);
	CHECK(Get(B).Speed == 10.0f);  // The end of the range
	CHECK(Get(C).Speed == 20.0f);
	change.Drag(Registry, 3.0, true, false);
	CHECK(Get(B).Speed == 8.0f);  // Not 7: the distance is still 5
	change.Drag(Registry, 1.0, true, false);
	CHECK(Get(C).Speed == 19.0f);
	SUBCASE("Escape")
	{
		change.Cancel(Registry);
		CHECK(Get(A).Speed == 2.0f);
		CHECK(Get(B).Speed == 7.0f);
		CHECK(Get(C).Speed == 20.0f);
		CHECK_FALSE(change.IsActive());
	}
	SUBCASE("The same for all")
	{
		change.Drag(Registry, 4.0, false, false);
		CHECK(Get(B).Speed == 4.0f);
		CHECK(Get(C).Speed == 4.0f);
	}
	SUBCASE("One of them goes in the meantime")
	{
		TestScene.Remove(B);
		Registry.remove<InspectorValues>(C);
		change.Drag(Registry, 5.0, true, false);
		CHECK(Get(A).Speed == 5.0f);
		change.Cancel(Registry);
		CHECK(Get(A).Speed == 2.0f);
	}
}

TEST_CASE_FIXTURE(InspectorFixture, "A typed number, for each entity by itself")
{
	Get(B).Count = 10;
	NumberChange change;
	change.Begin(Registry, { A, B }, Place("Count"), 0);
	change.Type(Registry, *ReadCalculation("*= 2.5"), false);
	CHECK(Get(A).Count == 8);  // 7.5
	CHECK(Get(B).Count == 25);
	change.Type(Registry, *ReadCalculation("1e30"), false);
	CHECK(Get(A).Count == 2147483647);
	change.End();

	change.Begin(Registry, { A, B }, Place("Speed"), 0);
	change.Type(Registry, *ReadCalculation("50"), false);  // The range is only for the mouse
	CHECK(Get(B).Speed == 50.0f);
}

TEST_CASE_FIXTURE(InspectorFixture, "Vectors, angles and proportions")
{
	Get(B).Size = glm::vec3(3.0f, 0.0f, 6.0f);
	NumberChange change;
	change.Begin(Registry, { A, B }, Place("Size"), 0);
	change.Type(Registry, *ReadCalculation("*= 2"), true);
	CHECK(Get(A).Size == glm::vec3(2.0f, 4.0f, 8.0f));
	CHECK(Get(B).Size == glm::vec3(6.0f, 0.0f, 12.0f));
	change.Drag(Registry, 5.0, true, false);
	CHECK(Get(A).Size == glm::vec3(5.0f, 2.0f, 4.0f));
	CHECK(Get(B).Size == glm::vec3(7.0f, 0.0f, 6.0f));
	change.End();

	const glm::vec3 angle(0.1f, 0.7f, 1.3f);
	Get(A).Angle = Get(B).Angle = angle;
	change.Begin(Registry, { A, B }, Place("Angle"), 1);
	change.Type(Registry, *ReadCalculation("90"), false);
	CHECK(Get(B).Angle.y == doctest::Approx(glm::half_pi<float>()));
	CHECK(Get(B).Angle.x == angle.x);  // Not through degrees and back
	change.Drag(Registry, GetNumber(Place("Angle"), &Get(A).Angle, 1), true, false);
	change.Cancel(Registry);
	CHECK(Get(A).Angle == angle);
}

TEST_CASE_FIXTURE(InspectorFixture, "Defaults come from a new component")
{
	CHECK(std::get<float>(*GetDefault(Place("Speed"))) == 2.0f);
	CHECK(GetDefault(Place("Size")));
	CHECK(GetDefault(Place("Text")));
	CHECK(GetDefault(Place("Mode")));
	CHECK_FALSE(GetDefault(Place("Target")));
	CHECK_FALSE(GetDefault(Place("Surface")));

	Get(A).Speed = 9.0f;
	Get(B).Text = "old";
	Get(B).Target = A;
	ResetComponent(Registry, { A, B }, *ComponentRegistry::Find("InspectorValues"));
	CHECK(Get(A).Speed == 2.0f);
	CHECK(Get(B).Text == "new");
	CHECK(Get(B).Target == A);

	// No behaviour starts or ends for it
	InspectorBehaviour::s_Ended = 0;
	CHECK(std::get<float>(*GetDefault(Place("Height", "InspectorBehaviour"))) == 1.5f);
	CHECK(InspectorBehaviour::s_Ended == 0);
}

TEST_CASE_FIXTURE(InspectorFixture, "Components of several entities")
{
	const ComponentType& light = *ComponentRegistry::Find("PointLight");
	const ComponentType& transform = *ComponentRegistry::Find("Transform");
	const auto contains = [](const auto& list, const ComponentType& type) { return std::find(list.begin(), list.end(), &type) != list.end(); };
	Registry.emplace<PointLight>(A).Range = 5.0f;
	Registry.emplace<UnknownComponents>(B).Texts["Lost"] = "{}";

	ComponentList list = ListComponents(Registry, { A, B });
	CHECK(contains(list.Common, transform));
	CHECK(contains(list.Partly, light));
	CHECK(contains(list.Missing, light));
	CHECK_FALSE(contains(list.Common, light));
	CHECK(list.Unknown == std::vector<std::string>{ "Lost" });

	AddComponent(Registry, { A, B }, light);
	CHECK(Registry.get<PointLight>(A).Range == 5.0f);
	CHECK(contains(ListComponents(Registry, { A, B }).Common, light));
	RemoveComponent(Registry, { A, B, C }, light);
	CHECK_FALSE(contains(ListComponents(Registry, { A, B }).Partly, light));

	CHECK(CheckRemove(TestScene, { A }, *ComponentRegistry::Find("Name")) != "");
	CHECK(CheckRemove(TestScene, { A, B }, transform) == "");
	TestScene.SetParent(B, A);
	CHECK(CheckRemove(TestScene, { A }, transform) != "");
	CHECK(CheckRemove(TestScene, { B }, transform) != "");
	CHECK(CheckRemove(TestScene, { C }, transform) == "");
}

TEST_CASE_FIXTURE(InspectorFixture, "A component as text")
{
	Get(A).Speed = 8.0f;
	Get(A).Target = C;
	Get(A).Surface = std::make_shared<Material>();
	Get(A).Surface->Roughness = 0.25f;
	Get(B).Target = B;

	SUBCASE("All of it")
	{
		const std::string text = WriteComponent(TestScene, A, "InspectorValues");
		CHECK(FindComponent(text) == "InspectorValues");
		const entt::entity bare = TestScene.Create("Bare");
		REQUIRE(ReadComponent(text, "Test", TestScene, { B, bare }));
		CHECK(Get(B).Speed == 8.0f);
		CHECK(Get(B).Target == C);
		CHECK(Get(bare).Surface == Get(A).Surface);  // The scene has an equal one

		Get(A).Target = entt::null;
		REQUIRE(ReadComponent(WriteComponent(TestScene, A, "InspectorValues"), "Test", TestScene, { B }));
		CHECK(Get(B).Target == entt::entity(entt::null));  // Nothing is a value too
	}
	SUBCASE("One field")
	{
		REQUIRE(ReadComponent(WriteComponent(TestScene, A, "InspectorValues", "Speed"), "Test", TestScene, { B }));
		CHECK(Get(B).Speed == 8.0f);
		CHECK(Get(B).Target == B);
	}
	SUBCASE("One field of a longer text")
	{
		const std::string text = WriteComponent(TestScene, A, "InspectorValues");
		REQUIRE(ReadComponent(text, "Test", TestScene, { B }, "Speed"));
		CHECK(Get(B).Speed == 8.0f);
		CHECK(Get(B).Target == B);
		CHECK_FALSE(ReadComponent(WriteComponent(TestScene, A, "InspectorValues", "Target"), "Test", TestScene, { B }, "Speed"));
		CHECK(Get(B).Target == B);
	}
	SUBCASE("Other texts")
	{
		CHECK(WriteComponent(TestScene, A, "PointLight") == "");
		for (const char* text : { "", "5", "[]", "{}", R"({"Component":"Nobody","Values":{}})", R"({"Component":"PointLight"})", R"({"Component":5,"Values":{}})" })
		{
			CHECK(FindComponent(text) == "");
			CHECK_FALSE(ReadComponent(text, "Test", TestScene, { B }));
		}
		CHECK(FindComponent(WriteBranches(TestScene, { A })) == "");
		CHECK(ReadBranches(WriteComponent(TestScene, A, "InspectorValues"), "Test", TestScene).empty());
	}
}

// Chapter 70b
TEST_CASE("Changes of a copy as a list")
{
	const fs::path folder = fs::temp_directory_path() / "VizPsycheCopyChangeTests";
	fs::remove_all(folder);
	fs::create_directories(folder);
	Scene scene;
	entt::registry& registry = scene.GetRegistry();
	const auto add = [&](const char* name, entt::entity parent = entt::null)
	{
		const entt::entity entity = scene.Create(name);
		registry.emplace<Transform>(entity);
		scene.SetParent(entity, parent, false);
		return entity;
	};
	const entt::entity lamp = add("Lamp"), bulb = add("Bulb", lamp), shade = add("Shade", lamp);
	registry.emplace<PointLight>(bulb);
	CHECK(CheckNewPrefab(scene, lamp) == "");
	REQUIRE(SaveAsPrefab(scene, lamp, Paths::ToUtf8(folder / "lamp.prefab")));
	CHECK(CheckNewPrefab(scene, lamp).starts_with("This is a copy"));
	CHECK(CheckNewPrefab(scene, bulb).starts_with("This is a part"));

	registry.get<PointLight>(bulb).Range = 77.0f;
	registry.emplace<PointLight>(lamp);
	scene.Remove(shade);
	const entt::entity cup = add("Cup", lamp);
	const PartChangeMap changes = GetPartChanges(scene);
	const std::vector<ChangeLine> lines = ListChanges(scene, lamp, changes);
	REQUIRE(lines.size() == 3);
	CHECK(lines[0].Entity == lamp);
	CHECK(lines[0].Value == "PointLight");
	CHECK(lines[1].Name == "Shade");
	CHECK(lines[1].Value == "");
	CHECK(lines[2].Entity == bulb);
	CHECK(DescribeValue(lines[2].Value) == "Point Light: Range");
	CHECK(DescribeValue("PointLight") == "Point Light");

	const auto values = CollectChanges(scene, { cup, bulb, lamp }, changes);
	REQUIRE(values.size() == 2);
	CHECK(values.at("PointLight") == Entities{ lamp });
	CHECK(values.at("PointLight.Range") == Entities{ bulb });
	CHECK(IsFromFile(scene, bulb, "Transform"));
	CHECK_FALSE(IsFromFile(scene, lamp, "Transform"));  // Where a copy is belongs to the copy
	CHECK(IsFromFile(scene, lamp, "PointLight"));
	CHECK_FALSE(IsFromFile(scene, cup, "PointLight"));

	scene.Clear();
	Assets::Clear();
	fs::remove_all(folder);
}

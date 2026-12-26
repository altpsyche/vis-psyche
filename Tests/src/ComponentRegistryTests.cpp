// Tests/src/ComponentRegistryTests.cpp
// Chapter 58: Component Registry — a component survives the way to JSON and back.

#include <doctest.h>

#include <VizEngine/Core/ComponentFile.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Scene.h>

using namespace VizEngine;

// A component of an application, with a field of each simple type
struct TestDoor
{
	float Width = 1.5f;
	int Steps = 3;
	bool Locked = false;
	std::string Label = "Exit";
	glm::vec3 Hinge = glm::vec3(0.0f);
	float Angle = 0.0f;  // Hidden
};
struct TestMark {};     // Without data
struct TestStranger { int Value = 0; };  // Nobody registers it

struct ComponentFixture
{
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();
	entt::entity Entity = Registry.create();

	ComponentFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<TestDoor>("TestDoor")
				.Field("Width", &TestDoor::Width, { 0.0f, 2.0f })
				.Field("Steps", &TestDoor::Steps)
				.Field("Locked", &TestDoor::Locked)
				.Field("Label", &TestDoor::Label)
				.Field("Hinge", &TestDoor::Hinge)
				.Hidden("Angle", &TestDoor::Angle);
			ComponentRegistry::Register<TestMark>("TestMark");
			return true;
		}();
		(void)s_Once;
	}
};

TEST_CASE_FIXTURE(ComponentFixture, "Every kind of field survives JSON")
{
	// 50 is outside of the range, which is only for the slider
	Registry.emplace<TestDoor>(Entity, 50.0f, -7, true, "\"Way out\"\n\xC3\xA4", glm::vec3(0.1f, -2.0f, 1e-7f), 0.3f);
	Registry.emplace<TestMark>(Entity);

	const entt::entity copy = Registry.create();
	REQUIRE(FromJson(ToJson(Registry, Entity), Registry, copy));

	REQUIRE(Registry.all_of<TestDoor, TestMark>(copy));
	const auto& door = Registry.get<TestDoor>(copy);
	CHECK(door.Width == 50.0f);
	CHECK(door.Steps == -7);
	CHECK(door.Locked);
	CHECK(door.Label == "\"Way out\"\n\xC3\xA4");
	CHECK(door.Hinge == glm::vec3(0.1f, -2.0f, 1e-7f));
	CHECK(door.Angle == 0.3f);
}

TEST_CASE_FIXTURE(ComponentFixture, "A rotation is in degrees in the text")
{
	auto& transform = Registry.emplace<Transform>(Entity);
	transform.SetRotationDegrees(glm::vec3(0.0f, -80.0f, 45.0f));

	const std::string text = ToJson(Registry, Entity);
	CHECK(text.find("-80.0") != std::string::npos);

	const entt::entity copy = Registry.create();
	REQUIRE(FromJson(text, Registry, copy));
	const glm::vec3 difference = Registry.get<Transform>(copy).Rotation - transform.Rotation;
	CHECK(glm::length(difference) < 1e-6f);
}

TEST_CASE_FIXTURE(ComponentFixture, "Wrong and missing entries keep their values")
{
	REQUIRE(FromJson(R"({
		"TestDoor": { "Width": "wide", "Steps": 1.5, "Locked": 1, "Label": 5, "Hinge": [1, 2], "Unknown": 1 },
		"PointLight": { "Range": 4 },
		"TestMark": 5, "Nothing": {}, "Instances": {} })", Registry, Entity));

	const auto& door = Registry.get<TestDoor>(Entity);
	CHECK(door.Width == 1.5f);
	CHECK(door.Steps == 3);
	CHECK_FALSE(door.Locked);
	CHECK(door.Label == "Exit");
	CHECK(door.Hinge == glm::vec3(0.0f));
	CHECK(Registry.get<PointLight>(Entity).Range == 4.0f);
	CHECK(Registry.get<PointLight>(Entity).Linear == 0.09f);
	CHECK_FALSE(Registry.any_of<TestMark, Instances>(Entity));

	for (const char* text : { "", "{ \"TestDoor\": ", "[]", "5" })
		CHECK_FALSE(FromJson(text, Registry, Entity));
}

TEST_CASE_FIXTURE(ComponentFixture, "Results of systems and unknown components are not in the text")
{
	const entt::entity parent = TestScene.Create("Parent");
	Registry.emplace<Transform>(parent);
	Registry.emplace<Transform>(Entity);
	Registry.emplace<TestStranger>(Entity);
	REQUIRE(TestScene.SetParent(Entity, parent));
	TestScene.SetEnabled(Entity, false);
	TestScene.UpdateWorldTransforms();

	const std::string text = ToJson(Registry, Entity);
	CHECK(text.find("\"Disabled\"") != std::string::npos);
	for (const char* name : { "Hierarchy", "WorldTransform", "Inactive", "TestStranger" })
		CHECK(text.find(name) == std::string::npos);
}

TEST_CASE_FIXTURE(ComponentFixture, "The first component with a name stays")
{
	const size_t count = ComponentRegistry::GetAll().size();
	ComponentRegistry::Register<TestStranger>("TestDoor").Field("Value", &TestStranger::Value);
	ComponentRegistry::Register<TestDoor>("Gate");

	CHECK(ComponentRegistry::GetAll().size() == count);
	CHECK(ComponentRegistry::Find("Gate") == nullptr);
	CHECK(ComponentRegistry::Find("TestDoor")->Fields.size() == 6);
}

// Chapter 58b

TEST_CASE_FIXTURE(ComponentFixture, "The look of a scene survives JSON")
{
	auto& environment = Registry.emplace<Environment>(Entity);  // Without a sky, which needs OpenGL
	environment.IBLIntensity = 0.7f;
	environment.GroundColor = glm::vec3(0.1f, 0.2f, 0.3f);
	auto& look = Registry.emplace<PostProcessing>(Entity);
	look.ToneMapping = 1;
	look.ColorGrading = true;
	look.Brightness = -0.2f;

	const std::string text = ToJson(Registry, Entity);
	CHECK(text.find("\"Reinhard Extended\"") != std::string::npos);
	CHECK(text.find("\"Sky\"") == std::string::npos);

	const entt::entity copy = Registry.create();
	REQUIRE(FromJson(text, Registry, copy));
	CHECK(Registry.get<Environment>(copy).SkyPtr == nullptr);
	CHECK(Registry.get<Environment>(copy).IBLIntensity == 0.7f);
	CHECK(Registry.get<Environment>(copy).GroundColor == glm::vec3(0.1f, 0.2f, 0.3f));
	CHECK(Registry.get<PostProcessing>(copy).ToneMapping == 1);
	CHECK(Registry.get<PostProcessing>(copy).ColorGrading);
	CHECK(Registry.get<PostProcessing>(copy).Brightness == -0.2f);
}

TEST_CASE_FIXTURE(ComponentFixture, "A choice is a known name or a number")
{
	auto& look = Registry.emplace<PostProcessing>(Entity);
	REQUIRE(FromJson(R"({ "PostProcessing": { "ToneMapping": "Uncharted 2" } })", Registry, Entity));
	CHECK(look.ToneMapping == 4);
	REQUIRE(FromJson(R"({ "PostProcessing": { "ToneMapping": "Sepia" } })", Registry, Entity));
	CHECK(look.ToneMapping == 4);
	REQUIRE(FromJson(R"({ "PostProcessing": { "ToneMapping": 2 } })", Registry, Entity));
	CHECK(look.ToneMapping == 2);

	// Nobody has a name for 9, so the number stays a number
	look.ToneMapping = 9;
	const std::string text = ToJson(Registry, Entity);
	look.ToneMapping = 0;
	REQUIRE(FromJson(text, Registry, Entity));
	CHECK(look.ToneMapping == 9);
}

// Tests/src/SceneFileTests.cpp
// Chapter 59: Scene Files — a scene survives the way through its file, also through a bad one.
// Meshes and textures need OpenGL, so the scenes here have none.

#include <doctest.h>

#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Core/UUID.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

struct TestPointer { entt::entity Target = entt::null; };

// A scene file in a folder of its own. The folder is deleted at the end of each test
struct SceneFileFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheSceneTests";
	fs::path File = Folder / "test.scene";
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();

	SceneFileFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<TestPointer>("TestPointer").Field("Target", &TestPointer::Target);
			return true;
		}();
		(void)s_Once;
		fs::remove_all(Folder);
	}
	~SceneFileFixture() { fs::remove_all(Folder); }

	entt::entity Add(const std::string& name, entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		TestScene.SetParent(entity, parent);
		return entity;
	}

	entt::entity Find(const std::string& name)
	{
		for (auto [entity, other] : Registry.view<Name>().each())
			if (other.Value == name) return entity;
		return entt::null;
	}

	std::string Read() const
	{
		std::ifstream stream(File);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	bool Load(const std::string& text)
	{
		fs::create_directories(Folder);
		std::ofstream(File) << text;
		return LoadScene(File, TestScene);
	}

	// "Lamp(Bulb(),Shade())" for each root
	std::string Tree(entt::entity entity)
	{
		std::string text = Registry.get<Name>(entity).Value + "(";
		for (entt::entity child : TestScene.GetChildren(entity)) text += Tree(child);
		return text + ")";
	}
	std::string Tree()
	{
		std::string text;
		for (entt::entity root : TestScene.GetRoots()) text += Tree(root);
		return text;
	}
};

TEST_CASE("A UUID survives as text")
{
	std::set<UUID> ids;
	for (int i = 0; i < 1000; i++)
	{
		const UUID id = UUID::Create();
		const std::string text = id.ToText();
		REQUIRE(text.size() == 36);
		CHECK(text[14] == '4');  // The version
		CHECK(std::string("89ab").find(text[19]) != std::string::npos);
		CHECK(UUID::FromText(text) == id);
		ids.insert(id);
	}
	CHECK(ids.size() == 1000);

	const auto id = UUID::FromText("F47AC10B-58cc-4372-a567-0e02b2c3d479");
	REQUIRE(id);
	CHECK(id->High == 0xf47ac10b58cc4372ull);
	CHECK(id->Low == 0xa5670e02b2c3d479ull);
	for (const char* text : { "", "f47ac10b", "f47ac10b-58cc-4372-a567-0e02b2c3d47", "f47ac10b-58cc-4372-a567-0e02b2c3d47g",
		"f47ac10b058cc-4372-a567-0e02b2c3d479", "f47ac10b-58cc-4372-a567-0e02b2c3d4790" })
	{
		CAPTURE(text);
		CHECK_FALSE(UUID::FromText(text));
	}
}

TEST_CASE_FIXTURE(SceneFileFixture, "Save, load and save give the same text")
{
	const entt::entity lamp = Add("Lamp");
	Add("Ground");
	const entt::entity bulb = Add("Bulb", lamp);
	Add("Shade", lamp);
	Registry.get<Transform>(bulb).Position = glm::vec3(0.1f, -2.0f, 1e-7f);
	Registry.emplace<PointLight>(bulb).Range = 4.0f;
	auto& air = Registry.emplace<Atmosphere>(TestScene.Create("Sky"));
	air.UseTime = true;
	air.Hour = 3.3f;
	const Atmosphere before = air;
	TestScene.SetEnabled(lamp, false);
	TestScene.SetActiveCamera(bulb);
	const UUID id = TestScene.GetID(bulb);

	REQUIRE(SaveScene(File, TestScene));
	const std::string text = Read();
	const std::string tree = Tree();
	CHECK(tree == "Lamp(Bulb()Shade())Ground()Sky()");

	REQUIRE(LoadScene(File, TestScene));
	CHECK_FALSE(Registry.valid(lamp));
	CHECK(Tree() == tree);
	CHECK(TestScene.Find(id) == Find("Bulb"));
	CHECK(TestScene.GetActiveCamera() == Find("Bulb"));
	CHECK_FALSE(TestScene.IsEnabled(Find("Lamp")));
	CHECK(Registry.get<PointLight>(Find("Bulb")).Range == 4.0f);
	CHECK(Registry.get<Transform>(Find("Bulb")).Position == glm::vec3(0.1f, -2.0f, 1e-7f));
	CHECK(Registry.get<Atmosphere>(Find("Sky")) == before);

	REQUIRE(SaveScene(File, TestScene));
	CHECK(Read() == text);
}

TEST_CASE_FIXTURE(SceneFileFixture, "The order does not depend on what was deleted")
{
	const entt::entity first = Add("A");
	for (const char* name : { "B", "C", "D" }) Add(name);
	TestScene.Remove(first);  // EnTT puts the last one in its place
	Add("E");
	CHECK(Tree() == "B()C()D()E()");

	REQUIRE(SaveScene(File, TestScene));
	REQUIRE(LoadScene(File, TestScene));
	CHECK(Tree() == "B()C()D()E()");
}

TEST_CASE_FIXTURE(SceneFileFixture, "A reference finds its target again")
{
	const entt::entity a = Add("A");
	const entt::entity b = Add("B");
	const entt::entity c = Add("C");
	const entt::entity gone = Add("Gone");
	Registry.emplace<TestPointer>(a, b);     // Forwards
	Registry.emplace<TestPointer>(b, a);     // Backwards
	Registry.emplace<TestPointer>(c, gone);  // To nothing
	TestScene.Remove(gone);

	REQUIRE(SaveScene(File, TestScene));
	REQUIRE(LoadScene(File, TestScene));
	CHECK(Registry.get<TestPointer>(Find("A")).Target == Find("B"));
	CHECK(Registry.get<TestPointer>(Find("B")).Target == Find("A"));
	CHECK(Registry.get<TestPointer>(Find("C")).Target == entt::entity(entt::null));
}

TEST_CASE_FIXTURE(SceneFileFixture, "A copied branch points to itself")
{
	const entt::entity outside = Add("Outside");
	const entt::entity root = Add("Root");
	const entt::entity child = Add("Child", root);
	Registry.emplace<TestPointer>(root, child);
	Registry.emplace<TestPointer>(child, outside);

	const entt::entity copy = TestScene.Duplicate(root);
	const entt::entity childCopy = TestScene.GetChildren(copy).front();
	CHECK(Registry.get<TestPointer>(copy).Target == childCopy);
	CHECK(Registry.get<TestPointer>(childCopy).Target == outside);
	CHECK(Registry.get<TestPointer>(root).Target == child);
	CHECK(TestScene.GetID(copy) != TestScene.GetID(root));
}

TEST_CASE_FIXTURE(SceneFileFixture, "What is transient is not in the file")
{
	const entt::entity made = Add("Made");
	Registry.emplace<Transient>(made);
	Add("Below", made);
	Registry.emplace<TestPointer>(Add("Kept"), made);
	Registry.emplace<Transform>(Registry.create());  // Nobody gave it an ID, but it is part of the scene

	REQUIRE(SaveScene(File, TestScene));
	REQUIRE(LoadScene(File, TestScene));
	CHECK(Registry.view<Identity>().size() == 2);
	CHECK(Registry.get<TestPointer>(Find("Kept")).Target == entt::entity(entt::null));
}

TEST_CASE_FIXTURE(SceneFileFixture, "Saving does not put generated entities into the object list")
{
	Add("Kept");
	const entt::entity made = Registry.create();  // No name, no ID, like the grid (Chapter 62)
	Registry.emplace<Transient>(made);

	REQUIRE(SaveScene(File, TestScene));
	CHECK(TestScene.GetRoots().size() == 1);
	CHECK_FALSE(Registry.all_of<Identity>(made));
}

TEST_CASE_FIXTURE(SceneFileFixture, "Entities still share a material after loading")
{
	auto shared = std::make_shared<Material>(glm::vec4(0.1f, 0.2f, 0.3f, 1.0f), 0.6f, 0.7f);
	shared->Name = "Shared";
	Registry.emplace<MeshRenderer>(Add("A")).Surface = shared;
	Registry.emplace<MeshRenderer>(Add("B"));
	Registry.emplace<MeshRenderer>(Add("C")).Surface = shared;

	REQUIRE(SaveScene(File, TestScene));
	REQUIRE(LoadScene(File, TestScene));
	const auto& surface = Registry.get<MeshRenderer>(Find("A")).Surface;
	CHECK(surface != shared);
	CHECK(surface == Registry.get<MeshRenderer>(Find("C")).Surface);
	CHECK(surface != Registry.get<MeshRenderer>(Find("B")).Surface);
	CHECK(surface->Name == "Shared");
	CHECK(surface->BaseColor == shared->BaseColor);
	CHECK(surface->Roughness == 0.7f);
}

TEST_CASE_FIXTURE(SceneFileFixture, "Unknown components are kept, also in a copy")
{
	REQUIRE(Load(R"({ "Version": 1, "Entities": [ { "ID": "f47ac10b-58cc-4372-a567-0e02b2c3d479", "Components": {
		"Name": { "Value": "Door" }, "FromAPlugin": { "Speed": 0.3, "Names": ["a", "b"] } } } ] })"));
	const entt::entity copy = TestScene.Duplicate(Find("Door"));
	TestScene.Remove(TestScene.GetRoots().front());
	REQUIRE(Registry.valid(copy));

	REQUIRE(SaveScene(File, TestScene));
	const std::string text = Read();
	CHECK(text.find("\"FromAPlugin\"") != std::string::npos);
	CHECK(text.find("\"Speed\": 0.3,") != std::string::npos);
}

TEST_CASE_FIXTURE(SceneFileFixture, "A file with mistakes loads as far as possible")
{
	const std::string a = "00000000-0000-4000-8000-00000000000a", b = "00000000-0000-4000-8000-00000000000b";
	const std::string end = R"(", "Components": { "Transform": {}, "Name": { "Value": )";
	REQUIRE(Load(R"({ "Version": 1, "Camera": 7, "Materials": [ 5 ], "Entities": [ 3, {},
		{ "ID": ")" + a + R"(", "Parent": ")" + b + end + R"("A" } } },
		{ "ID": ")" + b + R"(", "Parent": ")" + a + end + R"("B" } } },
		{ "ID": ")" + a + R"(", "Parent": "nobody)" + end + R"("Twin" }, "TestPointer": { "Target": "x" }, "MeshRenderer": { "Material": 9 } } }
		] })"));

	CHECK(Registry.view<Identity>().size() == 5);
	CHECK(TestScene.GetParent(Find("A")) == Find("B"));   // The first one wins, the second would be a circle
	CHECK(TestScene.GetParent(Find("B")) == entt::entity(entt::null));
	CHECK(TestScene.GetID(Find("A")).ToText() == a);
	CHECK(TestScene.GetID(Find("Twin")).ToText() != a);
	CHECK(Registry.get<MeshRenderer>(Find("Twin")).Surface != nullptr);
	CHECK(TestScene.GetActiveCamera() == entt::entity(entt::null));
	CHECK_FALSE(TestScene.IsBelow(TestScene.GetActiveCamera(), Find("A")));
}

TEST_CASE_FIXTURE(SceneFileFixture, "A broken file leaves the scene alone")
{
	const entt::entity entity = Add("Still here");
	CHECK_FALSE(LoadScene(File, TestScene));  // There is no file yet
	for (const char* text : { "", "{ \"Version\": 1, \"Entities\": [", "[]", "{}", "{ \"Version\": 1, \"Entities\": 5 }",
		"{ \"Entities\": [] }", "{ \"Version\": 99, \"Entities\": [] }" })
	{
		CAPTURE(text);
		CHECK_FALSE(Load(text));
		CHECK(Registry.valid(entity));
	}
}

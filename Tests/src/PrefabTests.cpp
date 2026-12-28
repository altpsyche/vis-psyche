// Tests/src/PrefabTests.cpp
// Chapter 60: Prefabs — copies stay linked to their file and keep what is their own.
// Meshes need OpenGL, so the prefabs here have none.

#include <doctest.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Core/SceneFile.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

struct PrefabTestPointer { entt::entity Target = entt::null; };
struct PrefabTestCounter { int Limit = 5; int Count = 0; };

// A lamp: Pivot(Bulb()), where the bulb points to the pivot. An absolute path works as the path of an asset too
struct PrefabFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsychePrefabTests";
	fs::path SceneFile = Folder / "test.scene";
	std::string Path = Paths::ToUtf8(Folder / "lamp.prefab");
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();
	entt::entity Pivot, Bulb;

	PrefabFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<PrefabTestPointer>("PrefabTestPointer").Field("Target", &PrefabTestPointer::Target);
			ComponentRegistry::Register<PrefabTestCounter>("PrefabTestCounter")
				.Field("Limit", &PrefabTestCounter::Limit).Hidden("Count", &PrefabTestCounter::Count);
			return true;
		}();
		(void)s_Once;
		fs::remove_all(Folder);
		Pivot = Add("Pivot");
		Bulb = Add("Bulb", Pivot);
		Registry.get<Transform>(Pivot).Position = glm::vec3(1.0f, 2.0f, 3.0f);
		Registry.get<Transform>(Pivot).Rotation = glm::vec3(0.0f, 0.08f, 0.0f);
		Registry.emplace<PrefabTestCounter>(Pivot, 5, 3);
		Registry.emplace<PointLight>(Bulb);
		Registry.emplace<PrefabTestPointer>(Bulb, Pivot);
	}
	~PrefabFixture()
	{
		Assets::Clear();
		fs::remove_all(Folder);
	}

	entt::entity Add(const std::string& name, entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		TestScene.SetParent(entity, parent, false);
		return entity;
	}

	entt::entity Find(const std::string& name)
	{
		for (auto [entity, other] : Registry.view<Name>().each())
			if (other.Value == name) return entity;
		return entt::null;
	}

	entt::entity Child(entt::entity entity) { return TestScene.GetChildren(entity).at(0); }

	static std::string Read(const fs::path& file)
	{
		std::ifstream stream(file);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	static void Replace(const fs::path& file, const std::string& from, const std::string& to)
	{
		std::string text = Read(file);
		REQUIRE(text.find(from) != std::string::npos);
		text.replace(text.find(from), from.size(), to);
		std::ofstream(file) << text;
	}
	bool Has(const std::string& text) const { return Read(SceneFile).find(text) != std::string::npos; }

	// The first copy in the scene file
	std::string Link() const
	{
		const std::string text = Read(SceneFile);
		const size_t begin = text.find("\"Prefab\"");
		return text.substr(begin, text.find("\"ID\"", begin) - begin);
	}

	void SaveAndLoad()
	{
		REQUIRE(SaveScene(SceneFile, TestScene));
		REQUIRE(LoadScene(SceneFile, TestScene));
	}
};

TEST_CASE("The ID of a part is always the same and never used twice")
{
	const UUID copy = *UUID::FromText("f47ac10b-58cc-4372-a567-0e02b2c3d479");
	const UUID part = *UUID::FromText("0a81099b-5c0f-441d-8542-256f43c00a85");
	CHECK(UUID::Combine(copy, part).ToText() == "a684e91b-3ccd-84b1-9d33-9a2379426b52");  // Files contain it
	CHECK(UUID::Combine(copy, UUID::Combine(copy, part)) != part);

	std::set<UUID> ids;
	for (uint64_t a = 0; a < 200; a++)
		for (uint64_t b = 0; b < 200; b++)
			ids.insert(UUID::Combine({ 0, a }, { 0, b }));
	CHECK(ids.size() == 200 * 200);
}

TEST_CASE_FIXTURE(PrefabFixture, "A branch becomes a copy of its own prefab")
{
	const UUID id = TestScene.GetID(Pivot);
	const UUID bulb = TestScene.GetID(Bulb);
	const entt::entity watcher = Add("Watcher");
	Registry.emplace<PrefabTestPointer>(watcher, Bulb);
	const entt::entity below = Add("Below", Bulb);
	Registry.get<Transform>(below).Position.x = 7.0f;
	Registry.emplace<Transient>(Add("Generated", Pivot));
	TestScene.SetParent(below, entt::null, false);

	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	CHECK(TestScene.GetID(Pivot) == id);
	CHECK(TestScene.GetID(Bulb) == UUID::Combine(id, bulb));
	CHECK(TestScene.GetPrefabRoot(Bulb) == Pivot);
	CHECK(GetPrefabPath(TestScene, Bulb) == GetPrefabPath(TestScene, Pivot));
	CHECK_FALSE(SaveAsPrefab(TestScene, watcher, Path));                          // The file exists
	CHECK_FALSE(SaveAsPrefab(TestScene, Pivot, Path + "2"));                      // Is a copy
	CHECK_FALSE(SaveAsPrefab(TestScene, Bulb, Path + "2"));                       // Is a part
	CHECK(Read(Path).find("Generated") == std::string::npos);
	CHECK(Read(Path).find("\"Count\"") == std::string::npos);

	TestScene.SetParent(below, Bulb, false);  // An entity of the scene below a part
	for (int i = 0; i < 2; i++)
	{
		SaveAndLoad();
		CHECK_FALSE(Has("Bulb"));
		// 0.08 is not the same after its first way through degrees, but from then on it is
		CHECK((Link().find("Rotation") == std::string::npos || i == 0));
		CHECK_FALSE(Has("Limit"));
		CHECK(Has("\"Count\": 3"));
		Pivot = Find("Pivot");
		Bulb = Find("Bulb");
		CHECK(TestScene.GetID(Bulb) == UUID::Combine(id, bulb));
		CHECK(Registry.get<PrefabTestPointer>(Find("Watcher")).Target == Bulb);
		CHECK(Registry.get<PrefabTestPointer>(Bulb).Target == Pivot);
		CHECK(TestScene.GetParent(Find("Below")) == Bulb);
		CHECK(Registry.get<Transform>(Find("Below")).Position.x == 7.0f);
		CHECK(TestScene.GetPrefabRoot(Find("Below")) == entt::entity(entt::null));
		CHECK(Registry.get<Transform>(Pivot).Position == glm::vec3(1.0f, 2.0f, 3.0f));
	}
}

TEST_CASE_FIXTURE(PrefabFixture, "A change of the file reaches the copies, except for their own values")
{
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	const entt::entity other = AddPrefab(TestScene, Path);
	REQUIRE(other != entt::entity(entt::null));
	CHECK(Registry.get<Transform>(other).Position == glm::vec3(0.0f));
	CHECK(Registry.get<PrefabTestCounter>(other).Count == 0);
	Registry.get<Name>(other).Value = "Other";
	Registry.get<PrefabTestCounter>(other).Limit = 9;
	REQUIRE(SaveScene(SceneFile, TestScene));

	Replace(Path, "\"Limit\": 5", "\"Limit\": 6");
	Replace(Path, "\"Range\": 0", "\"Range\": 4");
	Assets::LoadPrefab(Path);
	REQUIRE(Assets::GetBrokenFiles().empty());
	REQUIRE(SaveScene(SceneFile, TestScene));  // Still compares with the old contents
	REQUIRE(LoadScene(SceneFile, TestScene));
	CHECK(Registry.get<PrefabTestCounter>(Find("Pivot")).Limit == 6);
	CHECK(Registry.get<PrefabTestCounter>(Find("Other")).Limit == 9);
	CHECK(Registry.get<PointLight>(Child(Find("Pivot"))).Range == 4.0f);
	CHECK(Registry.get<PointLight>(Child(Find("Other"))).Range == 4.0f);
}

TEST_CASE_FIXTURE(PrefabFixture, "Components of the root can be added and removed")
{
	Registry.emplace<PointLight>(Pivot);
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	Registry.remove<PointLight>(Pivot);
	Registry.emplace<CameraLens>(Pivot).FOV = 30.0f;
	TestScene.SetEnabled(Pivot, false);
	SaveAndLoad();
	Pivot = Find("Pivot");
	CHECK_FALSE(Registry.all_of<PointLight>(Pivot));
	CHECK_FALSE(TestScene.IsEnabled(Pivot));
	CHECK(Registry.get<CameraLens>(Pivot).FOV == 30.0f);

	// The hidden Count is in the scene. It must not bring back a component that the file has lost
	Replace(Path, "\"PrefabTestCounter\"", "\"Nobody\"");
	Assets::LoadPrefab(Path);
	REQUIRE(LoadScene(SceneFile, TestScene));
	CHECK_FALSE(Registry.all_of<PrefabTestCounter>(Find("Pivot")));
	SaveAndLoad();
	CHECK_FALSE(Has("Nobody"));  // Unknown, but the same as in the prefab
}

TEST_CASE_FIXTURE(PrefabFixture, "References of the root")
{
	const entt::entity watcher = Add("Watcher");
	Registry.emplace<PrefabTestPointer>(Pivot, Bulb);
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	SaveAndLoad();
	CHECK_FALSE(Has("Target"));  // Every copy points to its own bulb
	Pivot = Find("Pivot");
	CHECK(Registry.get<PrefabTestPointer>(Pivot).Target == Child(Pivot));

	Registry.get<PrefabTestPointer>(Pivot).Target = Find("Watcher");
	SaveAndLoad();
	CHECK(Registry.get<PrefabTestPointer>(Find("Pivot")).Target == Find("Watcher"));

	Registry.get<PrefabTestPointer>(Find("Pivot")).Target = entt::null;
	SaveAndLoad();
	CHECK(Has("\"Target\": null"));
	CHECK(Registry.get<PrefabTestPointer>(Find("Pivot")).Target == entt::entity(entt::null));
	(void)watcher;
}

TEST_CASE_FIXTURE(PrefabFixture, "An unknown component of the root")
{
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	Replace(Path, "\"Name\": {", "\"Door\": { \"Speed\": 1, \"Width\": 3 },\n\"Name\": {");
	Assets::LoadPrefab(Path);
	REQUIRE(SaveScene(SceneFile, TestScene));
	Replace(SceneFile, "\"Components\": {", "\"Components\": { \"Door\": { \"Speed\": 2 }, ");
	REQUIRE(LoadScene(SceneFile, TestScene));
	SaveAndLoad();
	const std::string text = Registry.get<UnknownComponents>(Find("Pivot")).Texts.at("Door");
	CHECK(text == "{\"Speed\":2,\"Width\":3}");
}

TEST_CASE_FIXTURE(PrefabFixture, "A part stays in its copy")
{
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	const entt::entity other = AddPrefab(TestScene, Path);
	CHECK_FALSE(TestScene.SetParent(Bulb, entt::null));
	CHECK_FALSE(TestScene.SetParent(Bulb, other));
	CHECK(TestScene.GetParent(Bulb) == Pivot);
	CHECK(TestScene.SetParent(Pivot, Add("Table")));  // The whole copy can move
}

TEST_CASE_FIXTURE(PrefabFixture, "Duplicate and Unpack")
{
	const UUID bulb = TestScene.GetID(Bulb);
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));

	const entt::entity copy = TestScene.Duplicate(Pivot);
	CHECK(TestScene.GetPrefabRoot(Child(copy)) == copy);
	CHECK(TestScene.GetID(Child(copy)) == UUID::Combine(TestScene.GetID(copy), bulb));
	CHECK(Registry.get<PrefabTestPointer>(Child(copy)).Target == copy);

	const entt::entity single = TestScene.Duplicate(Bulb);
	CHECK(TestScene.GetParent(single) == Pivot);
	CHECK(TestScene.GetPrefabRoot(single) == entt::entity(entt::null));

	Registry.get<Name>(copy).Value = "Copy";
	const UUID before = TestScene.GetID(Child(copy));
	UnpackPrefab(TestScene, copy);
	CHECK(TestScene.GetID(Child(copy)) == before);
	CHECK(TestScene.SetParent(Child(copy), entt::null));
	SaveAndLoad();
	CHECK(TestScene.Find(before) != entt::entity(entt::null));
	CHECK(GetPrefabPath(TestScene, Find("Copy")) == "");
	CHECK(TestScene.GetChildren(Find("Pivot")).size() == 2);
}

TEST_CASE_FIXTURE(PrefabFixture, "A missing or broken file")
{
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	REQUIRE(SaveScene(SceneFile, TestScene));
	const std::string good = Read(Path);
	const std::string scene = Read(SceneFile);
	const std::string id = "\"ID\": \"";
	const std::string first = good.substr(good.find(id), id.size() + 37);

	std::set<std::string> bad = { "", "{}", "{ \"Version\": 2, \"Entities\": [] }",
		"{ \"Version\": 2, \"Entities\": [ {} ] }", "{ \"Version\": 2, \"Entities\": [ 5 ] }",
		"{ \"Version\": 2, \"Entities\": [ {" + first + "}, {" + first + "} ] }",
		"{ \"Version\": 2, \"Entities\": [ {" + first + ", \"Prefab\": \"a\" } ] }" };
	for (const std::string& text : bad)
	{
		CAPTURE(text);
		std::ofstream(Path) << text;
		CHECK(Assets::LoadPrefab(Path) != nullptr);
		CHECK(Assets::GetBrokenFiles().size() == 1);
		CHECK(AddPrefab(TestScene, Path) == entt::entity(entt::null));

		REQUIRE(LoadScene(SceneFile, TestScene));
		const entt::entity copy = TestScene.GetRoots().at(0);
		CHECK(IsPrefabMissing(TestScene, copy));
		CHECK(Registry.all_of<Name, Transform>(copy));
		CHECK(SaveScene(SceneFile, TestScene));  // Nothing gets lost (Chapter 69d)
		CHECK(Read(SceneFile) == scene);
	}

	std::ofstream(Path) << good;
	Assets::LoadPrefab(Path);
	CHECK(Assets::GetBrokenFiles().empty());
	REQUIRE(LoadScene(SceneFile, TestScene));
	CHECK(SaveScene(SceneFile, TestScene));
	CHECK(Read(SceneFile) == scene);
}

TEST_CASE_FIXTURE(PrefabFixture, "Materials without a file")
{
	// MeshRenderer works without a mesh
	Registry.emplace<MeshRenderer>(Pivot).Surface->Roughness = 0.25f;
	Registry.emplace<MeshRenderer>(Bulb).Surface = Registry.get<MeshRenderer>(Pivot).Surface;
	Registry.emplace<MeshRenderer>(Add("Own")).Surface->Roughness = 0.75f;
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	const entt::entity other = AddPrefab(TestScene, Path);
	Registry.get<Name>(other).Value = "Other";
	CHECK(IsPrefabMaterial(TestScene, other, Registry.get<MeshRenderer>(other).Surface));
	CHECK(Registry.get<MeshRenderer>(other).Surface == Registry.get<MeshRenderer>(Pivot).Surface);
	CHECK(Registry.get<MeshRenderer>(Child(other)).Surface == Registry.get<MeshRenderer>(Bulb).Surface);

	Registry.get<MeshRenderer>(other).Surface = Registry.get<MeshRenderer>(Find("Own")).Surface;
	SaveAndLoad();
	CHECK(Registry.get<MeshRenderer>(Find("Other")).Surface == Registry.get<MeshRenderer>(Find("Own")).Surface);
	CHECK(Registry.get<MeshRenderer>(Find("Other")).Surface->Roughness == 0.75f);
	CHECK(Registry.get<MeshRenderer>(Find("Pivot")).Surface->Roughness == 0.25f);

	UnpackPrefab(TestScene, Find("Pivot"));
	CHECK(Registry.get<MeshRenderer>(Find("Pivot")).Surface != Registry.get<MeshRenderer>(Child(Find("Other"))).Surface);
	CHECK(Registry.get<MeshRenderer>(Find("Pivot")).Surface == Registry.get<MeshRenderer>(Child(Find("Pivot"))).Surface);
}

TEST_CASE_FIXTURE(PrefabFixture, "A scene of Chapter 59 still loads")
{
	REQUIRE(SaveScene(SceneFile, TestScene));
	Replace(SceneFile, "\"Version\": 3", "\"Version\": 1");
	REQUIRE(LoadScene(SceneFile, TestScene));
	CHECK(TestScene.GetParent(Find("Bulb")) == Find("Pivot"));
}

TEST_CASE_FIXTURE(PrefabFixture, "A saved file is noticed, also after RemoveUnused")
{
	REQUIRE(SaveAsPrefab(TestScene, Pivot, Path));
	REQUIRE(SaveScene(SceneFile, TestScene));
	Assets::RemoveUnused();  // The copy still uses the prefab
	const std::string first = "\"ID\": \"" + TestScene.GetID(Pivot).ToText() + "\"";
	Replace(Path, "\"Limit\": 5", "\"Limit\": 6");
	Assets::ReloadChanged();
	Assets::ReloadChanged();  // The second call sees that nobody writes any more
	REQUIRE(LoadScene(SceneFile, TestScene));
	CHECK(Registry.get<PrefabTestCounter>(Find("Pivot")).Limit == 6);

	std::ofstream(Path) << "broken";
	Assets::ReloadChanged();
	Assets::ReloadChanged();
	CHECK(Assets::GetBrokenFiles().size() == 1);
	REQUIRE(LoadScene(SceneFile, TestScene));  // The old contents stay
	CHECK(Registry.get<PrefabTestCounter>(Find("Pivot")).Limit == 6);
	CHECK(SaveScene(SceneFile, TestScene));

	// The file is gone, and comes back
	fs::rename(Path, Path + ".away");
	std::ofstream(Path + ".away") << "{ \"Version\": 2, \"Entities\": [ {" << first << "} ] }";
	Assets::LoadPrefab(Path);
	CHECK(AddPrefab(TestScene, Path) == entt::entity(entt::null));
	fs::rename(Path + ".away", Path);
	Assets::ReloadChanged();
	Assets::ReloadChanged();
	CHECK(Assets::GetBrokenFiles().empty());
	CHECK(AddPrefab(TestScene, Path) != entt::entity(entt::null));

	TestScene.Clear();
	Assets::RemoveUnused();
	CHECK(Assets::GetList().empty());
	CHECK(Assets::GetBrokenFiles().empty());
}

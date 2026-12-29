// Tests/src/MaterialEditingTests.cpp
// Chapter 70c: Values of Materials — where values live, who shares them, and how they reach the file.
// Chapter 72g: Materials — materials without an entity, and new material files.
// Textures need OpenGL, so the materials here have none.

#include <doctest.h>

#include <Core/FieldEditing.h>
#include <Core/MaterialEditing.h>
#include <Core/Recovery.h>
#include <Core/SceneDocument.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Material.h>
#include <VizEngine/Core/MaterialFile.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;
using Names = std::vector<std::string>;

// Two boxes share a material file. A lamp has a material inside of its prefab. The last box has one in the scene
struct MaterialFixture
{
	static constexpr const char* Brick = "assets/brick.material";
	static constexpr const char* Lamp = "assets/lamp.prefab";

	fs::path Folder = fs::temp_directory_path() / "VizPsycheMaterialEditingTests";
	SceneRuntime Runtime;
	Scene& TestScene = Runtime.GetScene();
	entt::registry& Registry = TestScene.GetRegistry();
	SceneDocument Document{ Runtime };
	entt::entity A, B, Copy, Own;

	MaterialFixture()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder / "resources/shaders");
		fs::create_directories(Folder / "assets");
		std::ofstream(Folder / "Test.vizproject") << R"({ "name": "VizPsyche Tests", "assets": "assets" })";
		std::ofstream(Folder / "Test.paths.json") << R"({ "engine": "resources", "project": "Test.vizproject" })";
		REQUIRE(Paths::Init(Folder / "Test.paths.json") == "");
		std::ofstream(Folder / Brick) << R"({ "roughness": 0.75, "note": "by hand" })";

		A = Add("A", Assets::GetMaterial(Brick));
		B = Add("B", Assets::GetMaterial(Brick));
		Copy = Add("Lamp", MakeMaterial("Glass"));
		Own = Add("Own", MakeMaterial("Mine"));
		REQUIRE(SaveAsPrefab(TestScene, Copy, Lamp));
		REQUIRE(Document.Save("assets/a.scene"));
		REQUIRE_FALSE(Document.IsChanged());
	}
	~MaterialFixture()
	{
		Registry.clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}

	static std::shared_ptr<Material> MakeMaterial(const std::string& name)
	{
		auto material = std::make_shared<Material>(glm::vec4(1.0f), 0.0f, 0.5f);
		material->Name = name;
		return material;
	}
	entt::entity Add(const std::string& name, std::shared_ptr<Material> material)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		Registry.emplace<MeshRenderer>(entity).Surface = std::move(material);
		return entity;
	}
	Material& Get(entt::entity entity) { return *Registry.get<MeshRenderer>(entity).Surface; }

	entt::entity FindByName(const std::string& name)
	{
		for (const auto [entity, each] : Registry.view<Name>().each())
			if (each.Value == name) return entity;
		FAIL("No entity " << name);
		return entt::null;
	}

	std::string Read(const std::string& path)
	{
		std::ifstream stream(Paths::Resolve(path));
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	// As another program does it (Chapter 67f)
	void Write(const std::string& path, const std::string& text)
	{
		const fs::path file = Paths::Resolve(path);
		const auto old = fs::last_write_time(file);
		std::ofstream(file, std::ios::binary) << text;
		fs::last_write_time(file, old + std::chrono::seconds(1));
		Assets::ReloadChanged();
		Assets::ReloadChanged();  // FileWatch waits until a file is quiet
	}

	static const ComponentType& Owner() { return *ComponentRegistry::Find("MeshRenderer"); }
	static const ComponentField& Find(const ComponentType& type, const std::string& name)
	{
		for (const ComponentField& field : type.Fields)
			if (field.Name == name) return field;
		FAIL("No field " << name);
		return type.Fields.front();
	}
	static const ComponentField& Link() { return Find(Owner(), "Material"); }
	static FieldPlace Place(const std::string& name) { return { &GetMaterialType(), &Find(GetMaterialType(), name), &Owner(), &Link() }; }
};

TEST_CASE_FIXTURE(MaterialFixture, "A material says where it lives and who shares it")
{
	MaterialInfo info = DescribeMaterials(TestScene, { A }, Owner(), Link());
	CHECK(info.Name == "brick");
	CHECK(info.Count == 1);
	CHECK(info.Files == Names{ Brick });
	CHECK(info.Users.size() == 2);
	CHECK(info.Fault == "");

	info = DescribeMaterials(TestScene, { Copy }, Owner(), Link());
	CHECK(info.Files == Names{ Lamp });
	CHECK(info.Users == Entities{ Copy });

	info = DescribeMaterials(TestScene, { Own }, Owner(), Link());
	CHECK(info.Files.empty());

	info = DescribeMaterials(TestScene, { A, B, Copy, Own }, Owner(), Link());
	CHECK(info.Count == 3);
	CHECK(info.Files == Names{ Brick, Lamp });
	CHECK(info.Users.size() == 4);

	const entt::entity none = Add("None", nullptr);
	info = DescribeMaterials(TestScene, { A, none }, Owner(), Link());
	CHECK(info.Count == 0);
	CHECK(info.Fault != "");
	const entt::entity broken = Add("Broken", Assets::GetMaterial("assets/gone.material"));
	CHECK(DescribeMaterials(TestScene, { broken }, Owner(), Link()).Fault != "");
}

TEST_CASE_FIXTURE(MaterialFixture, "A value reaches the material through its entity")
{
	const FieldPlace roughness = Place("Roughness");
	CHECK(HasSameValue(Registry, { A, B }, roughness));
	CHECK_FALSE(HasSameValue(Registry, { A, Own }, roughness));
	SetValue(Registry, { A }, roughness, 0.25f);
	CHECK(Get(B).Roughness == 0.25f);
	CHECK(Get(Own).Roughness == 0.5f);
	CHECK(std::get<float>(GetDefault(roughness).value()) == Material().Roughness);
	CHECK(std::get<glm::vec4>(GetDefault(Place("BaseColor")).value()) == Material().BaseColor);
	CHECK(std::get<Material::AlphaMode>(GetDefault(Place("AlphaMode")).value()) == Material::AlphaMode::Opaque);
	CHECK_FALSE(GetDefault(Place("BaseColorTexture")));

	// Both have the same material, so it must not move twice
	NumberChange change;
	change.Begin(Registry, { A, B, Own }, roughness, 0);
	change.Drag(Registry, 0.5, true, false);
	CHECK(Get(A).Roughness == doctest::Approx(0.5f));
	CHECK(Get(Own).Roughness == doctest::Approx(0.75f));
	change.Cancel(Registry);
	CHECK(Get(A).Roughness == 0.25f);
	change.Begin(Registry, { A, B }, roughness, 0);
	change.Type(Registry, ReadCalculation("*=2").value(), false);
	CHECK(Get(A).Roughness == doctest::Approx(0.5f));
	change.Begin(Registry, { A }, roughness, 0);
	Registry.destroy(A);
	change.Drag(Registry, 0.1, true, false);
	CHECK(Get(B).Roughness == doctest::Approx(0.5f));
}

TEST_CASE_FIXTURE(MaterialFixture, "Make Unique")
{
	const auto shared = Registry.get<MeshRenderer>(A).Surface;
	const entt::entity third = Add("C", shared);
	MakeUnique(Registry, { A, B, Own }, Owner(), Link());
	CHECK(&Get(A) == &Get(B));
	CHECK(&Get(A) != shared.get());
	CHECK(&Get(third) == shared.get());
	CHECK(&Get(A) != &Get(Own));
	CHECK(Get(A).Roughness == 0.75f);
	CHECK(DescribeMaterials(TestScene, { A }, Owner(), Link()).Files.empty());

	// In a copy of a prefab, it is a value of the copy
	MakeUnique(Registry, { Copy }, Owner(), Link());
	const auto changes = GetPartChanges(TestScene);
	REQUIRE(changes.contains(TestScene.GetID(Copy)));
	CHECK(changes.at(TestScene.GetID(Copy)).Values == Names{ "MeshRenderer.Material" });
}

TEST_CASE_FIXTURE(MaterialFixture, "Save writes only what has changed")
{
	Get(A).Metallic = 0.6f;
	Get(Copy).Alpha = Material::AlphaMode::Blend;
	Get(Copy).BaseColor.a = 0.4f;
	const std::string scene = Read("assets/a.scene");
	Document.Compare();
	CHECK(Document.IsChanged());
	CHECK_FALSE(Document.IsSceneChanged());
	CHECK(Document.GetChangedMaterials() == Names{ Brick, Lamp });

	REQUIRE(Document.Save("assets/a.scene"));
	CHECK_FALSE(Document.IsChanged());
	CHECK(Read("assets/a.scene") == scene);
	const std::string text = Read(Brick);
	CHECK(text.find("by hand") != std::string::npos);
	CHECK(text.find("\"metallic\": 0.6") != std::string::npos);
	CHECK(text.find("doubleSided") == std::string::npos);  // Never changed, and not in the file before

	Registry.clear();
	Assets::Clear();
	CHECK(Assets::GetMaterial(Brick)->Metallic == 0.6f);
	CHECK(Assets::GetMaterial(Brick)->Roughness == 0.75f);
	Runtime.SwitchScene("assets/a.scene");
	REQUIRE(Runtime.LoadWantedScene());
	const Material& glass = Get(FindByName("Lamp"));
	CHECK(glass.Alpha == Material::AlphaMode::Blend);
	CHECK(glass.BaseColor.a == 0.4f);
}

TEST_CASE_FIXTURE(MaterialFixture, "The old value again is no change, and all can go back to their files")
{
	Get(A).Roughness = 0.1f;
	CHECK(Assets::GetChangedMaterials() == Names{ Brick });
	Get(A).Roughness = 0.75f;
	CHECK(Assets::GetChangedMaterials().empty());
	Get(Own).Roughness = 0.1f;  // Part of the scene
	CHECK(Assets::GetChangedMaterials().empty());
	Document.Compare();
	CHECK(Document.IsSceneChanged());

	Material* const glass = &Get(Copy);
	Get(A).Roughness = 0.1f;
	Get(Copy).Roughness = 0.2f;
	Document.RevertMaterials();
	CHECK(Document.GetChangedMaterials().empty());
	CHECK(Get(B).Roughness == 0.75f);
	CHECK(Get(Copy).Roughness == 0.5f);
	CHECK(&Get(Copy) == glass);
	CHECK(Get(Copy).Name == "Glass");
}

TEST_CASE_FIXTURE(MaterialFixture, "A file that cannot be written keeps the star")
{
	Get(A).Roughness = 0.1f;
	fs::remove(Paths::Resolve(Brick));
	CHECK_FALSE(Document.Save("assets/a.scene"));
	CHECK(Document.IsChanged());
	CHECK_FALSE(Document.IsSceneChanged());
	CHECK(Get(A).Roughness == 0.1f);
}

TEST_CASE_FIXTURE(MaterialFixture, "Another program writes the same file")
{
	Get(A).Roughness = 0.1f;
	Write(Brick, R"({ "roughness": 0.3, "metallic": 0.9 })");
	CHECK(Get(A).Roughness == 0.1f);  // Unsaved values stay
	CHECK(Assets::GetChangedMaterials() == Names{ Brick });
	Assets::RevertMaterials(Brick);
	CHECK(Get(A).Roughness == 0.3f);  // The new file, not the old one
	CHECK(Get(A).Metallic == 0.9f);
	Write(Brick, R"({ "roughness": 0.4 })");
	CHECK(Get(A).Roughness == 0.4f);
	CHECK(Assets::GetChangedMaterials().empty());
}

TEST_CASE_FIXTURE(MaterialFixture, "Applying a value to a prefab keeps the unsaved values of its materials")
{
	Get(Copy).Roughness = 0.2f;
	Registry.emplace<PointLight>(Copy);
	REQUIRE(ApplyValue(TestScene, Copy, Copy, "PointLight"));
	CHECK(Get(Copy).Roughness == 0.2f);
	CHECK(Assets::GetChangedMaterials() == Names{ Lamp });
	REQUIRE(Assets::SaveMaterials(Lamp));
	CHECK(Read(Lamp).find("PointLight") != std::string::npos);
	CHECK(Assets::GetChangedMaterials().empty());
}

TEST_CASE_FIXTURE(MaterialFixture, "A changed material without users stays until it is saved")
{
	Get(A).Roughness = 0.1f;
	Document.Compare();
	Registry.destroy(A);
	Registry.destroy(B);
	Assets::RemoveUnused();
	Document.Compare();
	CHECK(Document.GetChangedMaterials() == Names{ Brick });
	REQUIRE(Document.Save("assets/a.scene"));
	CHECK(Read(Brick).find("0.1") != std::string::npos);
}

TEST_CASE_FIXTURE(MaterialFixture, "The copy for a crash contains changed materials")
{
	const fs::path file = Folder / "user" / "recovery" / "test.json";
	Recovery recovery(file);
	Get(A).Roughness = 0.1f;
	Get(Copy).Roughness = 0.2f;
	Document.Compare();
	recovery.Update(0.0, Document);
	Get(A).Metallic = 0.6f;  // The text of the scene is the same as before
	Document.Compare();
	recovery.Update(100.0, Document);

	// The editor after the crash
	Registry.clear();
	Assets::Clear();
	Recovery next(file);
	REQUIRE(next.Find());
	Assets::ReadChangedMaterials(next.GetMaterialText());
	Runtime.RestoreScene(next.GetText(), next.GetPath());
	REQUIRE(Runtime.LoadWantedScene());
	CHECK(Assets::GetChangedMaterials() == Names{ Brick, Lamp });
	CHECK(Assets::GetMaterial(Brick)->Roughness == 0.1f);
	CHECK(Assets::GetMaterial(Brick)->Metallic == 0.6f);
	CHECK(Get(FindByName("Lamp")).Roughness == 0.2f);
	Assets::ReadChangedMaterials("");  // From a copy without materials
	Assets::ReadChangedMaterials("[ 1 ]");
}

// =============================================================================
// Chapter 72g: Materials without an entity
// =============================================================================

TEST_CASE_FIXTURE(MaterialFixture, "A chosen material needs no entity in the scene")
{
	std::ofstream(Folder / "assets/wood.material") << R"({ "roughness": 0.25 })";
	const std::string wood = "assets/wood.material";
	CHECK(FindMaterialUsers(TestScene, { wood }).empty());
	const std::vector<std::string> both{ wood, Brick };
	CHECK(FindMaterialUsers(TestScene, both).size() == 2);  // A and B

	ChosenMaterials chosen;
	CHECK(chosen.IsEmpty());
	chosen.Set({ wood, Brick });
	REQUIRE(chosen.GetEntities().size() == 2);
	SetValue(chosen.GetScene().GetRegistry(), chosen.GetEntities(), Place("Roughness"), 0.5f);
	CHECK(Assets::GetMaterial(wood)->Roughness == 0.5f);
	CHECK(Get(A).Roughness == 0.5f);
	CHECK(FindMaterialUsers(TestScene, both).size() == 2);  // Not those that nobody sees

	Document.Compare();
	CHECK(Document.IsChanged());
	REQUIRE(Document.Save("assets/a.scene"));
	CHECK(Read(wood).find("0.5") != std::string::npos);
}

TEST_CASE_FIXTURE(MaterialFixture, "Chosen materials follow their files")
{
	ChosenMaterials chosen;
	chosen.Set({ Brick });
	const NewNames names{ { Brick, "assets/stone.material" } };
	fs::rename(Folder / Brick, Folder / "assets/stone.material");
	Assets::Rename([&](const std::string& id) { return GetNewName(id, names); });
	chosen.Rename(names);
	chosen.Update();
	REQUIRE(chosen.GetIDs() == Names{ "assets/stone.material" });
	const auto shown = chosen.GetScene().GetRegistry().get<MeshRenderer>(chosen.GetEntities().front()).Surface;
	CHECK(shown == Assets::GetMaterial("assets/stone.material"));
	CHECK(shown->Roughness == 0.75f);

	fs::remove(Folder / "assets/stone.material");
	chosen.Update();
	CHECK(chosen.IsEmpty());
}

TEST_CASE_FIXTURE(MaterialFixture, "A material of the scene becomes a file for all its users")
{
	const entt::entity other = Add("Other", Registry.get<MeshRenderer>(Own).Surface);
	REQUIRE(SaveMaterialAs(TestScene, { Own }, Owner(), Link(), "assets/mine.material"));
	CHECK(&Get(Own) == &Get(other));
	CHECK(Get(Own).Name == "mine");
	CHECK(DescribeMaterials(TestScene, { other }, Owner(), Link()).Files == Names{ "assets/mine.material" });
	CHECK(Assets::GetMaterial("assets/mine.material").get() == &Get(Own));
}

TEST_CASE_FIXTURE(MaterialFixture, "A material of another file stays there, and its copy becomes a file")
{
	const auto old = Registry.get<MeshRenderer>(A).Surface;
	REQUIRE(SaveMaterialAs(TestScene, { A, Own }, Owner(), Link(), "assets/new.material"));
	CHECK(&Get(A) != old.get());
	CHECK(&Get(B) == old.get());
	CHECK(old->Name == "brick");
	CHECK(Get(Own).Name == "Mine");  // It had another one
	CHECK(Get(A).Roughness == 0.75f);
	CHECK(DescribeMaterials(TestScene, { A }, Owner(), Link()).Files == Names{ "assets/new.material" });
}

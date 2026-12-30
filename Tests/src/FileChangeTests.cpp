// Tests/src/FileChangeTests.cpp
// Chapter 72d: Changing Files — other names in the text of files, who uses what, moving files, and the open scene.

#include <doctest.h>

#include <Core/AssetUsers.h>
#include <Core/FileChanges.h>
#include <Core/History.h>
#include <Core/SceneDocument.h>
#include <Core/Trash.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Core/SceneRuntime.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;
using namespace Editor;

using Names = std::set<std::string>;
using List = std::vector<std::string>;

struct FileChangeFixture
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheFileChangeTests";
	FileChangeFixture()
	{
		fs::remove_all(Folder);
		for (const char* folder : { "assets/walls", "assets/models/textures", "resources/shaders", "src", "build" })
			fs::create_directories(Folder / folder);
		Write("Game.vizproject", R"({ "name": "VizPsyche Tests", "assets": "assets", "startScene": "assets/a.scene" })");
		Write("paths.json", R"({ "engine": "resources", "project": "Game.vizproject" })");
		REQUIRE(Paths::Init(Folder / "paths.json").empty());
		Write("assets/walls/brick.png", "");
		Write("assets/walls/brick.material", R"({ "baseColorTexture": "assets/walls/brick.png", "note": "of assets/walls/brick.png" })");
		Write("assets/house.prefab", R"({ "Entities": [ { "Surface": "assets/walls/brick.material" }, { "Shape": "assets/models/door.gltf#mesh/0" } ] })");
		Write("assets/a.scene", R"({ "Entities": [ { "Prefab": "assets/house.prefab" }, { "Surface": "assets/walls/gone.material" } ] })");
		Write("assets/models/door.gltf", R"({ "images": [ { "uri": "textures/my%20wood.png" } ], "buffers": [ { "uri": "data:abc" }, { "uri": "door.bin" } ] })");
		Write("assets/models/door.bin", "");
		Write("assets/models/textures/my wood.png", "");
		Write("src/Game.cpp", "// \" one\nLoad(\"assets/walls/brick.material\");\n");
		Write("build/CMakeCache.txt", "");
		Write("build/Copy.cpp", "\"assets/house.prefab\"");
	}
	~FileChangeFixture() { fs::remove_all(Folder); }

	void Write(const std::string& path, const std::string& text) const { std::ofstream(Folder / path, std::ios::binary) << text; }
	std::string Read(const std::string& path) const
	{
		std::ifstream stream(Folder / path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	std::string Move(const NewNames& names) const
	{
		std::string fault;
		CarryOut(PlanChange(names, true), fault);
		return fault;
	}
};

// ----- Texts -----

TEST_CASE("A folder takes everything inside along, and a similar name stays")
{
	const NewNames names{ { "assets/wood", "assets/old/wood" }, { "assets/a.glb", "assets/b.glb" } };
	CHECK(GetNewName("assets/wood", names) == "assets/old/wood");
	CHECK(GetNewName("assets/wood/dark/oak.png", names) == "assets/old/wood/dark/oak.png");
	CHECK(GetNewName("assets/woods/oak.png", names) == "assets/woods/oak.png");
	CHECK(GetNewName("assets/a.glb#mesh/2", names) == "assets/b.glb#mesh/2");
	CHECK(GetNewName("assets/a.glb2", names) == "assets/a.glb2");
}

TEST_CASE("Only whole names in a text change, and the rest stays as it was written")
{
	const std::string text = "{\n\t\"A\":   \"assets/a.glb#mesh/2\", \"assets/a.glb\": 1.50, \"B\": \"see assets/a.glb\", \"C\": \"a \\\" b\" }";
	CHECK(ReplaceNames(text, { { "assets/a.glb", "assets/long/name.glb" } })
		== "{\n\t\"A\":   \"assets/long/name.glb#mesh/2\", \"assets/long/name.glb\": 1.50, \"B\": \"see assets/a.glb\", \"C\": \"a \\\" b\" }");
}

// The text of a .glb file, and data behind it
static std::string MakeBinary(std::string text, const std::string& data)
{
	while (text.size() % 4 != 0) text += ' ';
	const auto number = [](size_t value) { return std::string{ static_cast<char>(value % 256), static_cast<char>(value / 256), 0, 0 }; };
	return "glTF" + number(2) + number(20 + text.size() + data.size()) + number(text.size()) + "JSON" + text + data;
}

TEST_CASE_FIXTURE(FileChangeFixture, "A .glb file is read and changed like a .gltf file, and keeps its data")
{
	const std::string path = "assets/models/box.glb", data = "\"uri\": \"no name\"";
	const std::string file = MakeBinary(R"({ "images": [ { "uri": "textures/my%20wood.png" } ] })", data);
	Write(path, file);
	AssetFiles files;
	CHECK(files.GetUses(path) == std::vector<std::string>{ "assets/models/textures/my wood.png" });
	CHECK(ReplaceNamesInModel(file, path, { { path, "assets/box.glb" } }, true) == MakeBinary(R"({ "images": [ { "uri": "models/textures/my%20wood.png" } ] })", data));
	CHECK(ReplaceNamesInModel(file, path, { { "assets/models", "assets/shapes" } }, true) == file);

	// A file that is not complete does no harm
	Write(path, file.substr(0, 30));
	CHECK(files.GetUses(path).empty());
	CHECK(ReplaceNamesInModel(file.substr(0, 30), path, { { path, "assets/box.glb" } }, true) == file.substr(0, 30));
}

TEST_CASE_FIXTURE(FileChangeFixture, "A glTF file finds its files again")
{
	const std::string path = "assets/models/door.gltf", text = Read(path);
	// The model alone, one of its files, and all together
	CHECK(ReplaceNamesInModel(text, path, { { path, "assets/door.gltf" } }, true)
		== R"({ "images": [ { "uri": "models/textures/my%20wood.png" } ], "buffers": [ { "uri": "data:abc" }, { "uri": "models/door.bin" } ] })");
	CHECK(ReplaceNamesInModel(text, path, { { "assets/models/textures", "assets/walls/a b" } }, true).find(R"("../walls/a%20b/my%20wood.png")") != std::string::npos);
	CHECK(ReplaceNamesInModel(text, path, { { "assets/models", "assets/walls/models" } }, true) == text);
}

// ----- Who uses it? -----

TEST_CASE_FIXTURE(FileChangeFixture, "Everybody who names a file is found, also code and what is not saved")
{
	UserSearch search;
	const ProjectFiles files = ListProject();
	const ProjectUses uses = search.Look(files, { { "New Scene", R"({ "X": "assets/walls/brick.png" })" } });
	CHECK(uses.GetUsers("assets/walls/brick.material") == Names{ "assets/house.prefab" });
	CHECK(uses.GetUsers("assets/walls/brick.png") == Names{ "New Scene", "assets/walls/brick.material" });
	CHECK(uses.GetUsers("assets/models/door.gltf") == Names{ "assets/house.prefab" });
	CHECK(uses.GetUsers("assets/a.scene") == Names{ "Game.vizproject" });
	// Not those inside of the folder
	CHECK(uses.GetUsers("assets/walls") == Names{ "New Scene", "assets/a.scene", "assets/house.prefab" });
	CHECK(uses.GetCode("assets/walls/brick.material") == std::vector<CodeLine>{ { "src/Game.cpp", 2 } });
	CHECK(uses.GetCode("assets/house.prefab").empty());  // Only in the folder of CMake

	CHECK(FindMissing(files, uses) == List{ "assets/walls/gone.material" });
	CHECK(FindUnused(files, uses).empty());
	Write("assets/walls/old.png", "");
	CHECK(FindUnused(ListProject(), search.Look(ListProject(), {})) == List{ "assets/walls/old.png" });
}

// ----- Moving -----

TEST_CASE_FIXTURE(FileChangeFixture, "A renamed file has its new name everywhere")
{
	REQUIRE(Move({ { "assets/walls/brick.png", "assets/walls/stone.png" }, { "assets/a.scene", "assets/b.scene" } }).empty());
	CHECK(fs::exists(Folder / "assets/walls/stone.png"));
	CHECK_FALSE(fs::exists(Folder / "assets/walls/brick.png"));
	CHECK(Read("assets/walls/brick.material") == R"({ "baseColorTexture": "assets/walls/stone.png", "note": "of assets/walls/brick.png" })");
	CHECK(Read("Game.vizproject") == R"({ "name": "VizPsyche Tests", "assets": "assets", "startScene": "assets/b.scene" })");
	CHECK(Paths::GetStartScene() == "assets/b.scene");
}

TEST_CASE_FIXTURE(FileChangeFixture, "A folder moves with everything inside, also if its files name each other")
{
	const FileChange change = PlanChange({ { "assets/walls", "assets/models/walls" } }, true);
	List users;
	for (const FileChange::Text& text : change.Texts) users.push_back(text.User);
	CHECK(users == List{ "assets/a.scene", "assets/house.prefab", "assets/walls/brick.material" });
	std::string fault;
	REQUIRE(CarryOut(change, fault));
	CHECK(fault.empty());
	CHECK(Read("assets/models/walls/brick.material").find("\"assets/models/walls/brick.png\"") != std::string::npos);
	CHECK(Read("assets/house.prefab").find("\"assets/models/walls/brick.material\"") != std::string::npos);
	CHECK(FindMissing(ListProject(), UserSearch().Look(ListProject(), {})) == List{ "assets/models/walls/gone.material" });
}

TEST_CASE_FIXTURE(FileChangeFixture, "A .glb file finds a texture that has moved")
{
	Write("assets/models/box.glb", MakeBinary(R"({ "images": [ { "uri": "textures/my%20wood.png" } ] })", "data"));
	Write("assets/models/alone.glb", MakeBinary("{}", "data"));
	REQUIRE(Move({ { "assets/models/textures/my wood.png", "assets/walls/wood.png" } }).empty());
	CHECK(Read("assets/models/box.glb") == MakeBinary(R"({ "images": [ { "uri": "../walls/wood.png" } ] })", "data"));
	CHECK(Read("assets/models/alone.glb") == MakeBinary("{}", "data"));
}

TEST_CASE_FIXTURE(FileChangeFixture, "What is not possible changes nothing")
{
	CHECK_FALSE(Move({ { "assets/walls", "assets/walls/inside" } }).empty());
	CHECK_FALSE(Move({ { "assets/house.prefab", "assets/a.scene" } }).empty());
	CHECK_FALSE(Move({ { "assets/house.prefab", "assets/nowhere/house.prefab" } }).empty());
	CHECK_FALSE(Move({ { "assets/none.prefab", "assets/some.prefab" } }).empty());
	CHECK_FALSE(Move({ { "assets/house.prefab", "assets/x.y" }, { "assets/a.scene", "assets/x.y" } }).empty());
	CHECK(fs::exists(Folder / "assets/house.prefab"));
	CHECK(Read("assets/a.scene").find("assets/house.prefab") != std::string::npos);
}

TEST_CASE_FIXTURE(FileChangeFixture, "Another file takes the place of one, but not if it would contain itself")
{
	Write("assets/walls/stone.png", "");
	std::string fault;
	REQUIRE(CarryOut(PlanChange({ { "assets/walls/brick.png", "assets/walls/stone.png" } }, false), fault));
	CHECK(fs::exists(Folder / "assets/walls/brick.png"));
	CHECK(Read("assets/walls/brick.material").find("\"assets/walls/stone.png\"") != std::string::npos);

	// The house is in the street, and the street is in the town
	Write("assets/street.prefab", R"({ "Prefab": "assets/house.prefab" })");
	Write("assets/town.prefab", R"({ "Prefab": "assets/street.prefab" })");
	CHECK_FALSE(PlanChange({ { "assets/house.prefab", "assets/town.prefab" } }, false).Fault.empty());
}

TEST_CASE_FIXTURE(FileChangeFixture, "Names of files")
{
	CHECK(CheckFileName("brick.v2 (old) größe").empty());
	for (const char* name : { "", "a/b", "a\\b", "a:b", ".hidden", "end ", "con", "Com1.old" })
		CHECK_FALSE(CheckFileName(name).empty());
	CHECK(FindFreeName("assets/new.scene") == "assets/new.scene");
	CHECK(FindFreeName("assets/a.scene") == "assets/a_2.scene");
	CHECK(FindFreeName("assets/walls") == "assets/walls_2");
}

#ifndef _WIN32  // There, the test would put files into the real trash
TEST_CASE_FIXTURE(FileChangeFixture, "The trash remembers where a file was")
{
	const char* old = std::getenv("XDG_DATA_HOME");
	const std::string before = old ? old : "";
	setenv("XDG_DATA_HOME", (Folder / "data").c_str(), 1);
	CHECK(MoveToTrash(Folder / "assets/models/textures/my wood.png"));
	Write("assets/models/textures/my wood.png", "");
	CHECK(MoveToTrash(Folder / "assets/models/textures/my wood.png"));
	CHECK(MoveToTrash(Folder / "assets/walls"));
	CHECK(MoveToTrash(Folder / "assets/walls"));  // Nothing is there any more, and that is what we want
	if (old) setenv("XDG_DATA_HOME", before.c_str(), 1);
	else unsetenv("XDG_DATA_HOME");

	CHECK_FALSE(fs::exists(Folder / "assets/walls"));
	CHECK(fs::exists(Folder / "data/Trash/files/my wood.2.png"));
	CHECK(fs::exists(Folder / "data/Trash/files/walls/brick.material"));
	CHECK(Read("data/Trash/info/my wood.png.trashinfo").find("assets/models/textures/my%20wood.png\nDeletionDate=20") != std::string::npos);
}
#endif

// ----- The open scene -----

struct OpenSceneFixture : FileChangeFixture
{
	SceneRuntime Runtime;
	entt::registry& Registry = Runtime.GetScene().GetRegistry();
	SceneDocument Document{ Runtime };
	Selection Selected;
	Editor::History History{ Runtime };

	OpenSceneFixture()
	{
		Write("assets/walls/brick.material", R"({ "roughness": 0.75 })");
		Write("assets/walls/stone.material", R"({ "roughness": 0.25 })");
		const entt::entity wall = Runtime.GetScene().Create("Wall");
		Registry.emplace<Transform>(wall);
		Registry.emplace<MeshRenderer>(wall).Surface = Assets::GetMaterial("assets/walls/brick.material");
		REQUIRE(SaveAsPrefab(Runtime.GetScene(), wall, "assets/wall.prefab"));
		REQUIRE(Document.Save("assets/a.scene"));
		History.Clear(Document.GetText());
	}
	~OpenSceneFixture()
	{
		Registry.clear();
		Assets::Clear();
	}

	entt::entity Get(const std::string& name)
	{
		for (const auto [entity, each] : Registry.view<Name>().each())
			if (each.Value == name) return entity;
		FAIL("No entity " << name);
		return entt::null;
	}
	Material& GetSurface(const std::string& name) { return *Registry.get<MeshRenderer>(Get(name)).Surface; }

	void Do()
	{
		UpdatePrefabs(Runtime.GetScene());
		Document.Compare();
		REQUIRE(History.Look(Document.GetText(), Selected, true));
	}
	void Load()
	{
		REQUIRE(Runtime.LoadWantedScene());
		Document.Compare();
		History.OnSceneRestored(Document.GetText(), Selected);
		Assets::RemoveUnused();
	}
	// What SceneFiles does
	void Rename(const NewNames& names, const std::string& path)
	{
		const std::string materials = Assets::WriteChangedMaterials();
		REQUIRE(Move(names).empty());
		Assets::Rename([&](const std::string& id) { return GetNewName(id, names); });
		Assets::ReadChangedMaterials(ReplaceNames(materials, names));
		Document.Rename(names, path);
		History.Rename(names, path);
		Load();
	}
};

TEST_CASE_FIXTURE(OpenSceneFixture, "Unsaved work and all steps survive new names")
{
	const entt::entity box = Runtime.GetScene().Create("Box");
	Registry.emplace<MeshRenderer>(box).Surface = Assets::GetMaterial("assets/walls/brick.material");
	Do();
	Registry.get<MeshRenderer>(Get("Box")).Surface = Assets::GetMaterial("assets/walls/stone.material");
	Do();
	GetSurface("Wall").Roughness = 0.9f;
	Do();
	History.GoTo(2);
	Load();
	GetSurface("Box").Roughness = 0.4f;  // This one is not saved, and "Wall" has a step forward
	Do();
	REQUIRE(History.GetSteps().size() == 3);

	Rename({ { "assets/walls", "assets/a much longer name" }, { "assets/a.scene", "assets/b.scene" }, { "assets/wall.prefab", "assets/w.prefab" } }, "assets/b.scene");
	CHECK(Document.GetPath() == "assets/b.scene");
	CHECK(Document.IsSceneChanged());
	CHECK(Document.GetChangedMaterials() == List{ "assets/a much longer name/stone.material" });
	CHECK(GetPrefabPath(Runtime.GetScene(), Get("Wall")) == "assets/w.prefab");
	CHECK(GetSurface("Box").Roughness == doctest::Approx(0.4f));
	CHECK(GetSurface("Wall").Roughness == doctest::Approx(0.75f));
	CHECK_FALSE(Document.HasFileChanged());

	// One step after the other: the value, the other material, and the box
	History.GoTo(2);
	Load();
	CHECK(GetSurface("Box").Roughness == doctest::Approx(0.25f));
	CHECK(Document.GetChangedMaterials().empty());
	History.GoTo(1);
	Load();
	CHECK(Assets::FindID(Registry.get<MeshRenderer>(Get("Box")).Surface) == "assets/a much longer name/brick.material");
	History.GoTo(0);
	Load();
	CHECK_FALSE(Document.IsChanged());
	CHECK(Assets::GetBrokenFiles().empty());
	History.GoTo(3);
	Load();
	CHECK(GetSurface("Box").Roughness == doctest::Approx(0.4f));
}

TEST_CASE_FIXTURE(OpenSceneFixture, "The scene without its file is not saved any more")
{
	REQUIRE_FALSE(Document.IsChanged());
	Document.Rename({}, "");
	History.Rename({}, "");
	Load();
	CHECK(Document.GetPath().empty());
	CHECK(Document.IsSceneChanged());
	CHECK(Get("Wall") != entt::null);
}

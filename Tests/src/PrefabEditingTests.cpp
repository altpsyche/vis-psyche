// Tests/src/PrefabEditingTests.cpp
// Chapter 60b: Editing Prefabs — copies follow their file in place, changes go back into it, and prefabs contain others.
// Meshes need OpenGL, so the prefabs here have none.

#include <doctest.h>

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Core/SceneFile.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace VizEngine;

struct PrefabEditPointer { entt::entity Target = entt::null; };
struct PrefabEditSpin { float Speed = 1.0f; float Angle = 0.0f; };
struct PrefabEditHover { float Height = 1.0f; float Offset = 0.0f; };  // The offset is in the position already

// The same as in the Sandbox: without the component, the object is back at its own height
static void OnPrefabEditHoverRemoved(entt::registry& registry, entt::entity entity)
{
	if (auto* transform = registry.try_get<Transform>(entity))
		transform->Position.y -= registry.get<PrefabEditHover>(entity).Offset;
}

// The files are written by hand, so that each test shows what is in them:
//   lamp  a Pivot (Spin 2), b Bulb (y 1, light, points to the shade), c Shade (y 2)
//   desk  a Desk, b Left (a lamp with Spin 5), c Drawer (points to the bulb of Left), d Right (a lamp in the drawer)
struct PrefabEditFixture
{
	static constexpr entt::entity Nobody = entt::null;
	using Entities = std::vector<entt::entity>;

	fs::path Folder = fs::temp_directory_path() / "VizPsychePrefabEditingTests";
	fs::path SceneFile = Folder / "test.scene";
	std::string Lamp = (Folder / "lamp.prefab").generic_string();
	std::string Desk = (Folder / "desk.prefab").generic_string();
	std::string Table = (Folder / "table.prefab").generic_string();
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();

	const std::string Light = R"("PointLight": { "Range": 4 })";
	const std::string ToShade = R"("PrefabEditPointer": { "Target": "00000000-0000-4000-8000-00000000000c" })";
	const std::string LampRoot = Entity("a", "", "Pivot", 0, R"("PrefabEditSpin": { "Speed": 2 })");
	const std::string LampBulb = Entity("b", "a", "Bulb", 1, Light + ", " + ToShade);
	const std::string LampShade = Entity("c", "a", "Shade", 2);

	PrefabEditFixture()
	{
		static const bool s_Once = []
		{
			ComponentRegistry::Register<PrefabEditPointer>("PrefabEditPointer").Field("Target", &PrefabEditPointer::Target);
			ComponentRegistry::Register<PrefabEditSpin>("PrefabEditSpin")
				.Field("Speed", &PrefabEditSpin::Speed).Hidden("Angle", &PrefabEditSpin::Angle);
			ComponentRegistry::Register<PrefabEditHover>("PrefabEditHover")
				.Field("Height", &PrefabEditHover::Height).Hidden("Offset", &PrefabEditHover::Offset);
			return true;
		}();
		(void)s_Once;
		Registry.on_destroy<PrefabEditHover>().connect<&OnPrefabEditHoverRemoved>();
		fs::remove_all(Folder);
		fs::create_directories(Folder);
		Write(Lamp, { LampRoot, LampBulb, LampShade });
	}
	~PrefabEditFixture()
	{
		TestScene.Clear();
		Assets::Clear();
		fs::remove_all(Folder);
	}

	// ----- Files -----

	static UUID ID(const std::string& digit) { return *UUID::FromText("00000000-0000-4000-8000-00000000000" + digit); }

	static std::string Head(const std::string& id, const std::string& parent)
	{
		return "{ \"ID\": \"" + ID(id).ToText() + "\", " + (parent.empty() ? "" : "\"Parent\": \"" + ID(parent).ToText() + "\", ");
	}
	static std::string Entity(const std::string& id, const std::string& parent, const std::string& name, int y, const std::string& more = "")
	{
		return Head(id, parent) + "\"Components\": { \"Name\": { \"Value\": \"" + name + "\" }, \"Transform\": { \"Position\": [0, "
			+ std::to_string(y) + ", 0] }" + (more.empty() ? "" : ", " + more) + " } }";
	}
	static std::string Link(const std::string& id, const std::string& parent, const std::string& path, const std::string& components = "")
	{
		return Head(id, parent) + "\"Prefab\": \"" + path + "\", \"Components\": { " + components + " } }";
	}
	static void Write(const std::string& path, const std::vector<std::string>& entities)
	{
		std::ofstream stream(path);
		stream << "{ \"Version\": 2, \"Entities\": [\n";
		for (size_t i = 0; i < entities.size(); i++)
			stream << (i ? ",\n" : "") << entities[i];
		stream << "\n] }";
	}
	void WriteDesk(const std::string& speedOfLeft = "5")
	{
		Write(Desk, { Entity("a", "", "Desk", 0),
			Link("b", "a", Lamp, R"("Name": { "Value": "Left" }, "Transform": { "Position": [0, 1, 0] }, "PrefabEditSpin": { "Speed": )" + speedOfLeft + " }"),
			Entity("c", "a", "Drawer", 2, R"("PrefabEditPointer": { "Target": ")" + UUID::Combine(ID("b"), ID("b")).ToText() + "\" }"),
			Link("d", "c", Lamp, R"("Name": { "Value": "Right" })") });
	}
	static std::string Read(const fs::path& file)
	{
		std::ifstream stream(file);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}
	static bool Has(const fs::path& file, const std::string& text) { return Read(file).find(text) != std::string::npos; }

	// Somebody saves the file in a text editor
	void Change(const std::string& path, const std::vector<std::string>& entities)
	{
		Write(path, entities);
		Assets::LoadPrefab(path);
		REQUIRE(Assets::GetBrokenFiles().empty());
		UpdatePrefabs(TestScene);
	}
	void Reload()
	{
		Assets::ReloadChanged();
		Assets::ReloadChanged();  // The second call sees that nobody writes any more
		UpdatePrefabs(TestScene);
	}
	void SaveAndLoad()
	{
		REQUIRE(SaveScene(SceneFile, TestScene));
		REQUIRE(LoadScene(SceneFile, TestScene));
	}

	// ----- Scene -----

	entt::entity Add(const std::string& name, entt::entity parent = entt::null)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity);
		REQUIRE(TestScene.SetParent(entity, parent, false));
		return entity;
	}
	entt::entity AddCopy(const std::string& path, const std::string& name)
	{
		const entt::entity copy = AddPrefab(TestScene, path);
		REQUIRE(copy != Nobody);
		Registry.get<Name>(copy).Value = name;
		return copy;
	}
	entt::entity Find(const std::string& name)
	{
		for (auto [entity, other] : Registry.view<Name>().each())
			if (other.Value == name) return entity;
		return entt::null;
	}
	size_t Count(const std::string& name)
	{
		size_t count = 0;
		for (auto [entity, other] : Registry.view<Name>().each())
			count += other.Value == name;
		return count;
	}

	// The entity that has this ID in the file, or in the file of a copy that is in the file
	entt::entity Part(entt::entity copy, const std::string& id)
	{
		return TestScene.Find(UUID::Combine(TestScene.GetID(copy), ID(id)));
	}
	entt::entity Part(entt::entity copy, const std::string& nested, const std::string& id)
	{
		return TestScene.Find(UUID::Combine(TestScene.GetID(copy), UUID::Combine(ID(nested), ID(id))));
	}

	// "Bulb()Shade()": everything below the entity
	std::string Below(entt::entity entity)
	{
		std::string text;
		for (entt::entity child : TestScene.GetChildren(entity))
			text += Registry.get<Name>(child).Value + "(" + Below(child) + ")";
		return text;
	}

	float& Height(entt::entity entity) { return Registry.get<Transform>(entity).Position.y; }
	float& Speed(entt::entity entity) { return Registry.get<PrefabEditSpin>(entity).Speed; }
	float& Range(entt::entity entity) { return Registry.get<PointLight>(entity).Range; }
	entt::entity& Target(entt::entity entity) { return Registry.get<PrefabEditPointer>(entity).Target; }

	glm::vec3 WorldPlace(entt::entity entity)
	{
		TestScene.UpdateWorldTransforms();
		return Registry.get<WorldTransform>(entity).GetPosition();
	}
	static bool Near(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 1e-4f; }
};

// =============================================================================
// Copies follow the file
// =============================================================================

TEST_CASE_FIXTURE(PrefabEditFixture, "An update changes the entities that exist")
{
	const entt::entity first = AddCopy(Lamp, "First"), second = AddCopy(Lamp, "Second");
	const entt::entity bulb = Part(first, "b"), other = Part(second, "b");
	REQUIRE(bulb != Nobody);
	const entt::entity watcher = Add("Watcher");
	Registry.emplace<PrefabEditPointer>(watcher, bulb);
	Registry.get<Transform>(first).Position = glm::vec3(3.0f, 4.0f, 5.0f);
	Registry.get<PrefabEditSpin>(first).Angle = 0.5f;
	Speed(second) = 9.0f;
	TestScene.SetEnabled(second, false);
	const size_t count = Registry.view<Identity>().size();

	const std::string light = R"("PointLight": { "Range": 7 }, )";
	Change(Lamp, { Entity("a", "", "Pivot", 0, R"("PrefabEditSpin": { "Speed": 3 })"),
		Entity("b", "a", "Lightbulb", 6, light + ToShade), LampShade });

	REQUIRE(Registry.valid(bulb));
	CHECK(Part(first, "b") == bulb);
	CHECK(Part(second, "b") == other);
	CHECK(Target(watcher) == bulb);
	CHECK(Target(bulb) == Part(first, "c"));
	CHECK(Target(other) == Part(second, "c"));
	CHECK(Registry.view<Identity>().size() == count);
	CHECK(TestScene.GetPrefabRoot(bulb) == first);
	CHECK(Registry.get<Name>(bulb).Value == "Lightbulb");
	CHECK(Height(bulb) == 6.0f);
	CHECK(Range(bulb) == 7.0f);
	CHECK(Range(other) == 7.0f);

	CHECK(Speed(first) == 3.0f);
	CHECK(Speed(second) == 9.0f);  // Its own
	CHECK(Registry.get<PrefabEditSpin>(first).Angle == 0.5f);
	CHECK(Registry.get<Name>(first).Value == "First");
	CHECK(Registry.get<Transform>(first).Position == glm::vec3(3.0f, 4.0f, 5.0f));
	CHECK(TestScene.IsEnabled(first));
	CHECK_FALSE(TestScene.IsEnabled(second));

	// Still its own after a second change, and after loading
	Change(Lamp, { LampRoot, LampBulb, LampShade });
	CHECK(Speed(first) == 2.0f);
	CHECK(Speed(second) == 9.0f);
	SaveAndLoad();
	CHECK(Speed(Find("First")) == 2.0f);
	CHECK(Speed(Find("Second")) == 9.0f);
	CHECK(Target(Find("Watcher")) == Part(Find("First"), "b"));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Without a change of the file, an update does nothing")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Height(Part(copy, "b")) = 8.0f;
	UpdatePrefabs(TestScene);
	CHECK(Height(Part(copy, "b")) == 8.0f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "What the new file does not say has its default again")
{
	const std::string disabled = Light + R"(, "Disabled": {})";
	Write(Lamp, { LampRoot, Entity("b", "a", "Bulb", 1, disabled) });
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity bulb = Part(copy, "b");
	CHECK_FALSE(TestScene.IsEnabled(bulb));

	Change(Lamp, { LampRoot, Entity("b", "a", "Bulb", 1, R"("PointLight": {})") });
	CHECK(Range(bulb) == PointLight().Range);
	CHECK(TestScene.IsEnabled(bulb));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Parts can be added, removed, moved and sorted in the file")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity bulb = Part(copy, "b"), shade = Part(copy, "c");
	const entt::entity cup = Add("Cup", copy);  // Entities of the scene come after the parts
	Height(cup) = 7.0f;
	CHECK(Below(copy) == "Bulb()Shade()Cup()");

	// The bulb goes below the shade, and there is a new part
	const std::string cord = Entity("d", "a", "Cord", 4);
	Change(Lamp, { LampRoot, LampShade, Entity("b", "c", "Bulb", 1), cord });
	CHECK(Below(copy) == "Shade(Bulb())Cord()Cup()");
	CHECK(Height(bulb) == 1.0f);  // Relative to the new parent, as the file says
	CHECK(TestScene.GetPrefabRoot(Part(copy, "d")) == copy);
	const entt::entity newPart = Part(copy, "d");

	// Another order
	Change(Lamp, { LampRoot, cord, LampShade, LampBulb });
	CHECK(Below(copy) == "Cord()Shade()Bulb()Cup()");

	// Parent and child change places
	Change(Lamp, { LampRoot, LampShade, Entity("b", "c", "Bulb", 1), cord });
	Change(Lamp, { LampRoot, LampBulb, Entity("c", "b", "Shade", 2), cord });
	CHECK(Below(copy) == "Bulb(Shade())Cord()Cup()");
	CHECK(Part(copy, "b") == bulb);
	CHECK(Part(copy, "c") == shade);
	CHECK(Part(copy, "d") == newPart);

	// The parent goes, and its child stays
	Change(Lamp, { LampRoot, Entity("c", "a", "Shade", 2) });
	CHECK(Below(copy) == "Shade()Cup()");
	CHECK(Part(copy, "c") == shade);
	CHECK_FALSE(Registry.valid(bulb));
	CHECK_FALSE(Registry.valid(newPart));
	CHECK(Height(cup) == 7.0f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Entities of the scene and the camera survive a part that is gone")
{
	Write(Lamp, { LampRoot, LampBulb, Entity("c", "b", "Shade", 2) });
	const entt::entity copy = AddCopy(Lamp, "Copy");
	auto& place = Registry.get<Transform>(copy);
	place.Position = glm::vec3(5.0f, 1.0f, -2.0f);
	place.Rotation = glm::vec3(0.0f, 0.7f, 0.0f);
	place.Scale = glm::vec3(2.0f);
	const entt::entity cup = Add("Cup", Part(copy, "b"));
	const entt::entity spoon = Add("Spoon", cup);
	const entt::entity camera = Add("Camera", Part(copy, "c"));  // Deeper
	Registry.get<Transform>(cup).Position = glm::vec3(1.0f, 0.0f, 3.0f);
	Registry.get<Transform>(spoon).Position.x = 0.5f;
	Registry.get<Transform>(camera).Position.z = 4.0f;
	Registry.emplace<CameraLens>(camera);
	TestScene.SetActiveCamera(camera);
	const glm::vec3 placeOfCup = WorldPlace(cup), placeOfSpoon = WorldPlace(spoon), placeOfCamera = WorldPlace(camera);

	Change(Lamp, { LampRoot });
	REQUIRE(Registry.valid(cup));
	REQUIRE(Registry.valid(spoon));
	REQUIRE(Registry.valid(camera));
	CHECK(TestScene.GetActiveCamera() == camera);
	CHECK(TestScene.GetParent(cup) == copy);
	CHECK(TestScene.GetParent(camera) == copy);
	CHECK(TestScene.GetParent(spoon) == cup);
	CHECK(Near(WorldPlace(cup), placeOfCup));
	CHECK(Near(WorldPlace(spoon), placeOfSpoon));
	CHECK(Near(WorldPlace(camera), placeOfCamera));
	CHECK(TestScene.GetPrefabRoot(cup) == Nobody);

	SaveAndLoad();
	CHECK(TestScene.GetActiveCamera() == Find("Camera"));
	CHECK(TestScene.GetParent(Find("Cup")) == Find("Copy"));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "A component that moves its entity goes away at a part")
{
	const std::string hover = R"("PrefabEditHover": { "Height": 1 })";
	Write(Lamp, { LampRoot, Entity("b", "a", "Bulb", 1, hover), Entity("c", "a", "Shade", 2, hover) });
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity bulb = Part(copy, "b"), shade = Part(copy, "c");
	for (entt::entity part : { bulb, shade })
	{
		Height(part) += 0.5f;
		Registry.get<PrefabEditHover>(part).Offset = 0.5f;
	}

	// It stays at the shade, with the offset and the place (Chapter 69c)
	Change(Lamp, { LampRoot, Entity("b", "a", "Bulb", 6), Entity("c", "a", "Shade", 2, hover) });
	CHECK_FALSE(Registry.all_of<PrefabEditHover>(bulb));
	CHECK(Height(bulb) == 6.0f);
	CHECK(Registry.get<PrefabEditHover>(shade).Offset == 0.5f);
	CHECK(Height(shade) == 2.5f);

	// The whole part goes
	Change(Lamp, { LampRoot, Entity("b", "a", "Bulb", 6) });
	CHECK_FALSE(Registry.valid(shade));
	CHECK(Height(bulb) == 6.0f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "A component that moves its entity goes away at the root")
{
	Write(Lamp, { Entity("a", "", "Pivot", 0, R"("PrefabEditHover": { "Height": 1 })"), LampBulb });
	const entt::entity copy = AddCopy(Lamp, "Copy"), other = AddCopy(Lamp, "Other");
	Registry.get<PrefabEditHover>(other).Height = 8.0f;  // An own value does not keep the component
	for (entt::entity root : { copy, other })
	{
		Height(root) = 3.5f;
		Registry.get<PrefabEditHover>(root).Offset = 0.5f;
	}

	// As long as it stays, so does what is going on
	Change(Lamp, { Entity("a", "", "Pivot", 0, R"("PrefabEditHover": { "Height": 2 })"), LampBulb });
	CHECK(Height(copy) == 3.5f);
	CHECK(Registry.get<PrefabEditHover>(copy).Height == 2.0f);
	CHECK(Registry.get<PrefabEditHover>(copy).Offset == 0.5f);
	CHECK(Registry.get<PrefabEditHover>(other).Height == 8.0f);

	Change(Lamp, { Entity("a", "", "Pivot", 0), LampBulb });
	for (entt::entity root : { copy, other })
	{
		CHECK_FALSE(Registry.all_of<PrefabEditHover>(root));
		CHECK(Height(root) == 3.0f);
	}
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Added and removed components of the root stay as they are")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Registry.remove<PrefabEditSpin>(copy);
	Registry.emplace<PrefabEditHover>(copy, 6.0f, 0.5f);
	Height(copy) = 3.5f;

	Change(Lamp, { Entity("a", "", "Pivot", 0, R"("PrefabEditSpin": { "Speed": 3 })"), LampShade });
	CHECK_FALSE(Registry.all_of<PrefabEditSpin>(copy));
	REQUIRE(Registry.all_of<PrefabEditHover>(copy));
	CHECK(Registry.get<PrefabEditHover>(copy).Height == 6.0f);
	CHECK(Registry.get<PrefabEditHover>(copy).Offset == 0.5f);
	CHECK(Height(copy) == 3.5f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "An update leaves alone what is never in a file")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity bulb = Part(copy, "b");
	Registry.emplace<Transient>(bulb);
	Registry.emplace<Instances>(bulb).Count = 3;
	const entt::entity generated = Add("Generated", bulb);
	Registry.emplace<Transient>(generated);

	Change(Lamp, { LampRoot, Entity("b", "a", "Bulb", 5), LampShade });
	REQUIRE(Registry.valid(bulb));
	CHECK(Height(bulb) == 5.0f);
	CHECK_FALSE(Registry.all_of<PointLight>(bulb));
	CHECK(Registry.all_of<Transient>(bulb));
	REQUIRE(Registry.all_of<Instances>(bulb));
	CHECK(Registry.get<Instances>(bulb).Count == 3);
	REQUIRE(Registry.valid(generated));
	CHECK(TestScene.GetParent(generated) == bulb);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Unknown components follow the file")
{
	auto write = [&](const std::string& door)
	{
		return std::vector<std::string>{ Entity("a", "", "Pivot", 0, door), Entity("b", "a", "Bulb", 1, door) };
	};
	Write(Lamp, write(R"("Door": { "Speed": 1 }, "Window": {})"));
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity bulb = Part(copy, "b");

	Change(Lamp, write(R"("Door": { "Width": 2 })"));
	for (entt::entity entity : { copy, bulb })
	{
		const auto& texts = Registry.get<UnknownComponents>(entity).Texts;
		CHECK(texts.size() == 1);
		CHECK(texts.at("Door") == "{\"Width\":2}");
	}

	Change(Lamp, write(""));
	for (entt::entity entity : { copy, bulb })
	{
		const auto* unknown = Registry.try_get<UnknownComponents>(entity);
		CHECK((!unknown || unknown->Texts.empty()));
	}
}

// =============================================================================
// Apply, Revert, Add to Prefab
// =============================================================================

TEST_CASE_FIXTURE(PrefabEditFixture, "Apply writes the parts, and all copies follow")
{
	const entt::entity copy = AddCopy(Lamp, "Mine"), other = AddCopy(Lamp, "Other");
	const entt::entity bulb = Part(copy, "b"), otherBulb = Part(other, "b");
	Range(bulb) = 8.0f;
	Target(bulb) = copy;
	Registry.emplace<PrefabEditPointer>(Part(copy, "c"), bulb);  // Between two parts
	Registry.emplace<PrefabEditHover>(bulb, 1.0f, 0.5f);
	Height(bulb) = 1.5f;
	Height(copy) = 6.0f;
	Speed(copy) = 9.0f;
	Range(otherBulb) = 99.0f;  // Not applied, so it belongs to this copy (Chapter 69c)

	REQUIRE(ApplyToPrefab(TestScene, copy));
	UpdatePrefabs(TestScene);
	CHECK(Part(copy, "b") == bulb);
	CHECK(Part(other, "b") == otherBulb);
	CHECK(Range(bulb) == 8.0f);
	CHECK(Range(otherBulb) == 99.0f);
	CHECK(Target(otherBulb) == other);
	CHECK(Target(bulb) == copy);
	CHECK(Target(Part(other, "c")) == otherBulb);
	CHECK(Target(Part(copy, "c")) == bulb);
	CHECK(Height(otherBulb) == 1.5f);
	CHECK(Registry.get<PrefabEditHover>(otherBulb).Offset == 0.5f);  // Fits the height

	// Nothing of the root
	CHECK(Speed(copy) == 9.0f);
	CHECK(Speed(other) == 2.0f);
	CHECK(Height(copy) == 6.0f);
	const entt::entity fresh = AddPrefab(TestScene, Lamp);
	CHECK(Registry.get<Name>(fresh).Value == "Pivot");
	CHECK(Speed(fresh) == 2.0f);
	CHECK(GetOwnValues(TestScene, copy) == std::vector<std::string>{ "PrefabEditSpin.Speed" });

	// The same from the file
	SaveAndLoad();
	CHECK(Range(Part(Find("Other"), "b")) == 99.0f);
	CHECK(Target(Part(Find("Other"), "b")) == Find("Other"));
	CHECK(Speed(Find("Mine")) == 9.0f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Apply writes the root only on request, and never its place")
{
	Write(Lamp, { Head("a", "") + R"("Components": { "Name": { "Value": "Pivot" }, "Transform": { "Scale": [2, 2, 2] }, "PrefabEditSpin": { "Speed": 2 } } })", LampBulb });
	const entt::entity copy = AddCopy(Lamp, "Mine"), other = AddCopy(Lamp, "Other"), own = AddCopy(Lamp, "Own");
	Registry.get<Transform>(copy).Position = glm::vec3(3.0f, 3.5f, 0.0f);
	Registry.get<Transform>(copy).Scale = glm::vec3(7.0f);
	Registry.get<PrefabEditSpin>(copy) = { 9.0f, 0.7f };
	Registry.emplace<PrefabEditHover>(copy, 4.0f, 0.5f);
	Registry.emplace<PointLight>(copy);
	TestScene.SetEnabled(copy, false);
	Speed(own) = 5.0f;

	REQUIRE(ApplyToPrefab(TestScene, copy));
	UpdatePrefabs(TestScene);
	CHECK_FALSE(Registry.all_of<PointLight>(other));
	CHECK(Registry.all_of<PointLight>(copy));

	REQUIRE(ApplyToPrefab(TestScene, copy, true));
	UpdatePrefabs(TestScene);
	const entt::entity fresh = AddPrefab(TestScene, Lamp);
	for (entt::entity each : { other, fresh })
	{
		CHECK(Speed(each) == 9.0f);
		CHECK(Registry.get<PrefabEditSpin>(each).Angle == 0.0f);
		CHECK(Registry.all_of<PointLight>(each));
		REQUIRE(Registry.all_of<PrefabEditHover>(each));
		CHECK(Registry.get<PrefabEditHover>(each).Height == 4.0f);
		CHECK(Registry.get<PrefabEditHover>(each).Offset == 0.0f);
		CHECK(Registry.get<Transform>(each).Position == glm::vec3(0.0f));
		CHECK(Registry.get<Transform>(each).Scale == glm::vec3(2.0f));
		CHECK(TestScene.IsEnabled(each));
	}
	CHECK(Registry.get<Name>(fresh).Value == "Pivot");
	CHECK(Speed(own) == 5.0f);

	// The copy itself did not change
	CHECK(GetOwnValues(TestScene, copy).empty());
	CHECK(Registry.get<PrefabEditSpin>(copy).Angle == 0.7f);
	CHECK(Registry.get<PrefabEditHover>(copy).Offset == 0.5f);
	CHECK(Registry.get<Transform>(copy).Position == glm::vec3(3.0f, 3.5f, 0.0f));
	CHECK(Registry.get<Transform>(copy).Scale == glm::vec3(7.0f));
	CHECK_FALSE(TestScene.IsEnabled(copy));

	// A component can also go
	Registry.remove<PrefabEditSpin>(copy);
	REQUIRE(ApplyToPrefab(TestScene, copy, true));
	UpdatePrefabs(TestScene);
	CHECK_FALSE(Registry.all_of<PrefabEditSpin>(copy));
	CHECK_FALSE(Registry.all_of<PrefabEditSpin>(other));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "A reference of the root to something outside belongs to this copy")
{
	const entt::entity copy = AddCopy(Lamp, "Copy"), other = AddCopy(Lamp, "Other");
	Registry.emplace<PrefabEditPointer>(copy, Add("Watcher"));
	REQUIRE(ApplyToPrefab(TestScene, copy, true));
	UpdatePrefabs(TestScene);
	CHECK(Target(copy) == Find("Watcher"));
	CHECK((!Registry.all_of<PrefabEditPointer>(other) || Target(other) == Nobody));
	SaveAndLoad();
	CHECK(Target(Find("Copy")) == Find("Watcher"));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Apply after parts were moved and removed in the program")
{
	Write(Lamp, { LampRoot, LampBulb, LampShade, Entity("d", "a", "Cord", 3) });
	const entt::entity copy = AddCopy(Lamp, "Copy"), other = AddCopy(Lamp, "Other");
	const entt::entity otherShade = Part(other, "c");
	REQUIRE(TestScene.SetParent(Part(copy, "c"), Part(copy, "b"), false));
	TestScene.Remove(Part(copy, "d"));
	REQUIRE(ApplyToPrefab(TestScene, copy));
	UpdatePrefabs(TestScene);
	CHECK(Below(copy) == "Bulb(Shade())");
	CHECK(Below(other) == "Bulb(Shade())");
	CHECK(Part(other, "c") == otherShade);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Apply leaves out entities of the scene")
{
	const entt::entity copy = AddCopy(Lamp, "Copy"), other = AddCopy(Lamp, "Other");
	const entt::entity cup = Add("Cup", Part(copy, "b"));
	Registry.emplace<Transient>(Add("Generated", Part(copy, "b")));
	Target(Part(copy, "b")) = cup;  // Lost: another copy has no such cup
	Range(Part(copy, "b")) = 8.0f;
	REQUIRE(ApplyToPrefab(TestScene, copy));
	UpdatePrefabs(TestScene);
	CHECK_FALSE(Has(Lamp, "Cup"));
	CHECK_FALSE(Has(Lamp, "Generated"));
	CHECK(TestScene.GetParent(cup) == Part(copy, "b"));
	CHECK(TestScene.GetPrefabRoot(cup) == Nobody);
	CHECK(Below(other) == "Bulb()Shade()");
	CHECK(Range(Part(other, "b")) == 8.0f);
	CHECK(Target(Part(other, "b")) == Nobody);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "After Apply, all copies share the materials again")
{
	const entt::entity branch = Add("Branch");
	const entt::entity child = Add("Child", branch);
	Registry.emplace<MeshRenderer>(branch).Surface->Roughness = 0.2f;
	Registry.emplace<MeshRenderer>(child).Surface->Roughness = 0.3f;
	REQUIRE(SaveAsPrefab(TestScene, branch, Table));
	const entt::entity other = AddCopy(Table, "Other");
	const entt::entity otherChild = TestScene.GetChildren(other).at(0);

	auto unique = std::make_shared<Material>();  // As "Make unique" does
	unique->Roughness = 0.9f;
	Registry.get<MeshRenderer>(child).Surface = unique;
	REQUIRE(ApplyToPrefab(TestScene, branch));
	UpdatePrefabs(TestScene);

	const auto& root = Registry.get<MeshRenderer>(branch).Surface;
	const auto& surface = Registry.get<MeshRenderer>(child).Surface;
	CHECK(surface->Roughness == 0.9f);
	CHECK(surface == Registry.get<MeshRenderer>(otherChild).Surface);
	CHECK(root->Roughness == 0.2f);
	CHECK(root == Registry.get<MeshRenderer>(other).Surface);
	CHECK(IsPrefabMaterial(TestScene, child, surface));
	CHECK(IsPrefabMaterial(TestScene, branch, root));
	CHECK(GetOwnValues(TestScene, branch).empty());
	CHECK(GetOwnValues(TestScene, other).empty());
	REQUIRE(SaveScene(SceneFile, TestScene));
	CHECK_FALSE(Has(SceneFile, "\"Material\""));

	// An own one at the root goes into the file on request
	auto own = std::make_shared<Material>();
	own->Roughness = 0.7f;
	Registry.get<MeshRenderer>(branch).Surface = own;
	CHECK(GetOwnValues(TestScene, branch) == std::vector<std::string>{ "MeshRenderer.Material" });
	REQUIRE(ApplyToPrefab(TestScene, branch, true));
	UpdatePrefabs(TestScene);
	CHECK(Registry.get<MeshRenderer>(other).Surface->Roughness == 0.7f);
	CHECK(Registry.get<MeshRenderer>(other).Surface == Registry.get<MeshRenderer>(branch).Surface);
	CHECK(GetOwnValues(TestScene, branch).empty());
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Apply needs the root of a copy")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const std::string before = Read(Lamp);
	CHECK_FALSE(ApplyToPrefab(TestScene, Part(copy, "b")));
	CHECK_FALSE(ApplyToPrefab(TestScene, Add("Cup")));
	CHECK_FALSE(ApplyToPrefab(TestScene, entt::null));
	CHECK(Read(Lamp) == before);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Add to Prefab takes an entity into the file")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	AddCopy(Lamp, "Other");
	const entt::entity cup = Add("Cup", Part(copy, "b"));
	const entt::entity spoon = Add("Spoon", cup);
	Height(cup) = 3.0f;
	Registry.emplace<PrefabEditPointer>(spoon, cup);
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), spoon);

	REQUIRE(AddToPrefab(TestScene, cup));  // Writes the file (Chapter 69d)
	CHECK(TestScene.GetPrefabRoot(cup) == copy);
	CHECK(TestScene.GetPrefabRoot(spoon) == copy);
	CHECK(Height(cup) == 3.0f);
	UpdatePrefabs(TestScene);
	CHECK(Registry.valid(cup));
	CHECK(Target(Find("Watcher")) == spoon);

	for (int i = 0; i < 2; i++)
	{
		CHECK(Below(Find("Copy")) == "Bulb(Cup(Spoon()))Shade()");
		CHECK(Below(Find("Other")) == "Bulb(Cup(Spoon()))Shade()");
		CHECK(Count("Cup") == 2);  // Once in each copy
		SaveAndLoad();
		CHECK_FALSE(Has(SceneFile, "Cup"));
		const entt::entity mine = Target(Find("Watcher"));
		REQUIRE(mine != Nobody);
		CHECK(TestScene.GetPrefabRoot(mine) == Find("Copy"));
		CHECK(Target(mine) == TestScene.GetParent(mine));
	}
}

TEST_CASE_FIXTURE(PrefabEditFixture, "What Add to Prefab refuses")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity cup = Add("Cup", Part(copy, "b"));
	const entt::entity spoon = Add("Spoon", cup);
	CHECK_FALSE(AddToPrefab(TestScene, spoon));            // Not directly below
	CHECK_FALSE(AddToPrefab(TestScene, Add("Loose")));
	CHECK_FALSE(AddToPrefab(TestScene, Part(copy, "b")));  // Is a part already
	CHECK_FALSE(AddToPrefab(TestScene, copy));
	CHECK_FALSE(AddToPrefab(TestScene, entt::null));

	for (entt::entity camera : { cup, spoon })
	{
		TestScene.SetActiveCamera(camera);
		CHECK_FALSE(AddToPrefab(TestScene, cup));
		CHECK(TestScene.GetPrefabRoot(cup) == Nobody);
		CHECK(TestScene.GetPrefabRoot(spoon) == Nobody);
	}
	TestScene.SetActiveCamera(entt::null);
	CHECK(AddToPrefab(TestScene, cup));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Add to Prefab writes only the new part")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Registry.get<Name>(Part(copy, "c")).Value = "My Shade";
	Registry.get<PrefabEditSpin>(copy).Speed = 9.0f;
	Add("Cup", Part(copy, "b"));
	SaveAndLoad();  // An entity of the scene until then
	CHECK(Has(SceneFile, "Cup"));

	REQUIRE(AddToPrefab(TestScene, Find("Cup")));
	CHECK(Has(Lamp, "Cup"));
	CHECK_FALSE(Has(Lamp, "My Shade"));
	SaveAndLoad();
	CHECK_FALSE(Has(SceneFile, "Cup"));
	CHECK(Below(Find("Copy")) == "Bulb(Cup())My Shade()");
	CHECK(Speed(Find("Copy")) == 9.0f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Add to Prefab writes the file that you choose")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	AddCopy(Lamp, "Lamp");
	const entt::entity cup = Add("Cup", Part(desk, "b", "b"));  // At the bulb of the left lamp
	CHECK_FALSE(AddToPrefab(TestScene, cup, Find("Lamp")));     // Not around it
	const std::string lamp = Read(Lamp);
	SUBCASE("The lamp")
	{
		REQUIRE(AddToPrefab(TestScene, cup, Part(desk, "b")));
		CHECK(Count("Cup") == 3);  // Left, right and alone
		CHECK_FALSE(Has(Desk, "Cup"));
	}
	SUBCASE("The desk")
	{
		REQUIRE(AddToPrefab(TestScene, cup, desk));
		CHECK(Count("Cup") == 1);
		CHECK(Read(Lamp) == lamp);
		CHECK(Has(Desk, "Cup"));
	}
	CHECK(TestScene.GetParent(cup) == Part(desk, "b", "b"));
	SaveAndLoad();
	CHECK_FALSE(Has(SceneFile, "Cup"));
	CHECK(Below(Part(Find("Desk"), "b")) == "Bulb(Cup())Shade()");
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Revert brings back the file, but not the place")
{
	const entt::entity copy = AddCopy(Lamp, "Mine"), other = AddCopy(Lamp, "Other");
	const entt::entity bulb = Part(copy, "b");
	CHECK(GetOwnValues(TestScene, copy).empty());  // The name is not one

	Registry.get<PrefabEditSpin>(copy) = { 9.0f, 0.7f };
	CHECK(GetOwnValues(TestScene, copy) == std::vector<std::string>{ "PrefabEditSpin.Speed" });
	Registry.get<Transform>(copy).Position = glm::vec3(1.0f, 3.5f, 0.0f);
	Registry.emplace<PrefabEditHover>(copy, 1.0f, 0.5f);
	CHECK(GetOwnValues(TestScene, copy).size() > 1);
	TestScene.SetEnabled(copy, false);
	Range(bulb) = 8.0f;
	Registry.emplace<CameraLens>(bulb);
	TestScene.Remove(Part(copy, "c"));
	const entt::entity cup = Add("Cup", bulb);
	Range(Part(other, "b")) = 6.0f;

	RevertPrefab(TestScene, copy);
	CHECK(GetOwnValues(TestScene, copy).empty());
	CHECK(Speed(copy) == 2.0f);
	CHECK(Registry.get<PrefabEditSpin>(copy).Angle == 0.7f);
	CHECK(Registry.get<Name>(copy).Value == "Mine");
	CHECK_FALSE(TestScene.IsEnabled(copy));
	CHECK_FALSE(Registry.all_of<PrefabEditHover>(copy));
	CHECK(Registry.get<Transform>(copy).Position == glm::vec3(1.0f, 3.0f, 0.0f));  // The offset goes with its component

	CHECK(Part(copy, "b") == bulb);
	CHECK(Range(bulb) == 4.0f);
	CHECK_FALSE(Registry.all_of<CameraLens>(bulb));
	CHECK(Below(copy) == "Bulb(Cup())Shade()");
	CHECK(Target(bulb) == Part(copy, "c"));
	CHECK(TestScene.GetParent(cup) == bulb);
	CHECK(Range(Part(other, "b")) == 6.0f);  // Only this copy

	// A component that was removed comes back
	Registry.remove<PrefabEditSpin>(copy);
	CHECK_FALSE(GetOwnValues(TestScene, copy).empty());
	RevertPrefab(TestScene, copy);
	REQUIRE(Registry.all_of<PrefabEditSpin>(copy));
	CHECK(Speed(copy) == 2.0f);
}

// =============================================================================
// Prefabs in prefabs
// =============================================================================

TEST_CASE_FIXTURE(PrefabEditFixture, "A file with copies in it")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "First"), other = AddCopy(Desk, "Second");
	const entt::entity cup = Add("Cup", Part(desk, "b", "b"));
	for (entt::entity each : { desk, other })
	{
		CHECK(Speed(Part(each, "b")) == 5.0f);  // From the outer file
		CHECK(Height(Part(each, "b")) == 1.0f);
		CHECK(Speed(Part(each, "d")) == 2.0f);
		CHECK(Target(Part(each, "c")) == Part(each, "b", "b"));      // Into a nested copy
		CHECK(Target(Part(each, "b", "b")) == Part(each, "b", "c"));  // Inside of it
		CHECK(Target(Part(each, "d", "b")) == Part(each, "d", "c"));
	}
	CHECK(Below(other) == "Left(Bulb()Shade())Drawer(Right(Bulb()Shade()))");

	const entt::entity left = Part(desk, "b"), right = Part(desk, "d");
	CHECK(GetPrefabCopies(TestScene, desk) == Entities{ desk });
	CHECK(GetPrefabCopies(TestScene, Part(desk, "c")) == Entities{ desk });
	CHECK(GetPrefabCopies(TestScene, left) == Entities{ left, desk });
	CHECK(GetPrefabCopies(TestScene, Part(desk, "b", "b")) == Entities{ left, desk });
	CHECK(GetPrefabCopies(TestScene, Part(desk, "d", "c")) == Entities{ right, desk });
	CHECK(GetPrefabCopies(TestScene, cup).empty());
	CHECK(GetPrefabPath(TestScene, Part(desk, "b", "b")) == GetPrefabPath(TestScene, AddCopy(Lamp, "Lamp")));

	// Parts stay in their copy, through all levels
	CHECK_FALSE(TestScene.SetParent(left, entt::null));
	CHECK_FALSE(TestScene.SetParent(left, other));
	CHECK_FALSE(TestScene.SetParent(Part(desk, "b", "b"), desk));
	CHECK(TestScene.SetParent(left, Part(desk, "c"), false));
	CHECK(TestScene.SetParent(left, desk, false));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Save a branch that contains copies")
{
	const entt::entity desk = Add("Desk");
	const entt::entity left = AddCopy(Lamp, "Left"), right = AddCopy(Lamp, "Right");
	REQUIRE(TestScene.SetParent(left, desk));
	REQUIRE(TestScene.SetParent(right, desk));
	const entt::entity bulb = Part(left, "b");
	Registry.emplace<PrefabEditPointer>(desk, bulb);
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), bulb);
	Speed(left) = 5.0f;
	Height(left) = 3.0f;
	TestScene.SetEnabled(right, false);
	const UUID leftInFile = TestScene.GetID(left);
	const std::string lamp = Read(Lamp);

	CHECK_FALSE(SaveAsPrefab(TestScene, left, Table));  // Its first entity would be a link
	REQUIRE(SaveAsPrefab(TestScene, desk, Desk));
	CHECK(Read(Lamp) == lamp);
	CHECK(Has(Desk, "\"Prefab\""));
	CHECK_FALSE(Has(Desk, "Bulb"));
	CHECK(GetPrefabCopies(TestScene, bulb) == Entities{ left, desk });
	const UUID leftID = UUID::Combine(TestScene.GetID(desk), leftInFile);
	const UUID bulbID = UUID::Combine(TestScene.GetID(desk), UUID::Combine(leftInFile, ID("b")));
	CHECK(TestScene.Find(leftID) == left);
	CHECK(TestScene.Find(bulbID) == bulb);

	const entt::entity second = AddCopy(Desk, "Second");
	const Entities lamps = TestScene.GetChildren(second);
	REQUIRE(lamps.size() == 2);
	CHECK(Registry.get<Name>(lamps[0]).Value == "Left");
	CHECK(Speed(lamps[0]) == 5.0f);
	CHECK(Height(lamps[0]) == 3.0f);
	CHECK(TestScene.IsEnabled(lamps[0]));
	CHECK(Speed(lamps[1]) == 2.0f);
	CHECK_FALSE(TestScene.IsEnabled(lamps[1]));
	CHECK(Target(second) == TestScene.GetChildren(lamps[0]).at(0));

	for (int i = 0; i < 2; i++)
	{
		SaveAndLoad();
		CHECK(TestScene.Find(leftID) == TestScene.GetChildren(Find("Desk")).at(0));
		const entt::entity target = Target(Find("Watcher"));
		REQUIRE(target != Nobody);
		CHECK(TestScene.GetID(target) == bulbID);
		CHECK(Target(Find("Desk")) == target);
		CHECK(Speed(TestScene.Find(leftID)) == 5.0f);
	}
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Materials of a nested copy stay in the inner file")
{
	const entt::entity lamp = Add("Lamp");
	Registry.emplace<MeshRenderer>(Add("Globe", lamp)).Surface->Name = "Glass";
	REQUIRE(SaveAsPrefab(TestScene, lamp, Table));
	const entt::entity room = Add("Room");
	const entt::entity inside = AddCopy(Table, "Inside");
	REQUIRE(TestScene.SetParent(inside, room));
	REQUIRE(SaveAsPrefab(TestScene, room, Desk));
	CHECK_FALSE(Has(Desk, "Glass"));

	auto surface = [&](entt::entity copy) { return Registry.get<MeshRenderer>(TestScene.GetChildren(copy).at(0)).Surface; };
	const entt::entity second = TestScene.GetChildren(AddCopy(Desk, "Second")).at(0);
	CHECK(surface(inside) == surface(lamp));
	CHECK(surface(second) == surface(lamp));

	surface(lamp)->Roughness = 0.9f;
	REQUIRE(ApplyToPrefab(TestScene, lamp));
	UpdatePrefabs(TestScene);
	CHECK(surface(lamp)->Roughness == 0.9f);
	CHECK(surface(inside) == surface(lamp));
	CHECK(surface(second) == surface(lamp));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "A change of the inner file reaches the outer copies")
{
	WriteDesk();
	const entt::entity lamp = AddCopy(Lamp, "Lamp"), desk = AddCopy(Desk, "Desk"), other = AddCopy(Desk, "Other");
	const entt::entity left = Part(desk, "b"), bulb = Part(desk, "b", "b"), shade = Part(desk, "d", "c");
	const entt::entity cup = Add("Cup", shade);
	Registry.get<Transform>(desk).Position.x = 5.0f;
	const glm::vec3 place = WorldPlace(cup);
	const std::string outerFile = Read(Desk);

	Change(Lamp, { Entity("a", "", "Pivot", 0, R"("PrefabEditSpin": { "Speed": 3 })"),
		Entity("b", "a", "Bulb", 1, R"("PointLight": { "Range": 7 })"), Entity("d", "b", "Cord", 1) });
	CHECK(Read(Desk) == outerFile);
	CHECK(Speed(lamp) == 3.0f);
	CHECK(Part(desk, "b") == left);
	CHECK(Part(desk, "b", "b") == bulb);
	for (entt::entity each : { desk, other })
	{
		CHECK(Speed(Part(each, "b")) == 5.0f);
		CHECK(Height(Part(each, "b")) == 1.0f);
		CHECK(Speed(Part(each, "d")) == 3.0f);
		CHECK(Range(Part(each, "b", "b")) == 7.0f);
		CHECK(Part(each, "b", "d") != Nobody);
		CHECK(Part(each, "d", "d") != Nobody);
		CHECK(Part(each, "b", "c") == Nobody);
		CHECK(Target(Part(each, "c")) == Part(each, "b", "b"));
	}
	CHECK_FALSE(Registry.valid(shade));
	REQUIRE(Registry.valid(cup));
	CHECK(Near(WorldPlace(cup), place));
	CHECK(Below(other) == "Left(Bulb(Cord()))Drawer(Right(Bulb(Cord())))");
}

TEST_CASE_FIXTURE(PrefabEditFixture, "A nested copy can come, go and change its values in the outer file")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	const entt::entity left = Part(desk, "b");
	WriteDesk("6");
	Assets::LoadPrefab(Desk);
	UpdatePrefabs(TestScene);
	CHECK(Part(desk, "b") == left);
	CHECK(Speed(left) == 6.0f);

	const entt::entity cup = Add("Cup", Part(desk, "d", "b"));
	Change(Desk, { Entity("a", "", "Desk", 0), Entity("c", "a", "Drawer", 2), Link("e", "c", Lamp, R"("Name": { "Value": "New" })") });
	CHECK_FALSE(Registry.valid(left));
	CHECK(Below(desk) == "Drawer(New(Bulb()Shade()))Cup()");
	CHECK(TestScene.GetParent(cup) == desk);
	CHECK(GetPrefabCopies(TestScene, Part(desk, "e", "b")) == Entities{ Part(desk, "e"), desk });
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Apply at each level writes one file")
{
	WriteDesk();
	const entt::entity lamp = AddCopy(Lamp, "Lamp"), desk = AddCopy(Desk, "Desk"), other = AddCopy(Desk, "Other");
	const std::string inner = Read(Lamp);

	// The outer file has the values of the nested roots, and of what is below them (Chapter 69c)
	Speed(Part(desk, "d")) = 7.0f;
	Height(Part(desk, "d")) = 6.0f;
	Registry.get<Name>(Part(desk, "d")).Value = "Reading";
	Range(Part(desk, "d", "b")) = 8.0f;
	Target(Part(desk, "c")) = Part(desk, "d", "b");
	REQUIRE(ApplyToPrefab(TestScene, desk));
	UpdatePrefabs(TestScene);
	CHECK(Read(Lamp) == inner);
	CHECK(Speed(lamp) == 2.0f);
	for (entt::entity each : { desk, other })
	{
		CHECK(Speed(Part(each, "b")) == 5.0f);
		CHECK(Speed(Part(each, "d")) == 7.0f);
		CHECK(Height(Part(each, "d")) == 6.0f);
		CHECK(Registry.get<Name>(Part(each, "d")).Value == "Reading");
		CHECK(Range(Part(each, "d", "b")) == 8.0f);
		CHECK(Target(Part(each, "c")) == Part(each, "d", "b"));
	}

	// The inner one
	const std::string outer = Read(Desk);
	const entt::entity bulb = Part(desk, "b", "b");
	Range(bulb) = 9.0f;
	REQUIRE(ApplyToPrefab(TestScene, Part(desk, "b")));
	UpdatePrefabs(TestScene);
	CHECK(Read(Desk) == outer);
	CHECK(Part(desk, "b", "b") == bulb);
	CHECK(Range(Part(lamp, "b")) == 9.0f);
	CHECK(Range(Part(other, "b", "b")) == 9.0f);
	CHECK(Range(Part(other, "d", "b")) == 8.0f);  // The outer file says so
	CHECK(Target(bulb) == Part(desk, "b", "c"));
	CHECK(Target(Part(lamp, "b")) == Part(lamp, "c"));  // The file has the IDs of the inner file
	CHECK(Speed(lamp) == 2.0f);

	REQUIRE(ApplyToPrefab(TestScene, Part(desk, "b"), true));
	UpdatePrefabs(TestScene);
	CHECK(Speed(lamp) == 5.0f);
	CHECK(Speed(Part(other, "b")) == 5.0f);
	CHECK(Speed(Part(other, "d")) == 7.0f);
	CHECK(Height(lamp) == 0.0f);
	CHECK(Registry.get<Name>(Part(other, "b")).Value == "Left");
	CHECK(Registry.get<Name>(AddPrefab(TestScene, Lamp)).Value == "Pivot");

	SaveAndLoad();
	CHECK(Target(Part(Find("Other"), "c")) == Part(Find("Other"), "d", "b"));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Add a copy to a prefab")
{
	Write(Table, { Entity("a", "", "Table", 0), Entity("b", "a", "Top", 1) });
	const entt::entity table = AddCopy(Table, "First"), other = AddCopy(Table, "Second");
	const entt::entity lamp = AddCopy(Lamp, "Lamp");
	Speed(lamp) = 5.0f;
	REQUIRE(TestScene.SetParent(lamp, Part(table, "b")));
	const entt::entity bulb = Part(lamp, "b");
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), bulb);

	REQUIRE(AddToPrefab(TestScene, lamp));
	CHECK(GetPrefabCopies(TestScene, bulb) == Entities{ lamp, table });
	CHECK_FALSE(Has(Table, "Bulb"));
	CHECK(Below(other) == "Top(Lamp(Bulb()Shade()))");
	CHECK(Target(Find("Watcher")) == bulb);
	SaveAndLoad();
	CHECK(Count("Lamp") == 2);
	const entt::entity target = Target(Find("Watcher"));
	REQUIRE(target != Nobody);
	CHECK(GetPrefabCopies(TestScene, target).back() == Find("First"));
	CHECK(Speed(TestScene.GetParent(target)) == 5.0f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Add an entity to a nested copy")
{
	WriteDesk();
	const entt::entity lamp = AddCopy(Lamp, "Lamp"), desk = AddCopy(Desk, "Desk");
	const entt::entity left = Part(desk, "b");
	const entt::entity cup = Add("Cup", Part(desk, "b", "b"));
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), cup);
	REQUIRE(AddToPrefab(TestScene, cup));
	CHECK(GetPrefabCopies(TestScene, cup) == Entities{ left, desk });
	CHECK(Registry.valid(cup));
	CHECK(Below(lamp) == "Bulb(Cup())Shade()");
	CHECK(Count("Cup") == 3);  // The lamp and the two of the desk
	SaveAndLoad();
	CHECK(Count("Cup") == 3);
	const entt::entity target = Target(Find("Watcher"));
	REQUIRE(target != Nobody);
	CHECK(GetPrefabCopies(TestScene, target) == Entities{ Part(Find("Desk"), "b"), Find("Desk") });
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Duplicate at each level")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");

	const entt::entity whole = TestScene.Duplicate(desk);
	Registry.get<Name>(whole).Value = "Whole";
	REQUIRE(Part(whole, "b", "b") != Nobody);
	CHECK(GetPrefabCopies(TestScene, Part(whole, "b", "b")) == Entities{ Part(whole, "b"), whole });
	CHECK(Target(Part(whole, "c")) == Part(whole, "b", "b"));
	CHECK(Speed(Part(whole, "b")) == 5.0f);

	// A nested copy alone becomes a copy of the scene
	const entt::entity lamp = TestScene.Duplicate(Part(desk, "b"));
	Registry.get<Name>(lamp).Value = "Copied";
	CHECK(TestScene.GetParent(lamp) == desk);
	CHECK(GetPrefabCopies(TestScene, lamp) == Entities{ lamp });
	CHECK(GetPrefabCopies(TestScene, Part(lamp, "b")) == Entities{ lamp });
	CHECK(Target(Part(lamp, "b")) == Part(lamp, "c"));

	// A part that contains a copy
	const entt::entity drawer = TestScene.Duplicate(Part(desk, "c"));
	Registry.get<Name>(drawer).Value = "Open";
	const entt::entity right = TestScene.GetChildren(drawer).at(0);
	CHECK(GetPrefabCopies(TestScene, drawer).empty());
	CHECK(GetPrefabCopies(TestScene, right) == Entities{ right });
	CHECK(Part(right, "b") != Nobody);

	// A single part of a nested copy
	const entt::entity bulb = TestScene.Duplicate(Part(desk, "b", "b"));
	Registry.get<Name>(bulb).Value = "Spare";
	CHECK(GetPrefabCopies(TestScene, bulb).empty());
	CHECK(TestScene.GetParent(bulb) == Part(desk, "b"));

	const size_t count = Registry.view<Identity>().size();
	SaveAndLoad();
	CHECK(Registry.view<Identity>().size() == count);
	CHECK(Speed(Find("Copied")) == 5.0f);
	CHECK(TestScene.GetParent(Find("Copied")) == Find("Desk"));
	CHECK(TestScene.GetParent(Find("Spare")) == Part(Find("Desk"), "b"));
	CHECK(Below(Find("Open")) == "Right(Bulb()Shade())");
	CHECK(Target(Part(Find("Whole"), "c")) == Part(Find("Whole"), "b", "b"));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Unpack and Revert are for the outermost copy")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	const entt::entity left = Part(desk, "b"), drawer = Part(desk, "c"), bulb = Part(desk, "b", "b");
	const UUID leftID = TestScene.GetID(left), drawerID = TestScene.GetID(drawer);
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), bulb);
	const size_t count = Registry.view<Identity>().size();

	Range(bulb) = 8.0f;
	RevertPrefab(TestScene, left);
	CHECK(Range(bulb) == 8.0f);
	UnpackPrefab(TestScene, left);
	CHECK(GetPrefabCopies(TestScene, bulb) == Entities{ left, desk });
	RevertPrefab(TestScene, desk);
	CHECK(Range(bulb) == 4.0f);
	CHECK(Speed(left) == 5.0f);

	UnpackPrefab(TestScene, desk);
	CHECK(GetPrefabCopies(TestScene, desk).empty());
	CHECK(GetPrefabCopies(TestScene, drawer).empty());
	CHECK(GetPrefabCopies(TestScene, left) == Entities{ left });
	CHECK(GetPrefabCopies(TestScene, bulb) == Entities{ left });
	CHECK(TestScene.GetID(left) == leftID);
	CHECK(TestScene.GetID(drawer) == drawerID);

	// The nested lamp is now a link in the scene, and references into it have to survive that
	SaveAndLoad();
	CHECK(Has(SceneFile, "Drawer"));
	CHECK_FALSE(Has(SceneFile, "Bulb"));
	CHECK(Registry.view<Identity>().size() == count);
	CHECK(Speed(TestScene.Find(leftID)) == 5.0f);
	const entt::entity target = Target(Find("Watcher"));
	REQUIRE(target != Nobody);
	CHECK(TestScene.GetParent(target) == TestScene.Find(leftID));
	CHECK(Target(TestScene.Find(drawerID)) == target);

	// It still follows its file
	Change(Lamp, { LampRoot, Entity("b", "a", "Bulb", 1, R"("PointLight": { "Range": 7 })") });
	CHECK(Range(target) == 7.0f);
}

// =============================================================================
// Circles, broken and missing files
// =============================================================================

TEST_CASE_FIXTURE(PrefabEditFixture, "Nothing can be added to a prefab that contains it")
{
	WriteDesk();
	const entt::entity lamp = AddCopy(Lamp, "Lamp");
	const entt::entity same = AddCopy(Lamp, "Same"), desk = AddCopy(Desk, "Desk");
	REQUIRE(TestScene.SetParent(same, Part(lamp, "b")));
	REQUIRE(TestScene.SetParent(desk, Part(lamp, "b")));
	const entt::entity box = Add("Box", lamp);  // The desk can also be further down
	REQUIRE(TestScene.SetParent(AddCopy(Desk, "Hidden"), box));
	for (entt::entity each : { same, desk, box })
	{
		CHECK_FALSE(AddToPrefab(TestScene, each));
		CHECK(GetPrefabCopies(TestScene, each).size() == (each == box ? 0 : 1));
	}
	CHECK(ApplyToPrefab(TestScene, lamp));  // They are still entities of the scene
	CHECK_FALSE(Has(Lamp, "\"Prefab\""));
	UpdatePrefabs(TestScene);
	CHECK(TestScene.GetParent(desk) == Part(lamp, "b"));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Add to Prefab refuses a circle")
{
	Write(Table, { Entity("a", "", "Table", 0) });
	const entt::entity lamp = AddCopy(Lamp, "Lamp"), table = AddCopy(Table, "Table");
	REQUIRE(TestScene.SetParent(table, lamp));

	// Somebody puts a lamp into the file of the table
	Write(Table, { Entity("a", "", "Table", 0), Link("b", "a", Lamp) });
	Assets::LoadPrefab(Table);
	REQUIRE(Assets::GetBrokenFiles().empty());
	const std::string before = Read(Lamp);
	CHECK_FALSE(AddToPrefab(TestScene, table));  // It has just changed
	UpdatePrefabs(TestScene);
	CHECK_FALSE(AddToPrefab(TestScene, table));  // The lamp would contain itself
	CHECK(Read(Lamp) == before);
	UpdatePrefabs(TestScene);
	CHECK(Registry.view<Identity>().size() < 50);
	CHECK(Below(AddCopy(Lamp, "New")) == "Bulb()Shade()");
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Files that contain themselves")
{
	auto isRefused = [&](const std::string& path)
	{
		TestScene.Clear();
		const entt::entity copy = AddPrefab(TestScene, path);
		UpdatePrefabs(TestScene);
		CHECK(Registry.view<Identity>().size() < 50);
		return copy == Nobody;
	};

	Write(Table, { Entity("a", "", "Table", 0), Link("b", "a", Table) });
	CHECK(isRefused(Table));
	CHECK_FALSE(Assets::GetBrokenFiles().empty());

	Assets::Clear();
	Write(Table, { Entity("a", "", "Table", 0), Link("b", "a", Desk) });
	Write(Desk, { Entity("a", "", "Desk", 0), Link("b", "a", Table) });
	CHECK(isRefused(Table));
	CHECK(isRefused(Desk));
	CHECK_FALSE(Assets::GetBrokenFiles().empty());
	Reload();
	CHECK(isRefused(Table));

	// A lamp in an open scene becomes part of a circle
	TestScene.Clear();
	Assets::Clear();
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	const std::string before = Below(desk);
	Write(Lamp, { LampRoot, Link("b", "a", Desk) });
	Reload();
	CHECK_FALSE(Assets::GetBrokenFiles().empty());
	CHECK(Below(desk) == before);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "The first entity of a file cannot be a link")
{
	Write(Table, { Link("a", "", Lamp), Entity("b", "a", "Top", 1) });
	CHECK(AddPrefab(TestScene, Table) == Nobody);
	CHECK(Assets::GetBrokenFiles().size() == 1);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "A broken file changes nothing in the open scene")
{
	WriteDesk();
	const entt::entity lamp = AddCopy(Lamp, "Lamp"), desk = AddCopy(Desk, "Desk");
	const entt::entity bulb = Part(lamp, "b"), nested = Part(desk, "b", "b");
	const std::string tree = Below(desk), good = Read(Lamp);
	Speed(lamp) = 9.0f;
	Range(bulb) = 8.0f;
	Range(nested) = 8.0f;
	auto check = [&]
	{
		UpdatePrefabs(TestScene);
		CHECK(Part(lamp, "b") == bulb);
		CHECK(Part(desk, "b", "b") == nested);
		CHECK(Below(lamp) == "Bulb()Shade()");
		CHECK(Below(desk) == tree);
		CHECK(Speed(lamp) == 9.0f);
		CHECK(Range(bulb) == 8.0f);  // Not even an update with the old contents
		CHECK(Range(nested) == 8.0f);
	};

	std::ofstream(Lamp) << "broken";
	Reload();
	CHECK(Assets::GetBrokenFiles().size() == 1);
	check();
	Assets::LoadPrefab(Lamp);
	check();
	fs::remove(Lamp);
	Reload();
	check();

	std::ofstream(Lamp) << good;
	Assets::LoadPrefab(Lamp);
	UpdatePrefabs(TestScene);
	CHECK(Assets::GetBrokenFiles().empty());
	CHECK(Part(lamp, "b") == bulb);
	CHECK(Range(bulb) == 8.0f);
	CHECK(Speed(lamp) == 9.0f);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "A nested prefab is missing")
{
	WriteDesk();
	AddCopy(Desk, "Desk");
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), Part(Find("Desk"), "b", "b"));
	REQUIRE(SaveScene(SceneFile, TestScene));
	const std::string scene = Read(SceneFile), lamp = Read(Lamp);
	TestScene.Clear();
	Assets::Clear();
	fs::remove(Lamp);

	REQUIRE(LoadScene(SceneFile, TestScene));
	REQUIRE(Find("Desk") != Nobody);
	const entt::entity left = Part(Find("Desk"), "b");
	REQUIRE(left != Nobody);
	CHECK(IsPrefabMissing(TestScene, left));
	CHECK(Registry.all_of<Transform>(left));
	CHECK_FALSE(Assets::GetBrokenFiles().empty());
	UpdatePrefabs(TestScene);
	CHECK(SaveScene(SceneFile, TestScene));  // Nothing gets lost (Chapter 69d)
	CHECK_FALSE(ApplyToPrefab(TestScene, left));
	CHECK(Read(SceneFile) == scene);

	// It comes back, also for the desk that was read without it
	std::ofstream(Lamp) << lamp;
	Assets::LoadPrefab(Lamp);
	REQUIRE(LoadScene(SceneFile, TestScene));
	CHECK(Target(Find("Watcher")) == Part(Find("Desk"), "b", "b"));
	CHECK(Speed(Part(Find("Desk"), "b")) == 5.0f);
	CHECK(SaveScene(SceneFile, TestScene));
	CHECK(Read(SceneFile) == scene);
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Copies follow saved files, also after RemoveUnused")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	Assets::RemoveUnused();  // Only the desk uses the lamp

	Write(Lamp, { LampRoot, Entity("b", "a", "Bulb", 1, R"("PointLight": { "Range": 70 })") });
	Reload();
	CHECK(Range(Part(desk, "b", "b")) == 70.0f);
	CHECK(Part(desk, "d", "c") == Nobody);

	Assets::RemoveUnused();
	WriteDesk("60");
	Reload();
	CHECK(Speed(Part(desk, "b")) == 60.0f);
	CHECK(Range(Part(desk, "b", "b")) == 70.0f);

	// Apply writes the file itself, and it is still watched after that
	Range(Part(desk, "b", "b")) = 5.0f;
	REQUIRE(ApplyToPrefab(TestScene, Part(desk, "b")));
	UpdatePrefabs(TestScene);
	Assets::RemoveUnused();
	Write(Lamp, { LampRoot, Entity("b", "a", "Bulb", 1, R"("PointLight": { "Range": 700 })") });
	Reload();
	CHECK(Range(Part(desk, "d", "b")) == 700.0f);

	TestScene.Clear();
	Assets::RemoveUnused();
	CHECK(Assets::GetList().empty());
	CHECK(Assets::GetBrokenFiles().empty());
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Save, load and save give the same text with nested copies")
{
	WriteDesk();
	const entt::entity lamp = AddCopy(Lamp, "Lamp"), desk = AddCopy(Desk, "Desk"), other = AddCopy(Desk, "Other");
	Speed(lamp) = 9.0f;
	Registry.get<PrefabEditSpin>(lamp).Angle = 0.7f;
	Registry.emplace<PrefabEditPointer>(other, Part(desk, "d", "c"));
	Registry.get<Transform>(desk).Position = glm::vec3(0.1f, 2.0f, -3.3f);
	const entt::entity cup = Add("Cup", Part(desk, "b", "b"));
	Registry.emplace<CameraLens>(cup);
	TestScene.SetActiveCamera(cup);
	REQUIRE(TestScene.SetParent(lamp, Part(other, "d")));

	REQUIRE(SaveScene(SceneFile, TestScene));
	const std::string text = Read(SceneFile);
	CHECK_FALSE(Has(SceneFile, "Drawer"));
	CHECK_FALSE(Has(SceneFile, "Left"));
	for (int i = 0; i < 2; i++)
	{
		SaveAndLoad();
		CHECK(Read(SceneFile) == text);
		CHECK(TestScene.GetParent(Find("Cup")) == Part(Find("Desk"), "b", "b"));
		CHECK(TestScene.GetParent(Find("Lamp")) == Part(Find("Other"), "d"));
		CHECK(TestScene.GetActiveCamera() == Find("Cup"));
		CHECK(Target(Find("Other")) == Part(Find("Desk"), "d", "c"));
	}
	CHECK(SaveScene(SceneFile, TestScene));
	CHECK(Read(SceneFile) == text);
}

// =============================================================================
// Changes in a copy (Chapter 69c)
// =============================================================================

TEST_CASE_FIXTURE(PrefabEditFixture, "A copy without changes has no parts in the file")
{
	// An angle that comes back from the file with another last digit is no change
	Write(Lamp, { LampRoot, Head("b", "a") + R"("Components": { "Name": { "Value": "Bulb" }, "Transform": { "Rotation": [33.3, 77.7, 123.4] } } })", LampShade });
	WriteDesk();
	AddCopy(Lamp, "Lamp");
	AddCopy(Desk, "Desk");
	SaveAndLoad();
	CHECK_FALSE(Has(SceneFile, "\"Parts\""));
	CHECK(GetPartChanges(TestScene).empty());

	// The branch that has just become a prefab is such a copy too
	const entt::entity branch = Add("Branch");
	const entt::entity child = Add("Child", branch);
	Registry.get<Transform>(child).Rotation = glm::vec3(0.1f, 1.234f, 2.345f);
	REQUIRE(SaveAsPrefab(TestScene, branch, Table));
	CHECK(GetPartChanges(TestScene).empty());
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Parts keep their values in the scene file")
{
	const entt::entity copy = AddCopy(Lamp, "Copy"), other = AddCopy(Lamp, "Other");
	const entt::entity bulb = Part(copy, "b"), shade = Part(copy, "c");
	Registry.get<Name>(bulb).Value = "Red Bulb";
	Range(bulb) = 8.0f;
	Target(bulb) = other;  // Out of the copy
	TestScene.SetEnabled(shade, false);
	Registry.emplace<PrefabEditSpin>(shade, 3.0f, 0.5f);
	Registry.remove<PointLight>(Part(other, "b"));
	auto check = [&]
	{
		const entt::entity first = Find("Copy"), second = Find("Other");
		CHECK(Below(first) == "Red Bulb()Shade()");
		CHECK(Range(Part(first, "b")) == 8.0f);
		CHECK(Target(Part(first, "b")) == second);
		CHECK(Height(Part(first, "b")) == 1.0f);
		CHECK_FALSE(TestScene.IsEnabled(Part(first, "c")));
		CHECK(Speed(Part(first, "c")) == 3.0f);
		CHECK(Registry.get<PrefabEditSpin>(Part(first, "c")).Angle == 0.5f);
		CHECK_FALSE(Registry.all_of<PointLight>(Part(second, "b")));
		CHECK(Target(Part(second, "b")) == Part(second, "c"));
	};
	SaveAndLoad();
	check();

	// The file changes, and only the rest follows
	Change(Lamp, { LampRoot, Entity("b", "a", "Bulb", 6, Light + ", " + ToShade), Entity("c", "a", "Lampshade", 7) });
	CHECK(Height(Part(Find("Copy"), "b")) == 6.0f);
	CHECK(Range(Part(Find("Copy"), "b")) == 8.0f);
	CHECK(Below(Find("Copy")) == "Red Bulb()Lampshade()");
	CHECK_FALSE(TestScene.IsEnabled(Part(Find("Copy"), "c")));
	CHECK_FALSE(Registry.all_of<PointLight>(Part(Find("Other"), "b")));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Parts that are gone stay gone")
{
	Write(Lamp, { LampRoot, LampBulb, LampShade, Entity("d", "c", "Screw", 1) });
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity pointer = Add("Pointer");
	Registry.emplace<PrefabEditPointer>(pointer, Part(copy, "c"));
	TestScene.Remove(Part(copy, "c"));
	CHECK(Below(copy) == "Bulb()");
	SaveAndLoad();
	CHECK(Below(Find("Copy")) == "Bulb()");
	CHECK(Target(Part(Find("Copy"), "b")) == Nobody);
	CHECK(Target(Find("Pointer")) == Nobody);

	// Also what is new below it. Another copy has everything
	Change(Lamp, { LampRoot, Entity("b", "a", "Bulb", 6), LampShade, Entity("d", "c", "Screw", 1), Entity("e", "c", "Nut", 1) });
	CHECK(Below(Find("Copy")) == "Bulb()");
	CHECK(Below(AddPrefab(TestScene, Lamp)) == "Bulb()Shade(Screw()Nut())");
	const auto changes = GetPartChanges(TestScene);
	REQUIRE(changes.contains(TestScene.GetID(Find("Copy"))));
	CHECK(changes.at(TestScene.GetID(Find("Copy"))).Gone.size() == 1);  // With everything below it (Chapter 70b)

	RevertPrefab(TestScene, Find("Copy"));
	CHECK(Below(Find("Copy")) == "Bulb()Shade(Screw()Nut())");
	CHECK(GetPartChanges(TestScene).empty());
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Changes inside of a nested copy")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	Range(Part(desk, "b", "b")) = 8.0f;
	Speed(Part(desk, "b")) = 6.0f;
	TestScene.Remove(Part(desk, "d", "c"));
	SaveAndLoad();
	const entt::entity loaded = Find("Desk");
	CHECK(Range(Part(loaded, "b", "b")) == 8.0f);
	CHECK(Speed(Part(loaded, "b")) == 6.0f);
	CHECK(Part(loaded, "d", "c") == Nobody);
	CHECK(Range(Part(loaded, "d", "b")) == 4.0f);

	// Into the outer file. Then they are no changes any more, and a new desk has them
	const std::string inner = Read(Lamp);
	REQUIRE(ApplyToPrefab(TestScene, loaded));
	UpdatePrefabs(TestScene);
	CHECK(Read(Lamp) == inner);
	CHECK(GetPartChanges(TestScene).empty());
	const entt::entity fresh = AddPrefab(TestScene, Desk);
	CHECK(Range(Part(fresh, "b", "b")) == 8.0f);
	CHECK(Speed(Part(fresh, "b")) == 6.0f);
	CHECK(Part(fresh, "d", "c") == Nobody);
	SaveAndLoad();
	CHECK_FALSE(Has(SceneFile, "\"Parts\""));

	// A lamp that leaves the desk takes them along
	const std::vector<entt::entity> alone = ReadBranches(WriteBranches(TestScene, { Part(Find("Desk"), "b") }), "test", TestScene);
	REQUIRE(alone.size() == 1);
	CHECK(GetPrefabPath(TestScene, alone[0]) == Assets::CleanID(Lamp));
	CHECK(Range(Part(alone[0], "b")) == 8.0f);
	CHECK(Target(Part(alone[0], "b")) == Part(alone[0], "c"));
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Materials of a nested copy are no changes")
{
	// Both files have a material without a file, and both have the number 0
	for (const std::string& path : { Lamp, Table })
	{
		const entt::entity branch = Add("Branch");
		Registry.emplace<MeshRenderer>(Add("Child", branch)).Surface->Roughness = path == Lamp ? 0.2f : 0.3f;
		if (path == Lamp) fs::remove(Lamp);
		else REQUIRE(TestScene.SetParent(AddPrefab(TestScene, Lamp), branch));
		REQUIRE(SaveAsPrefab(TestScene, branch, path));
	}
	CHECK(GetPartChanges(TestScene).empty());
	const entt::entity copy = AddPrefab(TestScene, Table);
	const std::vector<entt::entity> children = TestScene.GetChildren(copy);
	REQUIRE(children.size() == 2);
	const entt::entity inside = TestScene.GetChildren(children[1]).at(0);
	Registry.get<MeshRenderer>(inside).Surface = Registry.get<MeshRenderer>(children[0]).Surface;
	const auto changes = GetPartChanges(TestScene);
	REQUIRE(changes.size() == 1);
	CHECK(changes.at(TestScene.GetID(inside)).Values == std::vector<std::string>{ "MeshRenderer.Material" });
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Reverting one part leaves the others alone")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	const entt::entity left = Part(desk, "b"), bulb = Part(desk, "b", "b"), drawer = Part(desk, "c");
	Speed(left) = 9.0f;
	Range(bulb) = 8.0f;
	Height(drawer) = 7.0f;
	const entt::entity cup = Add("Cup", drawer);

	RevertPart(TestScene, left);
	CHECK(Speed(left) == 5.0f);  // From the desk, not from the lamp
	CHECK(Range(bulb) == 8.0f);
	CHECK(Height(drawer) == 7.0f);
	RevertPart(TestScene, bulb);
	CHECK(Range(bulb) == 4.0f);
	CHECK(TestScene.GetParent(cup) == drawer);
	RevertPart(TestScene, cup);  // Nothing to do
	const auto changes = GetPartChanges(TestScene);
	REQUIRE(changes.size() == 1);
	CHECK(changes.at(TestScene.GetID(drawer)).Values == std::vector<std::string>{ "Transform.Position" });
}

TEST_CASE_FIXTURE(PrefabEditFixture, "Changes of parts that nobody knows are left out")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Range(Part(copy, "b")) = 8.0f;
	Registry.emplace<PrefabEditSpin>(Part(copy, "c"));
	REQUIRE(SaveScene(SceneFile, TestScene));
	Write(Lamp, { LampRoot, LampShade });
	Assets::LoadPrefab(Lamp);
	REQUIRE(LoadScene(SceneFile, TestScene));
	CHECK(Below(Find("Copy")) == "Shade()");
	CHECK(Registry.all_of<PrefabEditSpin>(Part(Find("Copy"), "c")));

	// Written by hand
	for (const char* parts : { "5", "[]", "{ \"x\": 1, \"\": null }" })
	{
		std::ofstream(SceneFile) << "{ \"Version\": 3, \"Entities\": [ { \"ID\": \"" << ID("f").ToText() << "\", \"Prefab\": \"" << Lamp << "\", \"Parts\": " << parts << " } ] }";
		REQUIRE(LoadScene(SceneFile, TestScene));
		CHECK(Below(TestScene.Find(ID("f"))) == "Shade()");
	}
}

// =========================================================================
// Missing prefabs (Chapter 69d)
// =========================================================================

struct MissingFixture : PrefabEditFixture
{
	std::string Text;

	void Lose(const std::string& path)
	{
		Text = Read(path);
		SaveAndLoad();  // Once with all files, so that the text is ours
		TestScene.Clear();
		Assets::Clear();
		fs::remove(path);
		REQUIRE(LoadScene(SceneFile, TestScene));
	}
	void Bring(const std::string& path)
	{
		std::ofstream(path) << Text;
		Assets::LoadPrefab(path);
		UpdatePrefabs(TestScene);
	}
	// Saved without the file, loaded again, saved again
	std::string SaveTwice()
	{
		SaveAndLoad();
		REQUIRE(SaveScene(SceneFile, TestScene));
		return Read(SceneFile);
	}
};

TEST_CASE_FIXTURE(MissingFixture, "A scene keeps what it says about a missing prefab")
{
	WriteDesk();
	bool isInside = false, isLive = false;
	SUBCASE("In the scene") {}
	SUBCASE("In the scene, while the program runs") { isLive = true; }
	SUBCASE("Inside of another prefab") { isInside = true; }
	SUBCASE("Inside of another prefab, while the program runs") { isInside = isLive = true; }
	const entt::entity copy = AddCopy(isInside ? Desk : Lamp, "Copy");
	const entt::entity lamp = isInside ? Part(copy, "b") : copy;
	const auto part = [&](const std::string& id)
	{
		return isInside ? Part(Find("Copy"), "b", id) : Part(Find("Copy"), id);
	};

	const auto lampNow = [&] { return isInside ? Part(Find("Copy"), "b") : Find("Copy"); };

	Registry.get<Transform>(copy).Position = glm::vec3(1.0f, 2.0f, 3.0f);
	Registry.get<PrefabEditSpin>(lamp) = { 9.0f, 0.5f };
	Registry.emplace<PrefabEditHover>(lamp, 4.0f, 0.0f);
	Range(part("b")) = 77.0f;
	Registry.emplace<MeshRenderer>(part("b")).Surface->Roughness = 0.25f;  // A material of the scene
	Registry.emplace<MeshRenderer>(Add("First")).Surface->Roughness = 0.75f;
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), part("b"));
	Add("Cup", part("b"));
	Add("Spoon", part("b"));
	Registry.emplace<CameraLens>(part("b"));
	TestScene.SetActiveCamera(part("b"));
	Registry.destroy(part("c"));

	REQUIRE(SaveScene(SceneFile, TestScene));
	REQUIRE(LoadScene(SceneFile, TestScene));
	REQUIRE(SaveScene(SceneFile, TestScene));
	const std::string before = Read(SceneFile);

	Lose(Lamp);
	CHECK(GetMissingPrefabs(TestScene) == std::set<std::string>{ Lamp });
	CHECK(GetPartChanges(TestScene).size() < 10);  // Only that it does not throw
	CHECK_FALSE(IsPrefabComplete(TestScene, Find("Copy")));
	CHECK(Target(Find("Watcher")) == Nobody);
	CHECK(TestScene.GetActiveCamera() == Nobody);
	CHECK(TestScene.GetParent(Find("Cup")) == Nobody);
	CHECK(Registry.get<Transform>(Find("Copy")).Position == glm::vec3(1.0f, 2.0f, 3.0f));
	const std::string without = SaveTwice();
	CHECK(SaveTwice() == without);
	Registry.emplace<MissingCube>(Add("Missing", lampNow()));  // As ShowMissingPrefabs(), which needs OpenGL
	Registry.emplace<Transient>(Find("Missing"));

	if (isLive)
	{
		const entt::entity watcher = Find("Watcher"), root = Find("Copy");
		Bring(Lamp);
		CHECK(Find("Copy") == root);
		CHECK(Target(watcher) == part("b"));
	}
	else
	{
		std::ofstream(Lamp) << Text;
		Assets::Clear();
		REQUIRE(LoadScene(SceneFile, TestScene));
	}
	REQUIRE(part("b") != Nobody);
	CHECK(GetMissingPrefabs(TestScene).empty());
	CHECK(Registry.view<MissingCube>().empty());
	CHECK(Registry.view<KeptEntry>().empty());
	CHECK(Registry.view<KeptReferences>().empty());
	CHECK(Registry.view<KeptParent>().empty());
	CHECK(Range(part("b")) == 77.0f);
	CHECK(Registry.get<MeshRenderer>(part("b")).Surface->Roughness == 0.25f);
	CHECK(Registry.get<MeshRenderer>(Find("First")).Surface->Roughness == 0.75f);
	CHECK(part("c") == Nobody);
	CHECK(Target(Find("Watcher")) == part("b"));
	CHECK(TestScene.GetParent(Find("Cup")) == part("b"));
	CHECK(TestScene.GetActiveCamera() == part("b"));
	REQUIRE(SaveScene(SceneFile, TestScene));
	CHECK(Read(SceneFile) == before);
}

TEST_CASE_FIXTURE(MissingFixture, "A placeholder can change")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Registry.get<Transform>(copy).Position = glm::vec3(1.0f, 2.0f, 3.0f);
	Registry.get<PrefabEditSpin>(copy).Speed = 9.0f;
	AddCopy(Lamp, "Other");
	Lose(Lamp);
	const entt::entity lamp = Find("Copy");

	Registry.get<Transform>(lamp).Position = glm::vec3(0.0f);  // The same as in a new placeholder
	Registry.get<Name>(lamp).Value = "Mine";
	TestScene.SetEnabled(lamp, false);
	Registry.emplace<PointLight>(lamp).Range = 33.0f;
	SaveAndLoad();
	CHECK(Registry.get<Transform>(Find("Mine")).Position == glm::vec3(0.0f));
	CHECK_FALSE(TestScene.IsEnabled(Find("Mine")));
	SUBCASE("It stays off")
	{
		Bring(Lamp);
		CHECK_FALSE(TestScene.IsEnabled(Find("Mine")));
	}
	SUBCASE("On again")
	{
		TestScene.SetEnabled(Find("Mine"), true);
		SaveAndLoad();
		Bring(Lamp);
		CHECK(TestScene.IsEnabled(Find("Mine")));
	}
	CHECK(Registry.get<Transform>(Find("Mine")).Position == glm::vec3(0.0f));
	CHECK(Speed(Find("Mine")) == 9.0f);
	CHECK(Range(Find("Mine")) == 33.0f);
	CHECK(Speed(Find("Other")) == 2.0f);
	CHECK(TestScene.GetChildren(Find("Mine")).size() == 2);
}

TEST_CASE_FIXTURE(MissingFixture, "What somebody changes while a prefab is missing counts")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Registry.emplace<PrefabEditPointer>(Add("One"), Part(copy, "b"));
	Registry.emplace<PrefabEditPointer>(Add("Two"), Part(copy, "b"));
	Add("Cup", Part(copy, "b"));
	Add("Table");
	Lose(Lamp);
	Registry.get<PrefabEditPointer>(Find("One")).Target = Find("Table");
	REQUIRE(TestScene.SetParent(Find("Cup"), Find("Table")));
	TestScene.SetActiveCamera(Find("Table"));
	SaveAndLoad();
	Bring(Lamp);
	CHECK(Target(Find("One")) == Find("Table"));
	CHECK(Target(Find("Two")) == Part(Find("Copy"), "b"));
	CHECK(TestScene.GetParent(Find("Cup")) == Find("Table"));
	CHECK(TestScene.GetActiveCamera() == Find("Table"));
}

TEST_CASE_FIXTURE(MissingFixture, "What needs the file is refused while it is missing")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	Add("Cup", desk);
	Lose(Lamp);
	const entt::entity copy = Find("Desk");
	UnpackPrefab(TestScene, copy);
	CHECK(Registry.all_of<PrefabCopy>(copy));
	RevertPrefab(TestScene, copy);
	CHECK_FALSE(ApplyToPrefab(TestScene, copy));
	CHECK_FALSE(AddToPrefab(TestScene, Find("Cup")));
	CHECK_FALSE(UseOtherPrefab(TestScene, Lamp, Table));
}

TEST_CASE_FIXTURE(MissingFixture, "An ID that nobody has is only kept while a file is missing")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), Part(copy, "b"));
	Lose(Lamp);
	Write(Lamp, { LampRoot, LampShade });  // It comes back without the bulb
	Text = Read(Lamp);
	Bring(Lamp);
	CHECK(Target(Find("Watcher")) == Nobody);
	CHECK(Registry.view<KeptReferences>().empty());
	REQUIRE(SaveScene(SceneFile, TestScene));
	CHECK_FALSE(Has(SceneFile, UUID::Combine(TestScene.GetID(Find("Copy")), ID("b")).ToText()));
}

TEST_CASE_FIXTURE(MissingFixture, "Another file takes the place of a missing one")
{
	const std::string other = (Folder / "other.prefab").generic_string();
	const entt::entity copy = AddCopy(Lamp, "Copy");
	AddCopy(Lamp, "Second");
	Range(Part(copy, "b")) = 77.0f;
	Registry.get<Name>(Part(copy, "c")).Value = "My Shade";
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), Part(copy, "b"));
	Registry.emplace<PrefabEditPointer>(Add("Second Watcher"), Part(copy, "c"));
	Lose(Lamp);
	SUBCASE("It has another name now")
	{
		std::ofstream(other) << Text;
		const OtherPrefab result = CheckOtherPrefab(TestScene, Lamp, other);
		CHECK(result.Copies == 2);
		CHECK(result.LostParts == 0);
		CHECK(result.References == 2);
		CHECK(result.FoundReferences == 2);
		REQUIRE(UseOtherPrefab(TestScene, Lamp, other));
		CHECK(Registry.get<Name>(Part(Find("Copy"), "c")).Value == "My Shade");
		CHECK(Target(Find("Second Watcher")) == Part(Find("Copy"), "c"));
	}
	SUBCASE("It does not have all parts")
	{
		Write(other, { LampRoot, LampBulb });
		const OtherPrefab result = CheckOtherPrefab(TestScene, Lamp, other);
		CHECK(result.LostParts == 1);
		CHECK(result.FoundReferences == 1);
		REQUIRE(UseOtherPrefab(TestScene, Lamp, other));
		CHECK(Target(Find("Second Watcher")) == Nobody);
	}
	CHECK(GetPrefabPath(TestScene, Find("Copy")) == other);
	CHECK(GetPrefabPath(TestScene, Find("Second")) == other);
	CHECK(Range(Part(Find("Copy"), "b")) == 77.0f);
	CHECK(Target(Find("Watcher")) == Part(Find("Copy"), "b"));
	CHECK(GetMissingPrefabs(TestScene).empty());
}

TEST_CASE_FIXTURE(MissingFixture, "A pasted entity waits for the same part")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Registry.emplace<PrefabEditPointer>(Add("Watcher"), Part(copy, "b"));
	Lose(Lamp);
	const std::vector<entt::entity> pasted = ReadBranches(WriteBranches(TestScene, { Find("Watcher") }), "test", TestScene);
	REQUIRE(pasted.size() == 1);
	CHECK(ReadBranches(WriteBranches(TestScene, { Find("Copy") }), "test", TestScene).empty());
	Bring(Lamp);
	CHECK(Target(pasted[0]) == Part(Find("Copy"), "b"));
	CHECK(Target(Find("Watcher")) == Part(Find("Copy"), "b"));
}

// =============================================================================
// One value (Chapter 70b)
// =============================================================================

struct ValueFixture : PrefabEditFixture
{
	std::vector<std::string> GetValues(entt::entity entity)
	{
		const auto changes = GetPartChanges(TestScene);
		const auto change = changes.find(TestScene.GetID(entity));
		return change != changes.end() ? change->second.Values : std::vector<std::string>();
	}
	std::string Check(entt::entity entity, entt::entity copy, const std::string& value) { return CheckApply(TestScene, entity, copy, value); }
};
using ValueNames = std::vector<std::string>;

TEST_CASE_FIXTURE(ValueFixture, "The root of a copy has changes too")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	Height(copy) = 5.0f;
	Registry.get<PrefabEditSpin>(copy).Angle = 1.0f;
	TestScene.SetEnabled(copy, false);
	CHECK(GetPartChanges(TestScene).empty());  // All of this is personal
	Speed(copy) = 9.0f;
	Registry.emplace<PointLight>(copy);
	CHECK(GetValues(copy) == ValueNames{ "PrefabEditSpin.Speed", "PointLight" });

	CHECK_FALSE(RevertValue(TestScene, copy, "Transform"));
	CHECK(RevertValue(TestScene, copy, "PointLight"));
	CHECK(RevertValue(TestScene, copy, "PrefabEditSpin"));
	CHECK(Speed(copy) == 2.0f);
	CHECK(Registry.get<PrefabEditSpin>(copy).Angle == 1.0f);
	CHECK(Height(copy) == 5.0f);
	CHECK(GetPartChanges(TestScene).empty());
}

TEST_CASE_FIXTURE(ValueFixture, "One value goes back to the file")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk");
	const entt::entity left = Part(desk, "b"), bulb = Part(desk, "b", "b"), drawer = Part(desk, "c");
	Speed(left) = 9.0f;
	Range(bulb) = 8.0f;
	Height(bulb) = 7.0f;
	Target(bulb) = desk;
	Target(drawer) = Nobody;
	CHECK(GetValues(bulb) == ValueNames{ "Transform.Position", "PointLight.Range", "PrefabEditPointer.Target" });

	CHECK(RevertValue(TestScene, left, "PrefabEditSpin.Speed"));
	CHECK(Speed(left) == 5.0f);  // From the desk, not from the lamp
	CHECK(RevertValue(TestScene, bulb, "PointLight.Range"));
	CHECK(Range(bulb) == 4.0f);
	CHECK(Height(bulb) == 7.0f);
	CHECK(RevertValue(TestScene, bulb, "PrefabEditPointer.Target"));
	CHECK(Target(bulb) == Part(desk, "b", "c"));
	CHECK(RevertValue(TestScene, drawer, "PrefabEditPointer.Target"));
	CHECK(Target(drawer) == bulb);
	CHECK(GetValues(bulb) == ValueNames{ "Transform.Position" });

	// Components that are new or gone
	Registry.remove<PointLight>(bulb);
	Registry.emplace<PrefabEditSpin>(bulb);
	TestScene.SetEnabled(bulb, false);
	CHECK_FALSE(RevertValue(TestScene, bulb, "PrefabEditSpin.Speed"));  // The file has nothing for it
	for (const char* value : { "PointLight", "PrefabEditSpin", "Disabled", "Transform.Position" })
		CHECK(RevertValue(TestScene, bulb, value));
	CHECK(Range(bulb) == 4.0f);
	CHECK(GetPartChanges(TestScene).empty());

	CHECK_FALSE(RevertValue(TestScene, Add("Cup", bulb), "Transform.Position"));
}

TEST_CASE_FIXTURE(ValueFixture, "A deleted part comes back alone")
{
	Write(Lamp, { LampRoot, LampBulb, LampShade, Entity("d", "c", "Screw", 1) });
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity bulb = Part(copy, "b");
	Range(bulb) = 8.0f;
	TestScene.Remove(Part(copy, "c"));
	const auto gone = GetPartChanges(TestScene).at(TestScene.GetID(copy)).Gone;
	REQUIRE(gone.size() == 1);
	CHECK(gone[0].Name == "Shade");
	CHECK(GetValues(bulb) == ValueNames{ "PointLight.Range", "PrefabEditPointer.Target" });
	RevertValue(TestScene, bulb, "PrefabEditPointer.Target");
	CHECK(Target(bulb) == Nobody);

	RestorePart(TestScene, copy, gone[0].InFile);
	CHECK(Below(copy) == "Bulb()Shade(Screw())");
	CHECK(Part(copy, "b") == bulb);
	CHECK(Target(bulb) == Part(copy, "c"));  // It was empty only because the shade was gone
	CHECK(GetValues(bulb) == ValueNames{ "PointLight.Range" });
}

TEST_CASE_FIXTURE(ValueFixture, "One value goes into the file")
{
	const entt::entity first = AddCopy(Lamp, "First"), second = AddCopy(Lamp, "Second");
	const entt::entity bulb = Part(first, "b");
	Range(bulb) = 8.0f;
	Height(bulb) = 7.0f;
	Speed(first) = 9.0f;
	Registry.emplace<PrefabEditSpin>(bulb, 3.0f);
	CHECK(Check(bulb, first, "PrefabEditSpin.Speed") != "");  // First the component
	CHECK(Check(first, first, "Transform.Position") != "");
	CHECK(Check(first, first, "PrefabEditSpin.Angle") != "");
	CHECK(Check(bulb, second, "PointLight.Range") != "");
	CHECK(Check(bulb, first, "PrefabEditPointer.Target") != "");  // Nothing is different
	CHECK(Check(bulb, first, "PointLight.Range") == "");

	REQUIRE(ApplyValue(TestScene, bulb, first, "PointLight.Range"));
	CHECK(Range(Part(second, "b")) == 8.0f);
	CHECK(Height(Part(second, "b")) == 1.0f);
	CHECK(Speed(second) == 2.0f);
	CHECK(GetValues(bulb) == ValueNames{ "Transform.Position", "PrefabEditSpin" });
	REQUIRE(ApplyValue(TestScene, bulb, first, "PrefabEditSpin"));
	CHECK(Speed(Part(second, "b")) == 3.0f);
	REQUIRE(ApplyValue(TestScene, first, first, "PrefabEditSpin.Speed"));
	CHECK(Speed(second) == 9.0f);
	CHECK_FALSE(Has(Lamp, "\"Angle\": 1"));

	// A component that is gone
	Registry.remove<PointLight>(bulb);
	REQUIRE(ApplyValue(TestScene, bulb, first, "PointLight"));
	CHECK_FALSE(Registry.all_of<PointLight>(Part(second, "b")));

	// References are IDs of the file
	Target(bulb) = Add("Cup");
	CHECK(Check(bulb, first, "PrefabEditPointer.Target") != "");
	CHECK_FALSE(ApplyValue(TestScene, bulb, first, "PrefabEditPointer.Target"));
	Target(bulb) = first;
	REQUIRE(ApplyValue(TestScene, bulb, first, "PrefabEditPointer.Target"));
	CHECK(Target(Part(second, "b")) == second);
	Target(bulb) = Nobody;
	REQUIRE(ApplyValue(TestScene, bulb, first, "PrefabEditPointer.Target"));
	CHECK(Target(Part(second, "b")) == Nobody);
	CHECK(GetValues(bulb) == ValueNames{ "Transform.Position" });
	SaveAndLoad();
	CHECK(Height(Part(Find("First"), "b")) == 7.0f);
	CHECK(Height(Part(Find("Second"), "b")) == 1.0f);
}

TEST_CASE_FIXTURE(ValueFixture, "One value of a lamp on a desk")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk"), other = AddCopy(Desk, "Other"), lamp = AddCopy(Lamp, "Lamp");
	const entt::entity left = Part(desk, "b"), bulb = Part(desk, "b", "b");
	const std::string lampFile = Read(Lamp);
	Range(bulb) = 8.0f;

	// Into the desk. Only the left lamps change
	REQUIRE(ApplyValue(TestScene, bulb, desk, "PointLight.Range"));
	CHECK(Read(Lamp) == lampFile);
	CHECK(Range(Part(other, "b", "b")) == 8.0f);
	CHECK(Range(Part(other, "d", "b")) == 4.0f);
	CHECK(Range(Part(lamp, "b")) == 4.0f);
	CHECK(GetPartChanges(TestScene).empty());

	// The value of the lamp again. Then the desk says nothing about it any more
	Range(bulb) = 4.0f;
	REQUIRE(ApplyValue(TestScene, bulb, desk, "PointLight.Range"));
	CHECK_FALSE(Has(Desk, "\"Parts\""));
	CHECK(Range(Part(other, "b", "b")) == 4.0f);

	// Into the lamp. All lamps change
	Range(bulb) = 6.0f;
	CHECK(FindOtherValue(TestScene, bulb, left, "PointLight.Range") == "");
	REQUIRE(ApplyValue(TestScene, bulb, left, "PointLight.Range"));
	CHECK(Range(Part(other, "d", "b")) == 6.0f);
	CHECK(Range(Part(lamp, "b")) == 6.0f);
	CHECK(GetPartChanges(TestScene).empty());

	// The desk has a speed for its left lamp, so that one does not follow
	Speed(left) = 7.0f;
	CHECK(FindOtherValue(TestScene, left, left, "PrefabEditSpin.Speed") == Assets::CleanID(Desk));
	CHECK(FindOtherValue(TestScene, left, desk, "PrefabEditSpin.Speed") == "");
	REQUIRE(ApplyValue(TestScene, left, left, "PrefabEditSpin.Speed"));
	CHECK(Speed(lamp) == 7.0f);
	CHECK(Speed(Part(other, "b")) == 5.0f);
	CHECK(GetValues(left) == ValueNames{ "PrefabEditSpin.Speed" });

	// A component that is gone from the lamp of the desk, and back
	Registry.remove<PointLight>(bulb);
	REQUIRE(ApplyValue(TestScene, bulb, desk, "PointLight"));
	CHECK_FALSE(Registry.all_of<PointLight>(Part(other, "b", "b")));
	CHECK(Registry.all_of<PointLight>(Part(other, "d", "b")));
	Registry.emplace<PointLight>(bulb).Range = 3.0f;
	REQUIRE(ApplyValue(TestScene, bulb, desk, "PointLight"));
	CHECK(Range(Part(other, "b", "b")) == 3.0f);
	CHECK(GetValues(bulb).empty());

	// A component that only the desk has
	Registry.emplace<PrefabEditSpin>(bulb, 3.0f);
	REQUIRE(ApplyValue(TestScene, bulb, desk, "PrefabEditSpin"));
	Speed(bulb) = 1.0f;
	REQUIRE(ApplyValue(TestScene, bulb, desk, "PrefabEditSpin.Speed"));
	CHECK(Speed(Part(other, "b", "b")) == 1.0f);
	CHECK(GetValues(bulb).empty());
}

TEST_CASE_FIXTURE(ValueFixture, "A deleted part goes out of the file")
{
	WriteDesk();
	const entt::entity desk = AddCopy(Desk, "Desk"), other = AddCopy(Desk, "Other");
	const auto getGone = [&] { return GetPartChanges(TestScene).at(TestScene.GetID(desk)).Gone.at(0).InFile; };
	TestScene.Remove(Part(desk, "b", "b"));  // The drawer points to it
	REQUIRE(ApplyRemoval(TestScene, desk, getGone()));
	CHECK(Part(other, "b", "b") == Nobody);
	CHECK(Part(other, "d", "b") != Nobody);
	CHECK(Target(Part(other, "c")) == Nobody);
	CHECK(GetPartChanges(TestScene).empty());

	TestScene.Remove(Part(desk, "c"));
	REQUIRE(ApplyRemoval(TestScene, desk, getGone()));
	CHECK(Below(other) == "Left(Shade())");
	CHECK(GetPartChanges(TestScene).empty());
	CHECK_FALSE(ApplyRemoval(TestScene, desk, ID("c")));
}

TEST_CASE_FIXTURE(ValueFixture, "A material goes into the file")
{
	const entt::entity branch = Add("Branch");
	Registry.emplace<MeshRenderer>(Add("Child", branch));
	REQUIRE(SaveAsPrefab(TestScene, branch, Table));
	const entt::entity other = AddPrefab(TestScene, Table);
	const entt::entity child = TestScene.GetChildren(branch).at(0), otherChild = TestScene.GetChildren(other).at(0);
	auto& surface = Registry.get<MeshRenderer>(child).Surface;
	const auto old = surface;
	surface = std::make_shared<Material>();
	surface->Name = "Red";
	surface->Roughness = 0.2f;
	const ValueTexts texts = GetValueTexts(TestScene, child, branch, "MeshRenderer.Material");
	CHECK(texts.InFile == old->Name);
	CHECK(texts.InCopy == "Red");
	REQUIRE(ApplyValue(TestScene, child, branch, "MeshRenderer.Material"));
	CHECK(Registry.get<MeshRenderer>(otherChild).Surface->Roughness == 0.2f);
	CHECK(Registry.get<MeshRenderer>(otherChild).Surface == Registry.get<MeshRenderer>(child).Surface);
	CHECK(GetPartChanges(TestScene).empty());

	Registry.get<MeshRenderer>(child).Surface = std::make_shared<Material>();
	CHECK(RevertValue(TestScene, child, "MeshRenderer.Material"));
	CHECK(Registry.get<MeshRenderer>(child).Surface == Registry.get<MeshRenderer>(otherChild).Surface);
}

TEST_CASE_FIXTURE(ValueFixture, "Values as texts")
{
	const entt::entity copy = AddCopy(Lamp, "Copy");
	const entt::entity bulb = Part(copy, "b");
	Range(bulb) = 8.5f;
	Height(bulb) = 3.0f;
	Target(bulb) = copy;
	const auto check = [&](const char* value, const char* inFile, const char* inCopy)
	{
		const ValueTexts texts = GetValueTexts(TestScene, bulb, copy, value);
		CHECK(texts.InFile == inFile);
		CHECK(texts.InCopy == inCopy);
	};
	check("PointLight.Range", "4.0", "8.5");
	check("Transform.Position", "0.0, 1.0, 0.0", "0.0, 3.0, 0.0");
	check("PrefabEditPointer.Target", "Shade", "Copy");
	check("PointLight", "", "");
	Target(bulb) = Nobody;
	check("PrefabEditPointer.Target", "Shade", "None");
}

TEST_CASE_FIXTURE(ValueFixture, "Nothing is different directly after Save as Prefab")
{
	const entt::entity branch = Add("Branch");
	for (int i = 0; i < 3000; i++)
		Registry.get<Transform>(Add("Child", branch)).Rotation = glm::vec3(0.001f, 0.0017f, -0.0013f) * static_cast<float>(i);
	REQUIRE(SaveAsPrefab(TestScene, branch, Table));
	CHECK(GetPartChanges(TestScene).empty());
}

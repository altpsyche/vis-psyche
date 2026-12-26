// Tests/src/SceneTests.cpp
// Chapter 54: Debug and Release Builds — the rules for parents and children (Chapter 53).
// Chapter 58: Component Registry — copies of entities.

#include <doctest.h>

#include <VizEngine/Core/Scene.h>

using namespace VizEngine;

// Every test gets a new scene: a parent at x = 5 and an object at x = 7
struct SceneFixture
{
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();
	entt::entity Parent = CreateAt("Parent", 5.0f);
	entt::entity Child = CreateAt("Child", 7.0f);

	entt::entity CreateAt(const char* name, float x)
	{
		const entt::entity entity = TestScene.Create(name);
		Registry.emplace<Transform>(entity, glm::vec3(x, 0.0f, 0.0f));
		return entity;
	}

	float WorldX(entt::entity entity)
	{
		TestScene.UpdateWorldTransforms();
		return Registry.get<WorldTransform>(entity).Matrix[3].x;
	}
};

TEST_CASE_FIXTURE(SceneFixture, "An attached object stays where it is")
{
	REQUIRE(TestScene.SetParent(Child, Parent));

	CHECK(WorldX(Child) == doctest::Approx(7.0f));
	CHECK(Registry.get<Transform>(Child).Position.x == doctest::Approx(2.0f));
}

TEST_CASE_FIXTURE(SceneFixture, "A child follows its parent")
{
	REQUIRE(TestScene.SetParent(Child, Parent));
	auto& parent = Registry.get<Transform>(Parent);
	parent.Position.x = 100.0f;
	parent.SetRotationDegrees(glm::vec3(0.0f, 180.0f, 0.0f));

	// The child is 2 to the right of its parent. After half a turn it is 2 to the left
	CHECK(WorldX(Child) == doctest::Approx(98.0f));
}

TEST_CASE_FIXTURE(SceneFixture, "An entity cannot be below itself or its own child")
{
	REQUIRE(TestScene.SetParent(Child, Parent));

	CHECK_FALSE(TestScene.SetParent(Parent, Child));
	CHECK_FALSE(TestScene.SetParent(Parent, Parent));
	CHECK(TestScene.GetParent(Child) == Parent);
}

TEST_CASE_FIXTURE(SceneFixture, "Removing a parent removes everything below it")
{
	const entt::entity other = CreateAt("Other", 0.0f);
	REQUIRE(TestScene.SetParent(Child, Parent));

	TestScene.Remove(Parent);

	CHECK_FALSE(Registry.valid(Parent));
	CHECK_FALSE(Registry.valid(Child));
	CHECK(Registry.valid(other));
}

TEST_CASE_FIXTURE(SceneFixture, "Destroying a child past the scene does not break the list of its parent")
{
	const entt::entity second = CreateAt("Second", 0.0f);
	REQUIRE(TestScene.SetParent(Child, Parent));
	REQUIRE(TestScene.SetParent(second, Parent));

	Registry.destroy(Child);

	CHECK(TestScene.GetChildren(Parent) == std::vector<entt::entity>{ second });
}

TEST_CASE_FIXTURE(SceneFixture, "Everything below a disabled entity is inactive")
{
	REQUIRE(TestScene.SetParent(Child, Parent));
	TestScene.SetEnabled(Parent, false);
	TestScene.UpdateWorldTransforms();

	CHECK(Registry.all_of<Inactive>(Child));
	CHECK(TestScene.IsEnabled(Child));  // Its own switch did not change
}

TEST_CASE_FIXTURE(SceneFixture, "A copy has everything below the original")
{
	const entt::entity first = CreateAt("First", 1.0f);
	const entt::entity second = CreateAt("Second", 2.0f);
	REQUIRE(TestScene.SetParent(Child, Parent));
	REQUIRE(TestScene.SetParent(first, Child));
	REQUIRE(TestScene.SetParent(second, Child));
	TestScene.SetEnabled(second, false);

	const entt::entity copy = TestScene.Duplicate(Child);

	// Next to the original, in the same place
	CHECK(TestScene.GetChildren(Parent) == std::vector<entt::entity>{ Child, copy });
	CHECK(WorldX(copy) == doctest::Approx(7.0f));

	const std::vector<entt::entity> children = TestScene.GetChildren(copy);
	REQUIRE(children.size() == 2);
	CHECK(Registry.get<Name>(children[0]).Value == "First");
	CHECK(Registry.get<Name>(children[1]).Value == "Second");
	CHECK(WorldX(children[1]) == doctest::Approx(2.0f));
	CHECK_FALSE(TestScene.IsEnabled(children[1]));

	// The original has kept its own, and does not follow the copy
	CHECK(TestScene.GetChildren(Child) == std::vector<entt::entity>{ first, second });
	Registry.get<Transform>(copy).Position.x += 10.0f;
	CHECK(WorldX(first) == doctest::Approx(1.0f));
	CHECK(WorldX(children[0]) == doctest::Approx(11.0f));
}

TEST_CASE_FIXTURE(SceneFixture, "A copy uses the same material")
{
	const auto& object = Registry.emplace<MeshRenderer>(Child);
	const entt::entity copy = TestScene.Duplicate(Child);
	CHECK(Registry.get<MeshRenderer>(copy).Surface == object.Surface);
}

TEST_CASE_FIXTURE(SceneFixture, "An entity that is gone has no copy")
{
	TestScene.Remove(Child);
	CHECK(TestScene.Duplicate(Child) == entt::entity{ entt::null });
}

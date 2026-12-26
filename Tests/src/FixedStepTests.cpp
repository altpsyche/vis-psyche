// Tests/src/FixedStepTests.cpp
// Chapter 63b: Fixed Time Step — number of steps, smooth motion, and debug lines from a step. Works without a window.

#include <doctest.h>

#include <VizEngine/Core/GameClock.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/DebugDraw.h>

using namespace VizEngine;

static int CountSteps(GameClock& clock)
{
	int count = 0;
	while (clock.TakeStep())
		count++;
	return count;
}

TEST_CASE("Fixed steps keep up with the game time")
{
	GameClock clock;
	clock.Advance(1.0 / 144.0);  // Too short for a step
	CHECK(CountSteps(clock) == 0);
	CHECK(clock.GetStepFraction() == doctest::Approx(60.0 / 144.0));

	// The number of frames does not matter
	for (const int framesPerSecond : { 20, 59, 60, 144, 1000 })
	{
		GameClock other;
		int steps = 0;
		for (int i = 0; i < framesPerSecond * 10; i++)
		{
			other.Advance(1.0 / framesPerSecond);
			steps += CountSteps(other);
		}
		CHECK(steps >= 599);  // The last one can be a tiny bit too late
		CHECK(steps <= 600);
	}
}

TEST_CASE("A long frame, a pause and single steps")
{
	GameClock clock;
	clock.Advance(5.0);
	CHECK(CountSteps(clock) == 6);  // 0.1 seconds, not 5

	clock.Advance(0.01);
	CHECK(CountSteps(clock) == 0);
	clock.SetPaused(true);
	clock.Advance(0.05);
	CHECK(CountSteps(clock) == 0);

	// One press is one step, however much of the next one has passed
	clock.Step();
	clock.Advance(0.05);
	CHECK(CountSteps(clock) == 1);
}

// An object that is moved by 10 along x in each step
struct StepFixture
{
	Scene TestScene;
	entt::registry& Registry = TestScene.GetRegistry();
	entt::entity Object = CreateAt(0.0f);

	entt::entity CreateAt(float x)
	{
		const entt::entity entity = TestScene.Create("Object");
		Registry.emplace<Transform>(entity, glm::vec3(x, 0.0f, 0.0f));
		Registry.emplace<SmoothMotion>(entity);
		return entity;
	}

	template <typename Function>
	void Step(Function change)
	{
		TestScene.BeginStep();
		change();
		TestScene.EndStep();
	}
	void Move() { Step([&] { Local().Position.x += 10.0f; }); }

	Transform& Local() { return Registry.get<Transform>(Object); }

	// Where the picture shows it
	float ShownX(entt::entity entity, float fraction)
	{
		TestScene.UpdateWorldTransforms(fraction);
		return Registry.get<WorldTransform>(entity).Matrix[3].x;
	}
};

TEST_CASE_FIXTURE(StepFixture, "The picture shows a moment between the last two steps")
{
	CHECK(ShownX(Object, 0.5f) == 0.0f);  // No step yet

	Move();
	CHECK(ShownX(Object, 0.0f) == doctest::Approx(0.0f));
	CHECK(ShownX(Object, 0.25f) == doctest::Approx(2.5f));
	CHECK(ShownX(Object, 1.0f) == 10.0f);
	CHECK(TestScene.ComputeWorldMatrix(Object)[3].x == 10.0f);  // The exact place

	Move();  // Two steps in one frame
	Move();
	CHECK(ShownX(Object, 0.5f) == doctest::Approx(25.0f));
}

TEST_CASE_FIXTURE(StepFixture, "An object that comes to rest is shown at its real place")
{
	Move();
	ShownX(Object, 0.5f);
	Step([] {});
	CHECK(ShownX(Object, 0.5f) == 10.0f);
}

TEST_CASE_FIXTURE(StepFixture, "What somebody else moves is shown at once")
{
	Move();
	Local().Position.x = 50.0f;  // The inspector, also in a pause
	CHECK(ShownX(Object, 0.5f) == 50.0f);
	Move();
	CHECK(ShownX(Object, 0.5f) == doctest::Approx(55.0f));

	// Turning it does not disturb its way
	Local().Rotation.y = 1.0f;
	CHECK(ShownX(Object, 0.5f) == doctest::Approx(55.0f));
}

TEST_CASE_FIXTURE(StepFixture, "Children follow the smooth motion of their parent")
{
	const entt::entity child = CreateAt(3.0f);
	REQUIRE(TestScene.SetParent(child, Object));
	Step([&]
	{
		Local().Position.x += 10.0f;
		Registry.get<Transform>(child).Position.x += 2.0f;
	});
	CHECK(ShownX(child, 0.5f) == doctest::Approx(5.0f + 4.0f));
}

TEST_CASE_FIXTURE(StepFixture, "Jumps inside a step are not smoothed")
{
	entt::entity created = entt::null;
	const entt::entity child = CreateAt(101.0f);
	const entt::entity parent = CreateAt(100.0f);
	Step([&]
	{
		created = CreateAt(50.0f);
		TestScene.SetParent(child, parent);
		Local().Position.x = 70.0f;
		TestScene.SkipSmoothing(Object);
	});
	CHECK(ShownX(created, 0.5f) == 50.0f);
	CHECK(ShownX(child, 0.5f) == doctest::Approx(101.0f));
	CHECK(ShownX(Object, 0.5f) == 70.0f);

	Move();  // The next step is smooth again
	CHECK(ShownX(Object, 0.5f) == doctest::Approx(75.0f));
}

TEST_CASE_FIXTURE(StepFixture, "A rotation takes the short way, also if its angles jump")
{
	// 179 and -179 degrees are only 2 degrees apart
	Local().SetRotationDegrees(glm::vec3(0.0f, 179.0f, 0.0f));
	Step([&] { Local().SetRotationDegrees(glm::vec3(0.0f, -179.0f, 0.0f)); });
	TestScene.UpdateWorldTransforms(0.5f);
	const glm::vec3 forward(Registry.get<WorldTransform>(Object).Matrix[2]);
	CHECK(forward.z == doctest::Approx(-1.0f));

	// At the end, all three angles have the order of Transform
	Step([&] { Local().Rotation = glm::vec3(0.5f, 0.7f, 0.9f); });
	TestScene.UpdateWorldTransforms(0.99999f);
	const glm::mat4& shown = Registry.get<WorldTransform>(Object).Matrix;
	const glm::mat4 real = TestScene.ComputeWorldMatrix(Object);
	for (int i = 0; i < 3; i++)
		CHECK(glm::distance(shown[i], real[i]) < 0.001f);
}

TEST_CASE("A line from a fixed step stays until the next step")
{
	const auto line = [] { DebugDraw::Line(glm::vec3(0.0f), glm::vec3(1.0f), glm::vec4(1.0f)); };
	const auto count = [] { return DebugDraw::GetLines().size(); };

	DebugDraw::Clear();
	for (int i = 0; i < 2; i++)  // Two steps in one frame: only the last one counts
	{
		DebugDraw::BeginStep();
		line();
	}
	DebugDraw::EndSteps();
	line();  // From OnUpdate()
	CHECK(count() == 2);

	// The next frame has no step
	DebugDraw::Clear();
	DebugDraw::EndSteps();
	CHECK(count() == 1);

	// A step without lines
	DebugDraw::Clear();
	DebugDraw::BeginStep();
	DebugDraw::EndSteps();
	CHECK(count() == 0);
}

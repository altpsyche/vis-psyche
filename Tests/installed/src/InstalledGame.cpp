// Tests/installed/src/InstalledGame.cpp
// Chapter 68: A game with a behaviour, a coroutine and a message. If a header is missing in the package, it does not compile.

#include <VizEngine/Game.h>

using namespace VizEngine;

struct Step { float Height = 0.0f; };

struct Climber : Behaviour
{
	float Height = 2.0f;

	void OnStart() override { Run(Climb()); }
	void OnStep(const Step& step, entt::entity) { Get<Transform>().Position.y += step.Height; }

	Task Climb()
	{
		co_await Seconds{ 0.5f };
		Messages::Send(GetScene(), GetEntity(), Step{ Height });
	}
};

VP_GAME(SceneRuntime& runtime)
{
	ComponentRegistry::Register<Climber>("Climber").Field("Height", &Climber::Height).Receives<&Climber::OnStep>();

	Scene& scene = runtime.GetScene();
	const entt::entity entity = scene.Create("Climber");
	scene.GetRegistry().emplace<Transform>(entity);
	scene.GetRegistry().emplace<Climber>(entity);
}

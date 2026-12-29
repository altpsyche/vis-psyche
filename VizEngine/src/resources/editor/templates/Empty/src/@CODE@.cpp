// @NAME@

#include <VizEngine/Game.h>

using namespace VizEngine;

// A component with functions. Its field is in the inspector, and in the scene file
struct Turner : Behaviour
{
	float Speed = 90.0f;  // Degrees per second

	void OnUpdate(float deltaTime) override { Get<Transform>().Rotation.y += glm::radians(Speed) * deltaTime; }
};

VP_GAME(SceneRuntime&)
{
	ComponentRegistry::Register<Turner>("Turner").Field("Speed", &Turner::Speed);
}

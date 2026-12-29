// @NAME@: a ball collects gems. Move it with W A S D, the arrow keys or a gamepad.

#include <VizEngine/Game.h>

using namespace VizEngine;

struct Ball : Behaviour
{
	float Speed = 6.0f;  // Meters per second
	float Limit = 9.0f;  // The floor ends there

	void OnFixedUpdate(float step) override
	{
		// The camera looks along +z, so the right side of the picture is -x
		const glm::vec2 wish = Engine::Get().GetActions().GetVector("Move");
		glm::vec3& position = Get<Transform>().Position;
		position += glm::vec3(-wish.x, 0.0f, wish.y) * Speed * step;
		position.x = glm::clamp(position.x, -Limit, Limit);
		position.z = glm::clamp(position.z, -Limit, Limit);
	}
};

struct Gem : Behaviour
{
	float Reach = 0.9f;  // How near the ball has to come
	float Turn = 120.0f;  // Degrees per second

	void OnUpdate(float deltaTime) override
	{
		Transform& transform = Get<Transform>();
		transform.Rotation.y += glm::radians(Turn) * deltaTime;
		for (const auto [entity, ball, place] : GetScene().GetRegistry().view<Ball, Transform>().each())
		{
			if (glm::distance(place.Position, transform.Position) > Reach) continue;
			VP_INFO("Collected a gem");
			GetScene().Remove(GetEntity());  // At the end of the frame
			return;
		}
	}
};

// For the camera: stays as far away from the ball as it is at the start
struct Follow : Behaviour
{
	float Speed = 4.0f;

	void OnStart() override { m_Offset = Get<Transform>().Position - FindBall(); }
	void OnUpdate(float deltaTime) override
	{
		glm::vec3& position = Get<Transform>().Position;
		position += (FindBall() + m_Offset - position) * glm::min(Speed * deltaTime, 1.0f);
	}

private:
	glm::vec3 FindBall() const
	{
		for (const auto [entity, ball, place] : GetScene().GetRegistry().view<Ball, Transform>().each()) return place.Position;
		return glm::vec3(0.0f);
	}

	glm::vec3 m_Offset = glm::vec3(0.0f);
};

VP_GAME(SceneRuntime&)
{
	ComponentRegistry::Register<Ball>("Ball").Field("Speed", &Ball::Speed).Field("Limit", &Ball::Limit);
	ComponentRegistry::Register<Gem>("Gem").Field("Reach", &Gem::Reach).Field("Turn", &Gem::Turn);
	ComponentRegistry::Register<Follow>("Follow").Field("Speed", &Follow::Speed);
}

// The street at night: walk with W A S D and the mouse, and use the switches with F.

#include <VizEngine/Game.h>

#include <cmath>

using namespace VizEngine;

// Turns an object around its vertical axis
struct Spin : Behaviour
{
	float Speed = 0.5f;  // Radians per second

	void OnUpdate(float deltaTime) override { Get<Transform>().Rotation.y += Speed * deltaTime; }
};

// Somebody has used a switch. The receiver decides what that means
struct Activate {};

// Shows or hides a part of a prefab, if there is one
static void ShowPart(Scene& scene, entt::entity part, bool show)
{
	if (scene.GetRegistry().valid(part))
		scene.SetEnabled(part, show);
}

// A barrier across the road. A message opens it, and after a while it closes
class Barrier : public Behaviour
{
public:
	bool IsOpen = false;  // In the file, so an open barrier is open again after loading
	float Speed = 1.2f;   // Of the arm, in radians per second
	float Range = 1.5f;   // It does not close while the camera is closer to the arm, in meters
	entt::entity Arm = entt::null;
	entt::entity Signal = entt::null;  // A light that says that the barrier works

	// At once where it belongs, without a movement at the start
	void OnStart() override
	{
		if (auto* arm = Find<Transform>(Arm))
			arm->Rotation.z = GetWantedAngle();
		if (IsOpen)
			m_Story = Run(OpenAndClose());  // Waiting is not in the file
	}

	/** Somebody at this place cannot go on to the other one. Both are in the world. */
	bool Blocks(const glm::vec3& from, const glm::vec3& to) const
	{
		if (IsOpen) return false;
		const glm::mat4 toBarrier = glm::inverse(GetScene().ComputeWorldMatrix(GetEntity()));
		const float before = (toBarrier * glm::vec4(from, 1.0f)).z, after = (toBarrier * glm::vec4(to, 1.0f)).z;
		return before * after <= 0.0f || (std::abs(after) < 1.8f && std::abs(after) < std::abs(before));
	}

	void OnEnable() override { ShowPart(GetScene(), Signal, true); }
	void OnDisable() override { ShowPart(GetScene(), Signal, false); }

	// Also while it is open or moves. Then it begins again
	void OnActivate(const Activate&, entt::entity)
	{
		Stop(m_Story);
		IsOpen = true;
		m_Story = Run(OpenAndClose());
	}

private:
	// The whole story of the barrier
	Task OpenAndClose()
	{
		co_await MoveArm();
		co_await Seconds{ 3.0f };
		co_await Until{ [this] { return !IsCameraInTheWay(); } };
		IsOpen = false;
		co_await MoveArm();
	}

	Task MoveArm()
	{
		const Blinking blinking(*this);
		while (TurnArm())
			co_await NextStep{};
	}

	// One step to where IsOpen wants the arm. False if it is already there, or gone
	bool TurnArm()
	{
		auto* arm = Find<Transform>(Arm);
		if (!arm || arm->Rotation.z == GetWantedAngle()) return false;
		const float most = Speed * static_cast<float>(GameClock::StepTime);
		arm->Rotation.z += glm::clamp(GetWantedAngle() - arm->Rotation.z, -most, most);
		return true;
	}

	// The signal blinks as long as this object exists. So it also ends if somebody stops the story
	struct Blinking
	{
		Barrier& Owner;
		bool IsLit = true;
		int Timer = 0;

		explicit Blinking(Barrier& owner) : Owner(owner)
		{
			Timer = Owner.Every(0.3f, [this]
			{
				IsLit = !IsLit;
				ShowPart(Owner.GetScene(), Owner.Signal, IsLit);
			});
		}
		~Blinking()
		{
			Owner.Stop(Timer);
			if (Owner.GetState() == BehaviourState::On)  // Not after OnDisable()
				ShowPart(Owner.GetScene(), Owner.Signal, true);
		}
		Blinking(const Blinking&) = delete;
	};

	bool IsCameraInTheWay() const
	{
		const entt::entity camera = GetScene().GetActiveCamera();
		if (!Find<Transform>(camera)) return false;
		// Seen from the barrier, its closed arm goes from 0 to 5 along X
		const glm::vec3 place = glm::inverse(GetScene().ComputeWorldMatrix(GetEntity())) * GetScene().ComputeWorldMatrix(camera)[3];
		return place.x > -Range && place.x < 5.0f + Range && std::abs(place.z) < Range;
	}

	float GetWantedAngle() const { return IsOpen ? glm::radians(80.0f) : 0.0f; }

	int m_Story = 0;
};

// A post with a switch. It tells its target that somebody has used it, and does not know what the target is
class Switch : public Behaviour
{
public:
	float Range = 4.0f;  // How close the camera has to be, in meters
	entt::entity Target = entt::null;
	MessageName Message;
	entt::entity Light = entt::null;  // On while the camera is near enough

	void OnDisable() override { ShowPart(GetScene(), Light, false); }

	void OnFixedUpdate(float) override
	{
		const bool isNear = IsCameraNear();
		ShowPart(GetScene(), Light, isNear);
		if (isNear && Engine::Get().GetActions().IsPressed("Interact"))
			Messages::Send(GetScene(), Target, Message, GetEntity());
	}

private:
	bool IsCameraNear() const
	{
		const entt::entity camera = GetScene().GetActiveCamera();
		if (!Find<Transform>(camera)) return false;
		const glm::mat4 offset = GetScene().ComputeWorldMatrix(camera) - GetScene().ComputeWorldMatrix(GetEntity());
		return glm::length(glm::vec3(offset[3])) < Range;
	}
};

// A lamp that a message turns on and off
class Lamp : public Behaviour
{
public:
	bool IsOn = true;  // Not Enabled: a behaviour that is off gets no messages
	entt::entity Glow = entt::null;  // The light, and what is bright because of it

	void OnEnable() override { ShowPart(GetScene(), Glow, IsOn); }
	void OnUpdate(float) override { ShowPart(GetScene(), Glow, IsOn); }  // Also after a change in the inspector
	void OnDisable() override { ShowPart(GetScene(), Glow, false); }

	void OnActivate(const Activate&, entt::entity) { IsOn = !IsOn; }
};

// For the camera: somebody who walks through the street
struct Walker : Behaviour
{
	float Speed = 2.0f;           // Meters per second
	float RunSpeed = 4.5f;
	float LookSpeed = 0.12f;      // Degrees for each pixel of the mouse
	glm::vec3 From{ -2.4f, 0.0f, -18.0f };  // The corners of the area where they can walk. The height is not used
	glm::vec3 To{ 2.4f, 0.0f, 26.0f };

	void OnStart() override { m_IsLooking = true; }
	void OnDisable() override { Input::SetCursorCaptured(false); }

	void OnUpdate(float deltaTime) override
	{
		const InputActions& actions = Engine::Get().GetActions();
		if (actions.IsPressed("LetGo")) m_IsLooking = false;  // To reach the frame of the window
		if (actions.IsPressed("LookAround")) m_IsLooking = true;
		Input::SetCursorCaptured(m_IsLooking);

		Transform& transform = Get<Transform>();
		if (m_IsLooking)
		{
			const glm::vec2 look = glm::radians(LookSpeed) * actions.GetVector("Look");
			transform.Rotation.y -= look.x;
			transform.Rotation.x = glm::clamp(transform.Rotation.x - look.y, -1.4f, 1.4f);
		}

		// Only the direction of the body counts, so nobody walks into the ground. The right side of the camera is -x
		const glm::vec2 move = actions.GetVector("Move");
		const float angle = transform.Rotation.y;
		const glm::vec3 forward(std::sin(angle), 0.0f, std::cos(angle)), right(-forward.z, 0.0f, forward.x);
		glm::vec3 next = transform.Position + (forward * move.y + right * move.x) * (actions.IsHeld("Run") ? RunSpeed : Speed) * deltaTime;
		next.x = glm::clamp(next.x, From.x, To.x);
		next.z = glm::clamp(next.z, From.z, To.z);
		for (const auto [entity, barrier] : GetScene().GetRegistry().view<Barrier>().each())
			if (barrier.Blocks(transform.Position, next)) next.z = transform.Position.z;  // Along the arm they can still move
		transform.Position = next;
	}

private:
	bool m_IsLooking = false;
};

VP_GAME(SceneRuntime&)
{
	Messages::Register<Activate>("Activate");
	ComponentRegistry::Register<Spin>("Spin").Field("Speed", &Spin::Speed, { 0.0f, 5.0f });
	ComponentRegistry::Register<Barrier>("Barrier")
		.Field("IsOpen", &Barrier::IsOpen)
		.Field("Speed", &Barrier::Speed, { 0.1f, 5.0f })
		.Field("Range", &Barrier::Range, { 0.0f, 10.0f })
		.Field("Arm", &Barrier::Arm)
		.Field("Signal", &Barrier::Signal)
		.Receives<&Barrier::OnActivate>();
	ComponentRegistry::Register<Switch>("Switch")
		.Field("Range", &Switch::Range, { 0.0f, 20.0f })
		.Field("Target", &Switch::Target)
		.Field("Message", &Switch::Message)
		.Field("Light", &Switch::Light);
	ComponentRegistry::Register<Lamp>("Lamp")
		.Field("IsOn", &Lamp::IsOn)
		.Field("Glow", &Lamp::Glow)
		.Receives<&Lamp::OnActivate>();
	ComponentRegistry::Register<Walker>("Walker")
		.Field("Speed", &Walker::Speed, { 0.0f, 20.0f })
		.Field("RunSpeed", &Walker::RunSpeed, { 0.0f, 20.0f })
		.Field("LookSpeed", &Walker::LookSpeed, { 0.0f, 2.0f })
		.Field("From", &Walker::From)
		.Field("To", &Walker::To);
}

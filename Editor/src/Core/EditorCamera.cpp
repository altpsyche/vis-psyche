// Editor/src/Core/EditorCamera.cpp

#include "EditorCamera.h"

#include <algorithm>
#include <cmath>

namespace Editor
{
	static constexpr float MinSpeed = 0.1f;
	static constexpr float MaxSpeed = 200.0f;

	void EditorCamera::Update(const CameraInput& input, float deltaTime)
	{
		// Whoever moves the camera does not want to be moved (Chapter 71)
		if (input.Flying || input.Orbiting || input.Wheel != 0.0f || input.Shift != glm::vec2(0.0f))
			m_FocusLeft = 0.0f;
		if (m_FocusLeft > 0.0f)
		{
			m_FocusLeft = std::max(m_FocusLeft - deltaTime, 0.0f);
			const float t = 1.0f - m_FocusLeft / std::max(Options.FocusTime, 0.001f);
			Place.Position = glm::mix(m_FocusFrom, m_FocusTo, t * t * (3.0f - 2.0f * t));  // Slow at both ends
		}

		const float turn = 0.003f * Options.Sensitivity;
		if (input.Orbiting || input.WheelToPivot)
			Orbit(input, turn);
		if (input.Flying)
		{
			Turn(input.Turn, turn);

			// In steps of some percent, so that slow and fast ones feel the same
			Options.Speed = std::clamp(Options.Speed * std::pow(1.0f + Options.SpeedStep / 100.0f, input.Wheel), MinSpeed, MaxSpeed);
		}

		const VizEngine::Camera camera = GetCamera(1.0f);
		const glm::vec3 right = camera.GetRight(), up = camera.GetUp(), forward = camera.GetForward();

		glm::vec3 wanted(0.0f);
		if (input.Flying)
		{
			const glm::vec3 way = right * input.Direction.x + up * input.Direction.y + forward * input.Direction.z;
			// Two keys together are not faster than one
			wanted = way / std::max(glm::length(way), 1.0f) * Options.Speed * (input.Fast ? Options.FastFactor : 1.0f);
		}
		else if (!input.WheelToPivot)
		{
			Place.Position += forward * input.Wheel * Options.Speed * 0.2f;
		}

		// The difference to the wanted velocity shrinks by the same factor in each second, and the way is
		// the exact sum of it. So the camera gets equally far with 30 and with 144 frames (Chapter 67c)
		const float rest = Options.Smoothing > 0.0f ? std::exp(-deltaTime / Options.Smoothing) : 0.0f;
		const glm::vec3 difference = m_Velocity - wanted;
		Place.Position += wanted * deltaTime + difference * Options.Smoothing * (1.0f - rest);
		m_Velocity = wanted + difference * rest;
		if (!input.Flying && glm::length(m_Velocity) < 0.001f * Options.Speed)
			m_Velocity = glm::vec3(0.0f);  // Or it would come closer to rest for ever

		// The scene follows the mouse, so the camera goes the other way
		Place.Position += (up * input.Shift.y - right * input.Shift.x) * Options.Speed * 0.002f;
	}

	// Chapter 71
	void EditorCamera::Orbit(const CameraInput& input, float turn)
	{
		const VizEngine::Camera before = GetCamera(1.0f);
		const glm::vec3 pivot = input.Pivot.value_or(Place.Position + before.GetForward() * m_PivotDistance);

		// Where the pivot is, seen from the camera. That stays the same, so it does not move in the picture
		const glm::vec3 way = pivot - Place.Position;
		glm::vec3 seen(glm::dot(way, before.GetRight()), glm::dot(way, before.GetUp()), glm::dot(way, before.GetForward()));

		// In percent of the distance, so nobody gets past it
		const float closer = input.WheelToPivot ? std::pow(0.85f, input.Wheel) : 1.0f;
		seen *= closer;
		if (!input.Pivot)
			m_PivotDistance = std::clamp(m_PivotDistance * closer, 0.1f, 1000.0f);

		if (input.Orbiting)
			Turn(input.Turn, turn);
		const VizEngine::Camera after = GetCamera(1.0f);
		Place.Position = pivot - after.GetRight() * seen.x - after.GetUp() * seen.y - after.GetForward() * seen.z;
	}

	void EditorCamera::Turn(const glm::vec2& pixels, float turn)
	{
		Place.Yaw -= pixels.x * turn;  // Our right side is -X, see Chapter 53
		// Straight up, left and right would have no meaning any more
		Place.Pitch = std::clamp(Place.Pitch - pixels.y * (Options.InvertMouse ? -turn : turn), -1.5f, 1.5f);
	}

	void EditorCamera::Focus(const VizEngine::Bounds& box, float aspectRatio)
	{
		// The ball around the box has to fit into the smaller side of the picture
		const VizEngine::Camera camera = GetCamera(aspectRatio);
		const float up = std::tan(glm::radians(camera.GetFOV()) * 0.5f);
		const float angle = std::atan(up * std::min(aspectRatio, 1.0f));
		const float radius = std::max(glm::length(box.HalfSize), 0.05f);
		m_PivotDistance = std::max(radius / std::sin(angle) * 1.1f, (Options.SceneLens ? m_NearPlane : Options.NearPlane) + radius);

		m_FocusFrom = Place.Position;
		m_FocusTo = box.Center - camera.GetForward() * m_PivotDistance;
		m_Velocity = glm::vec3(0.0f);
		m_FocusLeft = Options.FocusTime;
		if (m_FocusLeft <= 0.0f)
			Place.Position = m_FocusTo;
	}

	std::string MoveSceneCamera(VizEngine::Scene& scene, const CameraPlace& place)
	{
		entt::registry& registry = scene.GetRegistry();
		const entt::entity camera = scene.GetActiveCamera();
		if (!registry.valid(camera) || !registry.all_of<VizEngine::Transform>(camera)) return "The scene has no camera.";

		// Looking up is a negative angle around the x axis (Chapter 53)
		VizEngine::Transform world(place.Position, glm::vec3(-place.Pitch, place.Yaw, 0.0f));
		if (const entt::entity parent = scene.GetParent(camera); parent != entt::null)
		{
			const glm::mat4 parentWorld = scene.ComputeWorldMatrix(parent);
			if (glm::determinant(parentWorld) == 0.0f) return "A parent of the camera has a scale of 0.";
			world = VizEngine::Transform::FromMatrix(glm::inverse(parentWorld) * world.GetModelMatrix());
		}
		auto& transform = registry.get<VizEngine::Transform>(camera);
		transform.Position = world.Position;
		transform.Rotation = world.Rotation;
		scene.SkipSmoothing(camera);  // A jump, and no movement (Chapter 63b)
		return "";
	}

	void EditorCamera::MoveTo(const VizEngine::Camera& camera, float nearPlane, float farPlane)
	{
		Place = { camera.GetPosition(), std::clamp(camera.GetPitch(), -1.5f, 1.5f), camera.GetYaw() };
		m_Velocity = glm::vec3(0.0f);
		m_FocusLeft = 0.0f;  // Chapter 71
		m_FOV = camera.GetFOV();
		m_NearPlane = nearPlane;
		m_FarPlane = farPlane;
	}

	VizEngine::Camera EditorCamera::GetCamera(float aspectRatio) const
	{
		VizEngine::Camera camera = Options.SceneLens
			? VizEngine::Camera(m_FOV, aspectRatio, m_NearPlane, m_FarPlane)
			: VizEngine::Camera(Options.FOV, aspectRatio, Options.NearPlane, Options.FarPlane);
		camera.SetRotation(Place.Pitch, Place.Yaw);
		camera.SetPosition(Place.Position);
		return camera;
	}

	void EditorCamera::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Camera", Options)
			.Field("Speed", &CameraOptions::Speed, { MinSpeed, MaxSpeed }).Help("Meters per second. The wheel changes it while you fly")
			.Field("Speed Step", &CameraOptions::SpeedStep, { 1.0f, 100.0f }).Help("How much one step of the wheel changes the speed, in percent")
			.Field("Fast Factor", &CameraOptions::FastFactor, { 1.0f, 20.0f }).Help("How much faster you fly with the Shift key")
			.Field("Mouse Sensitivity", &CameraOptions::Sensitivity, { 0.1f, 5.0f }).Help("How far the camera turns with the mouse")
			.Field("Invert Mouse", &CameraOptions::InvertMouse).Help("Pull the mouse towards you to look up")
			.Field("Smoothing", &CameraOptions::Smoothing, { 0.0f, 0.5f }).Help("Seconds until the camera has almost reached its speed, or stands still. 0: at once")
			.Field("Focus Time", &CameraOptions::FocusTime, { 0.0f, 2.0f }).Help("Seconds until the camera is at the object that you focus. 0: at once")
			.Field("Lens of the Scene", &CameraOptions::SceneLens).Help("Take the field of view and the planes from the camera of the scene")
			.Field("Field of View", &CameraOptions::FOV, { 10.0f, 120.0f }).Help("Degrees from top to bottom. Only without the lens of the scene")
			.Field("Near Plane", &CameraOptions::NearPlane, { 0.01f, 1.0f }).Help("Nothing closer is visible. Only without the lens of the scene")
			.Field("Far Plane", &CameraOptions::FarPlane, { 10.0f, 5000.0f }).Help("Nothing further away is visible. Only without the lens of the scene");
	}

	void EditorCamera::DescribePlace(VizEngine::FieldFile& file, const std::string& scene)
	{
		file.AddGroup(scene, Place)
			.Field("Position", &CameraPlace::Position)
			.Field("Pitch", &CameraPlace::Pitch, { -1.5f, 1.5f })
			.Field("Yaw", &CameraPlace::Yaw);
	}
}

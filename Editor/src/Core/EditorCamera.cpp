// Editor/src/Core/EditorCamera.cpp

#include "EditorCamera.h"

#include <algorithm>
#include <cmath>

namespace Editor
{
	void EditorCamera::Update(const CameraInput& input, float deltaTime)
	{
		if (input.Flying)
		{
			m_Yaw -= input.Turn.x * 0.003f;  // Our right side is -X, see Chapter 53
			// Straight up, left and right would have no meaning any more
			m_Pitch = std::clamp(m_Pitch - input.Turn.y * 0.003f, -1.5f, 1.5f);

			// In steps of 20 %, so that slow and fast ones feel the same
			m_Speed = std::clamp(m_Speed * std::pow(1.2f, input.Wheel), MinSpeed, MaxSpeed);
		}

		const VizEngine::Camera camera = GetCamera(1.0f);
		const glm::vec3 right = camera.GetRight(), up = camera.GetUp(), forward = camera.GetForward();

		if (input.Flying)
		{
			const glm::vec3 way = right * input.Direction.x + up * input.Direction.y + forward * input.Direction.z;
			const float length = glm::length(way);
			if (length > 0.0f)  // Two keys together are not faster than one
				m_Position += way / std::max(length, 1.0f) * m_Speed * (input.Fast ? 3.0f : 1.0f) * deltaTime;
		}
		else
		{
			m_Position += forward * input.Wheel * m_Speed * 0.2f;
		}

		// The scene follows the mouse, so the camera goes the other way
		m_Position += (up * input.Shift.y - right * input.Shift.x) * m_Speed * 0.002f;
	}

	void EditorCamera::MoveTo(const VizEngine::Camera& camera, float nearPlane, float farPlane)
	{
		m_Position = camera.GetPosition();
		m_Pitch = std::clamp(camera.GetPitch(), -1.5f, 1.5f);
		m_Yaw = camera.GetYaw();
		m_FOV = camera.GetFOV();
		m_NearPlane = nearPlane;
		m_FarPlane = farPlane;
	}

	VizEngine::Camera EditorCamera::GetCamera(float aspectRatio) const
	{
		VizEngine::Camera camera(m_FOV, aspectRatio, m_NearPlane, m_FarPlane);
		camera.SetRotation(m_Pitch, m_Yaw);
		camera.SetPosition(m_Position);
		return camera;
	}
}

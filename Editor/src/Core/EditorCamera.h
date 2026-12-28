// Editor/src/Core/EditorCamera.h
// Chapter 67b: The Editor Program — a camera that belongs to no scene.

#pragma once

#include <VizEngine/Core/Camera.h>

namespace Editor
{
	// What the user does in one frame
	struct CameraInput
	{
		bool Flying = false;
		glm::vec3 Direction = glm::vec3(0.0f);  // To the right, up and forward, each from -1 to 1. Only while flying
		bool Fast = false;
		glm::vec2 Turn = glm::vec2(0.0f);       // Pixels of the mouse. Only while flying
		glm::vec2 Shift = glm::vec2(0.0f);      // Pixels of the mouse
		float Wheel = 0.0f;
	};

	/**
	 * One speed is behind everything: flying, shifting and the wheel. So a small room and a whole
	 * street need only one setting.
	 */
	class EditorCamera
	{
	public:
		void Update(const CameraInput& input, float deltaTime);

		/** Take the place, the direction and the lens of another camera. */
		void MoveTo(const VizEngine::Camera& camera, float nearPlane, float farPlane);

		VizEngine::Camera GetCamera(float aspectRatio) const;

		/** In meters per second. */
		float GetSpeed() const { return m_Speed; }

	private:
		static constexpr float MinSpeed = 0.1f;
		static constexpr float MaxSpeed = 200.0f;

		glm::vec3 m_Position = glm::vec3(6.0f, 4.0f, -6.0f);
		float m_Pitch = -0.44f;  // Radians. Together, it looks at the origin
		float m_Yaw = -0.785f;
		float m_FOV = 45.0f;     // Degrees
		float m_NearPlane = 0.1f;
		float m_FarPlane = 100.0f;
		float m_Speed = 5.0f;
	};
}

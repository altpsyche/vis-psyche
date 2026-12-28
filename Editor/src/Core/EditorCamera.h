// Editor/src/Core/EditorCamera.h
// Chapter 67b: The Editor Program — a camera that belongs to no scene.
// Chapter 67c: Preferences — options, smooth movement, and a place that can be kept.
// Chapter 67e: Scene Documents — the camera of the scene can come here.

#pragma once

#include <VizEngine/Core/Camera.h>
#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Scene.h>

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

	// Chapter 67c
	struct CameraOptions
	{
		float Speed = 5.0f;         // Meters per second. The wheel changes it too
		float SpeedStep = 20.0f;    // Percent
		float FastFactor = 3.0f;
		float Sensitivity = 1.0f;
		bool InvertMouse = false;
		float Smoothing = 0.1f;     // Seconds. 0: at once
		bool SceneLens = true;      // The values below count only without it
		float FOV = 60.0f;          // Degrees
		float NearPlane = 0.1f;
		float FarPlane = 1000.0f;
	};

	// Where the camera is (Chapter 67c)
	struct CameraPlace
	{
		glm::vec3 Position = glm::vec3(6.0f, 4.0f, -6.0f);
		float Pitch = -0.44f;  // Radians. Together, it looks at the origin
		float Yaw = -0.785f;
	};

	/**
	 * Move the active camera of the scene (Chapter 67e). It keeps its parent, its scale and its lens.
	 * @return Why that is not possible, or an empty text
	 */
	std::string MoveSceneCamera(VizEngine::Scene& scene, const CameraPlace& place);

	/**
	 * One speed is behind everything: flying, shifting and the wheel. So a small room and a whole
	 * street need only one setting.
	 */
	class EditorCamera
	{
	public:
		CameraOptions Options;
		CameraPlace Place;

		void Update(const CameraInput& input, float deltaTime);

		/** Take the place, the direction and the lens of another camera. */
		void MoveTo(const VizEngine::Camera& camera, float nearPlane, float farPlane);

		VizEngine::Camera GetCamera(float aspectRatio) const;

		/** In meters per second. */
		float GetSpeed() const { return Options.Speed; }

		/** Also after the last key is up, until it has come to rest (Chapter 67c). */
		bool IsMoving() const { return m_Velocity != glm::vec3(0.0f); }

		/** Give the options and their limits to a file (Chapter 67c). */
		void DescribeOptions(VizEngine::FieldFile& file);
		void DescribePlace(VizEngine::FieldFile& file, const std::string& scene);

	private:
		// Of the camera in the scene
		float m_FOV = 45.0f;  // Degrees
		float m_NearPlane = 0.1f;
		float m_FarPlane = 100.0f;

		glm::vec3 m_Velocity = glm::vec3(0.0f);  // Meters per second (Chapter 67c)
	};
}

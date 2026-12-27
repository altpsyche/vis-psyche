// VizEngine/src/VizEngine/Core/Camera.h
// Chapter 14: Camera System — perspective camera with view/projection matrices and movement.
// Chapter 53: Systems Architecture — keeps its axes instead of angles, so it can follow a parent.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include "gtc/matrix_transform.hpp"
#include <cmath>

namespace VizEngine
{
    class VizEngine_API Camera
    {
    public:
        Camera(float fov = 45.0f, float aspectRatio = 1.0f,
               float nearPlane = 0.1f, float farPlane = 100.0f);

        // Setters
        void SetPosition(const glm::vec3& position);
        void SetRotation(float pitch, float yaw);  // In RADIANS
        void SetFOV(float fov);                    // In DEGREES
        void SetAspectRatio(float aspectRatio);

        // Take position and direction from the world matrix of an entity (Chapter 53).
        // The camera looks along the +Z axis of the entity. Its scale has no effect
        void SetWorldMatrix(const glm::mat4& world);

        // Getters
        const glm::vec3& GetPosition() const { return m_Position; }
        // Both return RADIANS
        float GetPitch() const { return std::asin(glm::clamp(m_Forward.y, -1.0f, 1.0f)); }
        float GetYaw() const { return std::atan2(m_Forward.x, m_Forward.z); }
        float GetFOV() const { return m_FOV; }      // Returns DEGREES

        // Matrix getters
        const glm::mat4& GetViewMatrix() const { return m_ViewMatrix; }
        const glm::mat4& GetProjectionMatrix() const { return m_ProjectionMatrix; }
        glm::mat4 GetViewProjectionMatrix() const { return m_ProjectionMatrix * m_ViewMatrix; }

        // Movement (convenience methods)
        void Move(const glm::vec3& offset);
        void MoveForward(float amount);
        void MoveRight(float amount);
        void MoveUp(float amount);

        // Direction vectors
        const glm::vec3& GetForward() const { return m_Forward; }
        const glm::vec3& GetRight() const { return m_Right; }
        const glm::vec3& GetUp() const { return m_Up; }

    private:
        void RecalculateViewMatrix();
        void RecalculateProjectionMatrix();

        glm::vec3 m_Position;
        glm::vec3 m_Forward;
        glm::vec3 m_Right;
        glm::vec3 m_Up;

        float m_FOV;    // Field of view (DEGREES)
        float m_AspectRatio;
        float m_NearPlane;
        float m_FarPlane;

        glm::mat4 m_ViewMatrix;
        glm::mat4 m_ProjectionMatrix;
    };
}

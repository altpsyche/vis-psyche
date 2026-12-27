// VizEngine/src/VizEngine/Core/Camera.cpp

#include "Camera.h"
#include "VizEngine/Log.h"
#include <cmath>

namespace VizEngine
{
    Camera::Camera(float fov, float aspectRatio, float nearPlane, float farPlane)
        : m_Position(0.0f, 0.0f, 0.0f)
        , m_FOV(fov)
        , m_AspectRatio(aspectRatio)
        , m_NearPlane(nearPlane)
        , m_FarPlane(farPlane)
    {
        SetRotation(0.0f, 0.0f);
        RecalculateProjectionMatrix();
    }

    void Camera::SetPosition(const glm::vec3& position)
    {
        m_Position = position;
        RecalculateViewMatrix();
    }

    void Camera::SetRotation(float pitch, float yaw)
    {
        m_Forward = glm::normalize(glm::vec3(
            cos(pitch) * sin(yaw),
            sin(pitch),
            cos(pitch) * cos(yaw)
        ));
        m_Right = glm::normalize(glm::cross(m_Forward, glm::vec3(0.0f, 1.0f, 0.0f)));
        m_Up = glm::normalize(glm::cross(m_Right, m_Forward));
        RecalculateViewMatrix();
    }

    void Camera::SetWorldMatrix(const glm::mat4& world)
    {
        m_Position = glm::vec3(world[3]);

        // A scale of 0 leaves no axes. Then the camera keeps its old ones
        if (glm::determinant(glm::mat3(world)) != 0.0f)
        {
            // The passes expect axes of length 1 at right angles, whatever the scale of a parent does
            m_Forward = glm::normalize(glm::vec3(world[2]));
            m_Right = glm::normalize(glm::cross(m_Forward, glm::vec3(world[1])));
            m_Up = glm::cross(m_Right, m_Forward);
        }
        RecalculateViewMatrix();
    }

    void Camera::SetFOV(float fov)
    {
        m_FOV = glm::clamp(fov, 10.0f, 120.0f);
        RecalculateProjectionMatrix();
    }

    void Camera::SetAspectRatio(float aspectRatio)
    {
        m_AspectRatio = aspectRatio;
        RecalculateProjectionMatrix();
    }

    void Camera::Move(const glm::vec3& offset)
    {
        m_Position += offset;
        RecalculateViewMatrix();
    }

    void Camera::MoveForward(float amount)
    {
        m_Position += m_Forward * amount;
        RecalculateViewMatrix();
    }

    void Camera::MoveRight(float amount)
    {
        m_Position += m_Right * amount;
        RecalculateViewMatrix();
    }

    void Camera::MoveUp(float amount)
    {
        m_Position += m_Up * amount;
        RecalculateViewMatrix();
    }

    void Camera::RecalculateViewMatrix()
    {
        m_ViewMatrix = glm::lookAt(m_Position, m_Position + m_Forward, m_Up);
    }

    void Camera::RecalculateProjectionMatrix()
    {
        m_ProjectionMatrix = glm::perspective(
            glm::radians(m_FOV),
            m_AspectRatio,
            m_NearPlane,
            m_FarPlane
        );
    }

}  // namespace VizEngine

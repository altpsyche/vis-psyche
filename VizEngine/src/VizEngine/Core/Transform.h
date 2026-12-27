// VizEngine/src/VizEngine/Core/Transform.h
// Chapter 13: Transform and Mesh — Position/Rotation/Scale struct with GetModelMatrix().
// Chapter 53: Systems Architecture — relative to the parent. FromMatrix() and a comparison.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include "gtc/matrix_transform.hpp"
#include <cmath>

namespace VizEngine
{
    struct VizEngine_API Transform
    {
        glm::vec3 Position = glm::vec3(0.0f);
        glm::vec3 Rotation = glm::vec3(0.0f);  // Euler angles in radians
        glm::vec3 Scale = glm::vec3(1.0f);

        Transform() = default;

        Transform(const glm::vec3& position)
            : Position(position) {}

        Transform(const glm::vec3& position, const glm::vec3& rotation)
            : Position(position), Rotation(rotation) {}

        Transform(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scale)
            : Position(position), Rotation(rotation), Scale(scale) {}

        glm::mat4 GetModelMatrix() const
        {
            glm::mat4 model = glm::mat4(1.0f);

            // A vertex is scaled first, then rotated, then translated (read the calls bottom to top).
            // Among the rotations, roll (z) comes first, then pitch (x), then yaw (y)
            model = glm::translate(model, Position);
            model = glm::rotate(model, Rotation.y, glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::rotate(model, Rotation.x, glm::vec3(1.0f, 0.0f, 0.0f));
            model = glm::rotate(model, Rotation.z, glm::vec3(0.0f, 0.0f, 1.0f));
            model = glm::scale(model, Scale);

            return model;
        }

        void SetRotationDegrees(const glm::vec3& degrees)
        {
            Rotation = glm::radians(degrees);
        }

        glm::vec3 GetRotationDegrees() const
        {
            return glm::degrees(Rotation);
        }

        // The opposite of GetModelMatrix() (Chapter 53).
        // A Transform cannot store shear, which a turned object below an unevenly scaled parent has
        static Transform FromMatrix(const glm::mat4& matrix)
        {
            Transform result;
            result.Position = glm::vec3(matrix[3]);

            // Each column is an axis of the object. Its length is the scale
            glm::mat3 axes(matrix);
            result.Scale = glm::vec3(glm::length(axes[0]), glm::length(axes[1]), glm::length(axes[2]));
            if (glm::determinant(axes) < 0.0f)
                result.Scale.x = -result.Scale.x;  // Mirrored
            if (result.Scale.x == 0.0f || result.Scale.y == 0.0f || result.Scale.z == 0.0f)
                return result;  // A flat object has no rotation that we could read

            for (int i = 0; i < 3; i++)
                axes[i] /= result.Scale[i];

            // The z axis shows yaw and pitch. The other two show the roll
            const float cosPitch = glm::length(glm::vec2(axes[2].x, axes[2].z));
            result.Rotation.x = std::atan2(-axes[2].y, cosPitch);
            if (cosPitch > 1e-4f)
            {
                result.Rotation.y = std::atan2(axes[2].x, axes[2].z);
                result.Rotation.z = std::atan2(axes[0].y, axes[1].y);
            }
            else
            {
                // Straight up or down, yaw and roll turn around the same axis. Give it all to yaw
                result.Rotation.y = std::atan2(-axes[0].z, axes[0].x);
            }
            return result;
        }

        bool operator==(const Transform&) const = default;
    };

}  // namespace VizEngine

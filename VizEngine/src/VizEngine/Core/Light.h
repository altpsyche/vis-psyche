// VizEngine/src/VizEngine/Core/Light.h
// Chapter 17: Lighting — DirectionalLight struct for Blinn-Phong shading.
// Chapter 37: PBR Implementation — one color for the sun. Ambient and Specular removed.
// Chapter 44: Light Management & SSBOs — PointLight struct with a position, a color and attenuation factors.
// Chapter 46: Forward+ Rendering — PointLight has a range, beyond which it adds nothing.
// Chapter 52: Core Components — both are components. PointLight takes its position from a Transform.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <algorithm>
#include <cmath>

namespace VizEngine
{
    struct VizEngine_API DirectionalLight
    {
        glm::vec3 Direction = glm::vec3(-0.2f, -1.0f, -0.3f);

        glm::vec3 Diffuse  = glm::vec3(0.8f, 0.8f, 0.8f);

        DirectionalLight() = default;

        DirectionalLight(const glm::vec3& direction)
            : Direction(glm::normalize(direction)) {}

        DirectionalLight(const glm::vec3& direction, const glm::vec3& color)
            : Direction(glm::normalize(direction))
            , Diffuse(color) {}

        glm::vec3 GetDirection() const { return glm::normalize(Direction); }
    };

    // Chapter 44: a light that shines from one position in all directions
    struct VizEngine_API PointLight
    {
        glm::vec3 Diffuse  = glm::vec3(0.8f, 0.8f, 0.8f);

        // Attenuation: 1 / (Constant + Linear * d + Quadratic * d^2) at the distance d
        float Constant  = 1.0f;
        float Linear    = 0.09f;
        float Quadratic = 0.032f;

        // Distance at which the light has faded to nothing (Chapter 46).
        // 0 = derive it from the brightness and the attenuation factors
        float Range = 0.0f;

        // Range for the shader: the explicit one, or the distance where the light drops below 0.01
        float GetRange() const
        {
            if (Range > 0.0f) return Range;

            const float brightness = std::max({ Diffuse.r, Diffuse.g, Diffuse.b });
            if (brightness <= 0.0f) return 0.0f;

            // Solve Constant + Linear * d + Quadratic * d^2 = brightness / 0.01 for d
            const float c = Constant - brightness / 0.01f;
            if (c >= 0.0f) return 0.0f;
            if (Quadratic > 0.0f)
                return (-Linear + std::sqrt(Linear * Linear - 4.0f * Quadratic * c)) / (2.0f * Quadratic);
            if (Linear > 0.0f)
                return -c / Linear;
            return 1.0e6f;  // No falloff at all: reaches everything
        }
    };

}  // namespace VizEngine

// VizEngine/src/VizEngine/Core/Light.h
// Chapter 17: Lighting — DirectionalLight and PointLight structs for Blinn-Phong shading.
// Chapter 44: Light Management & SSBOs — PointLight constructor from position and color added.
// Chapter 46: Forward+ Rendering — PointLight has a range, beyond which it adds nothing.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <algorithm>
#include <cmath>

namespace VizEngine
{
	/**
	 * DirectionalLight represents a light source infinitely far away (like the sun).
	 * All rays are parallel, coming from a single direction.
	 */
	struct DirectionalLight
	{
		glm::vec3 Direction = glm::vec3(-0.2f, -1.0f, -0.3f);  // Direction light is traveling
		
		glm::vec3 Ambient  = glm::vec3(0.2f, 0.2f, 0.2f);      // Base illumination
		glm::vec3 Diffuse  = glm::vec3(0.8f, 0.8f, 0.8f);      // Main light color
		glm::vec3 Specular = glm::vec3(1.0f, 1.0f, 1.0f);      // Highlight color

		DirectionalLight() = default;

		DirectionalLight(const glm::vec3& direction)
			: Direction(glm::normalize(direction)) {}

		DirectionalLight(const glm::vec3& direction, const glm::vec3& color)
			: Direction(glm::normalize(direction))
			, Ambient(color * 0.2f)
			, Diffuse(color * 0.8f)
			, Specular(color) {}

		// Get normalized direction (for shader)
		glm::vec3 GetDirection() const { return glm::normalize(Direction); }
	};

	/**
	 * PointLight represents a light source at a specific position that radiates in all directions.
	 * Intensity falls off with distance (attenuation).
	 */
	struct PointLight
	{
		glm::vec3 Position = glm::vec3(0.0f, 5.0f, 0.0f);
		
		glm::vec3 Ambient  = glm::vec3(0.1f, 0.1f, 0.1f);
		glm::vec3 Diffuse  = glm::vec3(0.8f, 0.8f, 0.8f);
		glm::vec3 Specular = glm::vec3(1.0f, 1.0f, 1.0f);

		// Attenuation factors (how light falls off with distance)
		float Constant  = 1.0f;
		float Linear    = 0.09f;
		float Quadratic = 0.032f;

		// Distance at which the light has faded to nothing (Chapter 46).
		// 0 = derive it from the brightness and the attenuation factors
		float Range = 0.0f;

		PointLight() = default;

		PointLight(const glm::vec3& position)
			: Position(position) {}

		PointLight(const glm::vec3& position, const glm::vec3& color)
			: Position(position)
			, Ambient(color * 0.1f)
			, Diffuse(color * 0.8f)
			, Specular(color) {}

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

}


// VizEngine/src/VizEngine/Core/Triangles.h
// Chapter 71e: Placing — the triangles of a mesh in main memory, for rays.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"

#include <optional>
#include <vector>

namespace VizEngine
{
	struct Vertex;

	struct TriangleHit
	{
		float Distance = 0.0f;  // In lengths of the direction of the ray
		glm::vec3 Normal = glm::vec3(0.0f, 1.0f, 0.0f);  // Of the flat triangle, length 1
	};

	/**
	 * The graphics card has the vertices, but it does not answer in the same frame. So the processor keeps a copy,
	 * of the positions only.
	 */
	struct VizEngine_API Triangles
	{
		std::vector<glm::vec3> Points;
		std::vector<unsigned int> Indices;  // Three for each triangle

		static Triangles FromVertices(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);

		/** The first triangle on the way, from both sides. The direction can have any length. */
		std::optional<TriangleHit> Meet(const glm::vec3& origin, const glm::vec3& direction) const;
	};
}

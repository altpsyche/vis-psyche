// VizEngine/src/VizEngine/Core/Triangles.cpp

#include "Triangles.h"
#include "Mesh.h"

#include <algorithm>

namespace VizEngine
{
	Triangles Triangles::FromVertices(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
	{
		Triangles triangles;
		triangles.Points.reserve(vertices.size());
		for (const Vertex& vertex : vertices)
			triangles.Points.push_back(glm::vec3(vertex.Position));

		// The graphics card survives a wrong index in a file. We would read memory that is not ours
		triangles.Indices.reserve(indices.size());
		for (size_t i = 0; i + 2 < indices.size(); i += 3)
		{
			if (std::max({ indices[i], indices[i + 1], indices[i + 2] }) < vertices.size())
				triangles.Indices.insert(triangles.Indices.end(), { indices[i], indices[i + 1], indices[i + 2] });
		}
		return triangles;
	}

	std::optional<TriangleHit> Triangles::Meet(const glm::vec3& origin, const glm::vec3& direction) const
	{
		std::optional<TriangleHit> best;
		for (size_t i = 0; i < Indices.size(); i += 3)
		{
			// Each point of the triangle is a + u * ab + v * ac. We look for the u and v that are on the ray
			const glm::vec3& a = Points[Indices[i]];
			const glm::vec3 ab = Points[Indices[i + 1]] - a, ac = Points[Indices[i + 2]] - a;
			const glm::vec3 across = glm::cross(direction, ac);
			const float slope = glm::dot(ab, across);
			if (slope == 0.0f) continue;  // Parallel to the ray, or without an area

			const glm::vec3 way = origin - a;
			const float u = glm::dot(way, across) / slope;
			if (u < 0.0f || u > 1.0f) continue;
			const glm::vec3 other = glm::cross(way, ab);
			const float v = glm::dot(direction, other) / slope;
			if (v < 0.0f || u + v > 1.0f) continue;
			const float distance = glm::dot(ac, other) / slope;
			if (distance >= 0.0f && (!best || distance < best->Distance))
				best = TriangleHit{ distance, glm::cross(ab, ac) };
		}
		if (best)
			best->Normal = glm::normalize(best->Normal);
		return best;
	}
}

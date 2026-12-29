// VizEngine/src/VizEngine/Core/Bounds.cpp

#include "Bounds.h"
#include "Mesh.h"
#include "gtc/matrix_transform.hpp"

namespace VizEngine
{
	Bounds Bounds::FromVertices(const std::vector<Vertex>& vertices)
	{
		if (vertices.empty()) return {};

		glm::vec3 min(vertices[0].Position);
		glm::vec3 max = min;
		for (const Vertex& vertex : vertices)
		{
			min = glm::min(min, glm::vec3(vertex.Position));
			max = glm::max(max, glm::vec3(vertex.Position));
		}
		return { (min + max) * 0.5f, (max - min) * 0.5f };
	}

	Bounds Bounds::GetWorldBox(const glm::mat4& world) const
	{
		// How far the three sides of the turned box reach along each axis of the world
		const glm::mat3 sides(world);
		return { glm::vec3(world * glm::vec4(Center, 1.0f)),
			glm::abs(sides[0]) * HalfSize.x + glm::abs(sides[1]) * HalfSize.y + glm::abs(sides[2]) * HalfSize.z };
	}

	Bounds Bounds::Join(const Bounds& a, const Bounds& b)
	{
		const glm::vec3 min = glm::min(a.Center - a.HalfSize, b.Center - b.HalfSize);
		const glm::vec3 max = glm::max(a.Center + a.HalfSize, b.Center + b.HalfSize);
		return { (min + max) * 0.5f, (max - min) * 0.5f };
	}

	glm::mat4 Bounds::GetMatrix(const glm::mat4& world) const
	{
		return glm::scale(glm::translate(world, Center), HalfSize * 2.0f);
	}

	Frustum::Frustum(const glm::mat4& viewProjection, bool hasNearPlane)
	{
		// A point is inside if -w <= x <= w, and the same for y and z. Each of these is a sum of two
		// rows of the matrix. glm stores columns, so transpose first
		const glm::mat4 rows = glm::transpose(viewProjection);
		for (int i = 0; i < 3; i++)
		{
			m_Planes[i * 2] = rows[3] + rows[i];
			m_Planes[i * 2 + 1] = rows[3] - rows[i];
		}

		if (!hasNearPlane)
			m_Planes[4] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);  // Every point is inside
	}

	bool Frustum::Intersects(const Bounds& bounds, const glm::mat4& world) const
	{
		const glm::vec4 center = world * glm::vec4(bounds.Center, 1.0f);

		// From the center to three sides of the box, in the world
		const glm::vec3 x = glm::vec3(world[0]) * bounds.HalfSize.x;
		const glm::vec3 y = glm::vec3(world[1]) * bounds.HalfSize.y;
		const glm::vec3 z = glm::vec3(world[2]) * bounds.HalfSize.z;

		for (const glm::vec4& plane : m_Planes)
		{
			// How far the box reaches towards the plane. The planes have no unit length, but both
			// numbers contain the same factor
			const glm::vec3 normal(plane);
			const float reach = glm::abs(glm::dot(normal, x)) + glm::abs(glm::dot(normal, y)) + glm::abs(glm::dot(normal, z));

			// Written so that a broken matrix (NaN) counts as inside
			if (glm::dot(plane, center) < -reach) return false;
		}
		return true;
	}
}

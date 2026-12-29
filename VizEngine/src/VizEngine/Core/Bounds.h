// VizEngine/src/VizEngine/Core/Bounds.h
// Chapter 62: Bounds and Frustum Culling — the box around a mesh, and the volume that a camera sees.
// Chapter 71: Selecting in the Viewport — a box around several objects.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <vector>

namespace VizEngine
{
	struct Vertex;

	/**
	 * The smallest box around a mesh, along the axes of the mesh. It turns with its object.
	 */
	struct VizEngine_API Bounds
	{
		glm::vec3 Center = glm::vec3(0.0f);
		glm::vec3 HalfSize = glm::vec3(0.0f);

		static Bounds FromVertices(const std::vector<Vertex>& vertices);

		/** A box along the axes of the world, around the one of an object (Chapter 71). */
		Bounds GetWorldBox(const glm::mat4& world) const;

		/** The smallest box around both (Chapter 71). */
		static Bounds Join(const Bounds& a, const Bounds& b);

		/** Moves the cube of DebugDraw::Box() onto the box of an object. */
		glm::mat4 GetMatrix(const glm::mat4& world) const;
	};

	/**
	 * Six planes around everything that a camera or a shadow map sees.
	 */
	class VizEngine_API Frustum
	{
	public:
		/**
		 * @param hasNearPlane False to count what is in front of the near plane as inside
		 */
		explicit Frustum(const glm::mat4& viewProjection, bool hasNearPlane = true);

		/**
		 * False only if the box is completely outside. A few boxes near the corners count as inside
		 * although they are not. They cost a draw call, but never a hole in the picture.
		 */
		bool Intersects(const Bounds& bounds, const glm::mat4& world) const;

	private:
		glm::vec4 m_Planes[6];  // dot(plane, vec4(point, 1)) is positive inside
	};
}

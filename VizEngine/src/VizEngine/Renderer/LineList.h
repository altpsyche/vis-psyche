// VizEngine/src/VizEngine/Renderer/LineList.h
// Chapter 71b: Viewport Helpers — the lines and shapes of Chapter 61 in a list that can belong to somebody.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <vector>

namespace VizEngine
{
	// Must match Line in debug_line.shader. Only vec4, so C++ and std430 agree about the padding
	struct DebugLine
	{
		glm::vec4 From;  // World space, w = 1
		glm::vec4 To;
		glm::vec4 Color;
	};

	/**
	 * DebugDraw has one for all pictures, and each RenderView has one of its own. Works without OpenGL.
	 */
	class VizEngine_API LineList
	{
	public:
		void Line(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color);

		/** A line with a tip at its end. */
		void Arrow(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color);

		/** The cube from -0.5 to 0.5, moved by the matrix. The matrix can also be a projection. */
		void Box(const glm::mat4& matrix, const glm::vec4& color);

		/** Three circles around the center. */
		void Sphere(const glm::vec3& center, float radius, const glm::vec4& color);

		/** Everything that a camera or a shadow map with this matrix sees. */
		void Frustum(const glm::mat4& viewProjection, const glm::vec4& color);

		/** X in red, Y in green, Z in blue. The scale of the matrix has no effect. */
		void Axes(const glm::mat4& matrix, float length = 1.0f);

		/** The lines of another list too. */
		void Add(const LineList& other);

		const std::vector<DebugLine>& GetLines() const { return m_Lines; }
		void Clear() { m_Lines.clear(); }

	private:
		std::vector<DebugLine> m_Lines;
	};
}

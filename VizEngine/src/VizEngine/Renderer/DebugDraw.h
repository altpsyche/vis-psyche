// VizEngine/src/VizEngine/Renderer/DebugDraw.h
// Chapter 61: Debug Drawing — lines and shapes that are in the picture for one frame.
// Chapter 63b: Fixed Time Step — lines from a fixed step stay until the next one.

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
	 * Collects lines from anywhere in the program. SceneRenderer draws them on top of the finished picture.
	 *
	 * A line exists for one frame. Whoever wants to see it for longer draws it in every frame,
	 * so nobody has to delete it. Works without OpenGL.
	 *
	 * A line from a fixed step stays until the next step, because most frames may have none (Chapter 63b).
	 */
	class VizEngine_API DebugDraw
	{
	public:
		static void Line(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color);

		/** A line with a tip at its end. */
		static void Arrow(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color);

		/** The cube from -0.5 to 0.5, moved by the matrix. The matrix can also be a projection. */
		static void Box(const glm::mat4& matrix, const glm::vec4& color);

		/** Three circles around the center. */
		static void Sphere(const glm::vec3& center, float radius, const glm::vec4& color);

		/** Everything that a camera or a shadow map with this matrix sees. */
		static void Frustum(const glm::mat4& viewProjection, const glm::vec4& color);

		/** X in red, Y in green, Z in blue. The scale of the matrix has no effect. */
		static void Axes(const glm::mat4& matrix, float length = 1.0f);

		static const std::vector<DebugLine>& GetLines();

		/** Engine::Run() calls this when the picture is drawn (Chapter 65b). */
		static void Clear();

		/** Engine::Run() calls this before each fixed step. Forgets the lines of the last one (Chapter 63b). */
		static void BeginStep();

		/** Engine::Run() calls this in every frame, after the last step or without one. */
		static void EndSteps();
	};
}

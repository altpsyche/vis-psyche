// VizEngine/src/VizEngine/Renderer/DebugDraw.cpp

#include "DebugDraw.h"

#include "gtc/constants.hpp"
#include "gtc/matrix_transform.hpp"
#include <cmath>

namespace VizEngine
{
	static std::vector<DebugLine> s_Lines;
	static std::vector<DebugLine> s_StepLines;  // Of the last fixed step (Chapter 63b)
	static bool s_IsInStep = false;

	void DebugDraw::Line(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color)
	{
		(s_IsInStep ? s_StepLines : s_Lines).push_back({ glm::vec4(from, 1.0f), glm::vec4(to, 1.0f), color });
	}

	void DebugDraw::Arrow(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color)
	{
		const float length = glm::length(to - from);
		if (length == 0.0f) return;

		// Two directions across the arrow. The helper must not be parallel to it
		const glm::vec3 forward = (to - from) / length;
		const glm::vec3 helper = std::abs(forward.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
		const glm::vec3 right = glm::normalize(glm::cross(forward, helper));
		const glm::vec3 up = glm::cross(right, forward);

		Line(from, to, color);
		const float tip = 0.1f * length;
		for (const glm::vec3& side : { right, -right, up, -up })
			Line(to, to + (0.5f * side - forward) * tip, color);
	}

	void DebugDraw::Box(const glm::mat4& matrix, const glm::vec4& color)
	{
		// Bit 0 of the number of a corner is its x, bit 1 its y, bit 2 its z
		glm::vec3 corners[8];
		for (int i = 0; i < 8; i++)
		{
			const glm::vec4 corner = matrix * glm::vec4((i & 1) - 0.5f, ((i >> 1) & 1) - 0.5f, ((i >> 2) & 1) - 0.5f, 1.0f);
			corners[i] = glm::vec3(corner) / corner.w;  // Only a projection has a w that is not 1
		}

		// An edge connects two corners that differ in one bit
		for (int i = 0; i < 8; i++)
		{
			for (int bit : { 1, 2, 4 })
			{
				if (!(i & bit))
					Line(corners[i], corners[i | bit], color);
			}
		}
	}

	void DebugDraw::Sphere(const glm::vec3& center, float radius, const glm::vec4& color)
	{
		const int parts = 32;
		for (int i = 0; i < parts; i++)
		{
			const float angle = i * glm::two_pi<float>() / parts;
			const float next = (i + 1) * glm::two_pi<float>() / parts;
			const glm::vec2 a = radius * glm::vec2(std::cos(angle), std::sin(angle));
			const glm::vec2 b = radius * glm::vec2(std::cos(next), std::sin(next));

			Line(center + glm::vec3(a.x, a.y, 0.0f), center + glm::vec3(b.x, b.y, 0.0f), color);
			Line(center + glm::vec3(a.x, 0.0f, a.y), center + glm::vec3(b.x, 0.0f, b.y), color);
			Line(center + glm::vec3(0.0f, a.x, a.y), center + glm::vec3(0.0f, b.x, b.y), color);
		}
	}

	void DebugDraw::Frustum(const glm::mat4& viewProjection, const glm::vec4& color)
	{
		// The matrix turns what is visible into a cube from -1 to 1. Its inverse goes the other way
		Box(glm::inverse(viewProjection) * glm::scale(glm::mat4(1.0f), glm::vec3(2.0f)), color);
	}

	void DebugDraw::Axes(const glm::mat4& matrix, float length)
	{
		const glm::vec3 center(matrix[3]);
		for (int i = 0; i < 3; i++)
		{
			const glm::vec3 axis(matrix[i]);
			if (glm::length(axis) == 0.0f) continue;  // Scale 0 leaves no direction

			glm::vec4 color(0.15f, 0.15f, 0.15f, 1.0f);
			color[i] = 1.0f;
			Line(center, center + glm::normalize(axis) * length, color);
		}
	}

	const std::vector<DebugLine>& DebugDraw::GetLines()
	{
		return s_Lines;
	}

	void DebugDraw::Clear()
	{
		s_Lines.clear();
	}

	void DebugDraw::BeginStep()
	{
		s_StepLines.clear();
		s_IsInStep = true;
	}

	void DebugDraw::EndSteps()
	{
		s_IsInStep = false;
		s_Lines.insert(s_Lines.end(), s_StepLines.begin(), s_StepLines.end());
	}
}

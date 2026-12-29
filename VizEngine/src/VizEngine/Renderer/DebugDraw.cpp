// VizEngine/src/VizEngine/Renderer/DebugDraw.cpp

#include "DebugDraw.h"

namespace VizEngine
{
	static LineList s_Lines;
	static LineList s_StepLines;  // Of the last fixed step (Chapter 63b)
	static bool s_IsInStep = false;

	static LineList& GetList() { return s_IsInStep ? s_StepLines : s_Lines; }

	void DebugDraw::Line(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color) { GetList().Line(from, to, color); }
	void DebugDraw::Arrow(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color) { GetList().Arrow(from, to, color); }
	void DebugDraw::Box(const glm::mat4& matrix, const glm::vec4& color) { GetList().Box(matrix, color); }
	void DebugDraw::Sphere(const glm::vec3& center, float radius, const glm::vec4& color) { GetList().Sphere(center, radius, color); }
	void DebugDraw::Frustum(const glm::mat4& viewProjection, const glm::vec4& color) { GetList().Frustum(viewProjection, color); }
	void DebugDraw::Axes(const glm::mat4& matrix, float length) { GetList().Axes(matrix, length); }

	const std::vector<DebugLine>& DebugDraw::GetLines()
	{
		return s_Lines.GetLines();
	}

	void DebugDraw::Clear()
	{
		s_Lines.Clear();
	}

	void DebugDraw::BeginStep()
	{
		s_StepLines.Clear();
		s_IsInStep = true;
	}

	void DebugDraw::EndSteps()
	{
		s_IsInStep = false;
		s_Lines.Add(s_StepLines);
	}
}

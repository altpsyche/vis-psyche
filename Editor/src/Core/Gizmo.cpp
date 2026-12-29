// Editor/src/Core/Gizmo.cpp

#include "Gizmo.h"
#include "Calculation.h"

#include <VizEngine/Core/FieldFile.h>

#include <gtc/constants.hpp>
#include <gtc/matrix_transform.hpp>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace Editor
{
	using VizEngine::Scene;
	using VizEngine::Transform;
	using Kind = GizmoHandle::Kind;

	// ----- Rays, lines and planes -----

	Ray GizmoView::GetRay(const glm::vec2& mouse) const
	{
		// The way of a vertex to the screen, backwards (Chapter 14)
		const glm::vec2 part = (mouse - Corner) / Size;
		const glm::vec4 end = glm::inverse(Camera.GetProjectionMatrix()) * glm::vec4(2.0f * part.x - 1.0f, 1.0f - 2.0f * part.y, 1.0f, 1.0f);
		const glm::mat3 toWorld = glm::transpose(glm::mat3(Camera.GetViewMatrix()));  // Only a rotation, so this is the inverse
		return { Camera.GetPosition(), glm::normalize(toWorld * (glm::vec3(end) / end.w)) };
	}

	std::optional<glm::vec2> GizmoView::ToScreen(const glm::vec3& point) const
	{
		const glm::vec4 clip = Camera.GetViewProjectionMatrix() * glm::vec4(point, 1.0f);
		if (clip.w < 1e-4f) return {};
		return Corner + Size * glm::vec2(0.5f + 0.5f * clip.x / clip.w, 0.5f - 0.5f * clip.y / clip.w);
	}

	float GizmoView::GetMetersPerPixel(const glm::vec3& point) const
	{
		const float depth = glm::dot(point - Camera.GetPosition(), Camera.GetForward());
		return 2.0f * depth * std::tan(0.5f * glm::radians(Camera.GetFOV())) / Size.y;
	}

	std::optional<float> MeetLine(const Ray& ray, const glm::vec3& point, const glm::vec3& direction)
	{
		// The shortest way between two lines is at a right angle to both
		const glm::vec3 between = ray.Origin - point;
		const float same = glm::dot(direction, ray.Direction);
		const float rest = 1.0f - same * same;
		if (rest < 1e-3f) return {};  // Less than 2 degrees
		const float onLine = (glm::dot(direction, between) - same * glm::dot(ray.Direction, between)) / rest;
		const float onRay = onLine * same - glm::dot(ray.Direction, between);
		if (onRay <= 0.0f) return {};
		return onLine;
	}

	std::optional<glm::vec3> MeetPlane(const Ray& ray, const glm::vec3& point, const glm::vec3& normal)
	{
		const float slope = glm::dot(ray.Direction, normal);
		if (std::abs(slope) < 0.02f) return {};  // About 1 degree
		const float distance = glm::dot(point - ray.Origin, normal) / slope;
		if (distance <= 0.0f) return {};
		return ray.Origin + distance * ray.Direction;
	}

	glm::vec3 GetClosestAngles(const glm::mat3& rotation, const glm::vec3& others)
	{
		glm::vec3 first = Transform::FromMatrix(glm::mat4(rotation)).Rotation;
		// Straight up or down, yaw and roll turn around the same axis. Then the roll stays as it is
		if (std::abs(rotation[2].y) > 1.0f - 1e-7f)
		{
			first.y += (first.x > 0.0f ? 1.0f : -1.0f) * (others.z - first.z);
			first.z = others.z;
		}
		// Look over the top, turn around and roll back: the same rotation again
		const float half = glm::pi<float>(), full = glm::two_pi<float>();
		glm::vec3 second(half - first.x, first.y + half, first.z + half);
		for (glm::vec3* angles : { &first, &second })
			*angles += full * glm::round((others - *angles) / full);

		glm::vec3 closest = glm::distance(first, others) <= glm::distance(second, others) ? first : second;
		for (int i = 0; i < 3; i++)
		{
			if (std::abs(closest[i] - others[i]) < 1e-5f)
				closest[i] = others[i];  // Only rounded
		}
		return closest;
	}

	// ----- Where the handles are -----

	static float Round(float value, float step)
	{
		return step > 0.0f ? std::round(value / step) * step : value;
	}

	// Nobody wants to read "-0.00" (Chapter 71e)
	static std::string ToText(float meters)
	{
		return fmt::format("{:.2f}", std::round(100.0f * meters) / 100.0f + 0.0f);
	}

	// The same way for the parent. Along its axes, a rounded 0 stays a 0, so the other two numbers do not change
	static glm::vec3 ToParent(const glm::mat3& toParent, const glm::vec3& way)
	{
		glm::vec3 result = toParent * way;
		const float smallest = 1e-6f * glm::length(result);
		for (int i = 0; i < 3; i++)
		{
			if (std::abs(result[i]) < smallest)
				result[i] = 0.0f;
		}
		return result;
	}

	// Without scale, which would bring shear into the angles (Chapter 53)
	static glm::mat3 GetWorldAxes(const Scene& scene, entt::entity entity)
	{
		glm::mat3 axes(1.0f);
		for (; entity != entt::null; entity = scene.GetParent(entity))
		{
			if (const auto* transform = scene.GetRegistry().try_get<Transform>(entity))
				axes = glm::mat3(Transform(glm::vec3(0.0f), transform->Rotation).GetModelMatrix()) * axes;
		}
		return axes;
	}

	void Gizmo::Update(const Scene& scene, const Selection& selection, const entt::sparse_set& hidden, const GizmoView& view)
	{
		m_View = view;
		m_Shapes.clear();
		const entt::registry& registry = scene.GetRegistry();
		const auto isUsable = [&](entt::entity entity)
		{
			return registry.valid(entity) && registry.all_of<Transform>(entity) && !hidden.contains(entity);
		};

		std::vector<Target> targets;
		for (entt::entity entity : selection.GetOutermost(scene))
		{
			if (!isUsable(entity)) continue;
			const entt::entity parent = scene.GetParent(entity);
			const glm::mat3 parentWorld = parent != entt::null ? glm::mat3(scene.ComputeWorldMatrix(parent)) : glm::mat3(1.0f);
			if (std::abs(glm::determinant(parentWorld)) < 1e-20f) continue;  // A scale of 0. There is no way back
			targets.push_back({ entity, registry.get<Transform>(entity), glm::vec3(scene.ComputeWorldMatrix(entity)[3]),
				GetWorldAxes(scene, entity), glm::inverse(parentWorld), GetWorldAxes(scene, parent),
				registry.get<Transform>(entity).Rotation });
		}
		if (targets.empty())
		{
			m_Dragged.reset();
			return;
		}

		const entt::entity main = isUsable(selection.GetMain()) ? selection.GetMain() : targets.back().Entity;
		m_Now.OwnAxes = GetWorldAxes(scene, main);
		m_Now.Axes = Options.Axes == GizmoOptions::Own ? m_Now.OwnAxes : glm::mat3(1.0f);
		m_Now.Middle = glm::vec3(scene.ComputeWorldMatrix(main)[3]);
		if (Options.Middle == GizmoOptions::Common)
		{
			m_Now.Middle = glm::vec3(0.0f);
			for (const Target& target : targets)
				m_Now.Middle += target.Place;
			m_Now.Middle /= static_cast<float>(targets.size());
		}
		m_Now.Size = Options.Size * view.GetMetersPerPixel(m_Now.Middle);
		if (!m_Dragged)
		{
			m_Start = m_Now;
			m_Targets = std::move(targets);
		}
		if (m_Now.Size > 0.0f)
			AddShapes();
	}

	// Of a line from a to b, on the screen. More than 0: to the right
	static float GetSide(const glm::vec2& point, const glm::vec2& a, const glm::vec2& b)
	{
		return (b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x);
	}

	void Gizmo::AddShape(const GizmoHandle& handle, const std::vector<glm::vec3>& line, const std::vector<glm::vec3>& area, float opacity)
	{
		if (m_Dragged == handle)
			opacity = 1.0f;  // The user holds it
		if (opacity <= 0.0f) return;
		GizmoShape shape{ handle, {}, {}, opacity };
		for (auto [from, to] : { std::pair{ &line, &shape.Line }, std::pair{ &area, &shape.Area } })
		{
			for (const glm::vec3& point : *from)
			{
				const auto place = m_View.ToScreen(point);
				if (!place) return;
				to->push_back(*place);
			}
		}
		// The order depends on the side from which we see it. ImGui needs the same one for soft edges
		if (shape.Area.size() > 2 && GetSide(shape.Area[2], shape.Area[0], shape.Area[1]) < 0.0f)
			std::reverse(shape.Area.begin(), shape.Area.end());
		m_Shapes.push_back(std::move(shape));
	}

	// Only the half towards us, or the back would hide the front. From straight above, it is the whole ring
	std::vector<glm::vec3> Gizmo::GetRing(const glm::vec3& normal, float radius) const
	{
		const glm::vec3 toEye = glm::normalize(m_View.Camera.GetPosition() - m_Now.Middle);
		glm::vec3 front = toEye - glm::dot(toEye, normal) * normal;
		const float tilt = glm::length(front);
		front = tilt > 1e-3f ? front / tilt
			: glm::normalize(glm::cross(normal, std::abs(normal.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f)));
		const glm::vec3 side = glm::cross(normal, front);
		const float end = tilt > 0.1f ? std::acos(-0.1f / tilt) : glm::pi<float>();

		std::vector<glm::vec3> points;
		constexpr int count = 64;
		for (int i = 0; i <= count; i++)
		{
			const float angle = end * (2.0f * i / count - 1.0f);
			points.push_back(m_Now.Middle + radius * (std::cos(angle) * front + std::sin(angle) * side));
		}
		return points;
	}

	void Gizmo::AddShapes()
	{
		const int tool = Options.Tool;
		const bool isAll = tool == GizmoOptions::All;
		const bool isMoving = tool == GizmoOptions::Move || isAll;
		const bool isTurning = tool == GizmoOptions::Turn || isAll;
		const bool isScaling = tool == GizmoOptions::Scale || isAll;

		const glm::vec3 middle = m_Now.Middle;
		const float size = m_Now.Size;
		const glm::vec3 toEye = glm::normalize(m_View.Camera.GetPosition() - middle);
		const glm::vec3 right = size * m_View.Camera.GetRight(), up = size * m_View.Camera.GetUp();
		const auto getSquare = [&](const glm::vec3& place, float half)
		{
			return std::vector<glm::vec3>{ place - half * right - half * up, place + half * right - half * up,
				place + half * right + half * up, place - half * right + half * up };
		};
		// Gone at 10 degrees, where one pixel is many meters. Whole at 20 degrees
		const auto getOpacity = [](float sine) { return glm::smoothstep(0.17f, 0.34f, sine); };

		if (isMoving && Options.Surfaces)
			AddShape({ Kind::MoveView }, {}, getSquare(middle, 0.08f));  // Also with all tools (Chapter 71e)
		else if (isScaling)
			AddShape({ Kind::ScaleAll }, {}, getSquare(middle, 0.08f));
		else if (isMoving)
			AddShape({ Kind::MoveView }, {}, getSquare(middle, 0.08f));

		for (int i = 0; i < 3 && isMoving; i++)
		{
			const glm::vec3 a = size * m_Now.Axes[(i + 1) % 3], b = size * m_Now.Axes[(i + 2) % 3];
			const float from = 0.3f, to = 0.5f;
			AddShape({ Kind::MovePlane, i }, {}, { middle + from * a + from * b, middle + to * a + from * b, middle + to * a + to * b,
				middle + from * a + to * b }, getOpacity(std::abs(glm::dot(toEye, m_Now.Axes[i]))));
		}

		// With all tools, the arrows end outside of the rings, and the boxes inside
		const float arrow = isAll ? 1.35f : 1.0f, box = isAll ? 0.75f : 1.0f;
		for (int i = 0; i < 3 && isMoving; i++)
		{
			const glm::vec3 axis = size * m_Now.Axes[i];
			const glm::vec3 neck = middle + (arrow - 0.2f) * axis;
			const glm::vec3 across = glm::cross(m_Now.Axes[i], toEye);
			const float sine = glm::length(across);
			const glm::vec3 width = sine > 0.0f ? 0.07f * size / sine * across : glm::vec3(0.0f);
			AddShape({ Kind::MoveAxis, i }, { middle + 0.15f * axis, neck }, { neck - width, middle + arrow * axis, neck + width }, getOpacity(sine));
		}
		for (int i = 0; i < 3 && isScaling; i++)
		{
			const glm::vec3 end = middle + box * size * m_Now.OwnAxes[i];
			AddShape({ Kind::ScaleAxis, i }, { middle + 0.15f * size * m_Now.OwnAxes[i], end }, getSquare(end, 0.06f),
				getOpacity(glm::length(glm::cross(m_Now.OwnAxes[i], toEye))));
		}
		for (int i = 0; i < 3 && isTurning; i++)
			AddShape({ Kind::TurnAxis, i }, GetRing(m_Now.Axes[i], size), {});
		if (isTurning && !isAll)
			AddShape({ Kind::TurnView }, GetRing(toEye, 1.2f * size), {});
	}

	// ----- Below the mouse -----

	static float GetDistance(const glm::vec2& point, const glm::vec2& a, const glm::vec2& b)
	{
		const glm::vec2 line = b - a;
		const float length = glm::dot(line, line);
		const float part = length > 0.0f ? glm::clamp(glm::dot(point - a, line) / length, 0.0f, 1.0f) : 0.0f;
		return glm::distance(point, a + part * line);
	}

	// Of a shape without dents: the point is to the right of all edges
	static bool IsInside(const glm::vec2& point, const std::vector<glm::vec2>& area)
	{
		for (size_t i = 0; i < area.size(); i++)
		{
			if (GetSide(point, area[i], area[(i + 1) % area.size()]) <= 0.0f) return false;
		}
		return !area.empty();
	}

	std::optional<GizmoHandle> Gizmo::Find(const glm::vec2& mouse) const
	{
		std::optional<GizmoHandle> found;
		float best = 6.0f + 0.5f * Options.Thickness;  // Nobody hits a thin line exactly
		for (const GizmoShape& shape : m_Shapes)
		{
			if (IsInside(mouse, shape.Area)) return shape.Handle;
			for (size_t i = 1; i < shape.Line.size(); i++)
			{
				if (const float distance = GetDistance(mouse, shape.Line[i - 1], shape.Line[i]); distance < best)
				{
					best = distance;
					found = shape.Handle;
				}
			}
		}
		return found;
	}

	// ----- Dragging -----

	void Gizmo::Begin(const GizmoHandle& handle, const glm::vec2& mouse, std::vector<glm::vec3> corners)
	{
		const Ray ray = m_View.GetRay(mouse);
		const glm::vec3 toEye = glm::normalize(m_View.Camera.GetPosition() - m_Start.Middle);
		m_StartMouse = mouse;
		m_Numbers.clear();
		m_LastAngle = m_Angle = m_ShownAngle = 0.0f;
		m_Typed = {};  // Chapter 71e
		m_Corners = std::move(corners);
		m_PixelsPerRadian = glm::vec2(0.0f);

		std::optional<glm::vec3> point;
		switch (handle.What)
		{
			case Kind::MoveAxis:
			case Kind::ScaleAxis:
			{
				const glm::vec3 axis = (handle.What == Kind::MoveAxis ? m_Start.Axes : m_Start.OwnAxes)[handle.Axis];
				if (const auto way = MeetLine(ray, m_Start.Middle, axis))
					point = m_Start.Middle + *way * axis;
				break;
			}
			case Kind::MovePlane:
			case Kind::MoveView:
				m_Normal = handle.What == Kind::MovePlane ? m_Start.Axes[handle.Axis] : m_View.Camera.GetForward();
				point = MeetPlane(ray, m_Start.Middle, m_Normal);
				break;
			case Kind::TurnAxis:
			case Kind::TurnView:
			{
				m_Normal = handle.What == Kind::TurnAxis ? m_Start.Axes[handle.Axis] : toEye;
				if (std::abs(glm::dot(m_Normal, toEye)) >= 0.25f)
				{
					point = MeetPlane(ray, m_Start.Middle, m_Normal);
					break;
				}
				// Almost from the side, the ring is a line on the screen. Then the way along this line counts
				float best = 0.0f;
				for (const glm::vec3& place : GetRing(m_Normal, m_Start.Size))
				{
					const auto pixel = m_View.ToScreen(place);
					if (!pixel || (point && glm::distance(*pixel, mouse) >= best)) continue;
					best = glm::distance(*pixel, mouse);
					point = place;
				}
				if (!point) break;
				const float little = 0.01f;  // Radians
				const auto from = m_View.ToScreen(*point);
				const auto to = m_View.ToScreen(*point + little * glm::cross(m_Normal, *point - m_Start.Middle));
				if (to)
					m_PixelsPerRadian = (*to - *from) / little;
				break;
			}
			case Kind::ScaleAll:
				point = m_Start.Middle;
				break;
		}
		if (!point) return;
		m_StartPoint = *point;
		m_Dragged = handle;
		const std::array<bool, 3> isFree = GetFreeAxes();
		m_TypedAxis = static_cast<int>(std::find(isFree.begin(), isFree.end(), true) - isFree.begin());  // Chapter 71e
	}

	void Gizmo::Write(Scene& scene, const Target& target, const Transform& value) const
	{
		entt::registry& registry = scene.GetRegistry();
		if (registry.valid(target.Entity) && registry.all_of<Transform>(target.Entity))
			registry.get<Transform>(target.Entity) = value;
	}

	void Gizmo::Cancel(Scene& scene)
	{
		for (const Target& target : m_Targets)
			Write(scene, target, target.Start);
		End();
	}

	void Gizmo::Drag(Scene& scene, const GizmoView& view, const glm::vec2& mouse, bool useSteps, const std::optional<Surface>& surface)
	{
		if (!m_Dragged || (mouse == m_StartMouse && m_Numbers.empty() && !IsTyping())) return;  // A click alone changes nothing
		m_View = view;
		const Ray ray = view.GetRay(mouse);
		if (NeedsSurface())  // Chapter 71e
		{
			if (surface)
				DragOnSurface(scene, *surface, useSteps);
			return;
		}
		switch (m_Dragged->What)
		{
			case Kind::MoveAxis:
			case Kind::MovePlane:
			case Kind::MoveView:
				return DragWay(scene, ray, useSteps);
			case Kind::TurnAxis:
			case Kind::TurnView:
				return DragAngle(scene, ray, mouse, useSteps);
			case Kind::ScaleAxis:
			case Kind::ScaleAll:
				return DragFactor(scene, ray, mouse, useSteps);
		}
	}

	void Gizmo::DragWay(Scene& scene, const Ray& ray, bool useSteps)
	{
		// Along each axis of the handles. If the ray does not meet them, the last good place stays
		const glm::mat3 toAxes = glm::transpose(m_Start.Axes);
		const int axis = m_Dragged->Axis;
		const std::array<bool, 3> isFree = GetFreeAxes();
		glm::vec3 way(0.0f);
		if (IsTyping())  // Chapter 71e
		{
			for (int i = 0; i < 3; i++)
				way[i] = m_Typed[i].Value;
		}
		else if (m_Dragged->What == Kind::MoveAxis)
		{
			const auto place = MeetLine(ray, m_Start.Middle, m_Start.Axes[axis]);
			if (!place) return;
			way[axis] = *place - glm::dot(m_StartPoint - m_Start.Middle, m_Start.Axes[axis]);
		}
		else
		{
			const auto place = MeetPlane(ray, m_StartPoint, m_Normal);
			if (!place) return;
			way = toAxes * (*place - m_StartPoint);
			if (m_Dragged->What == Kind::MovePlane)
				way[axis] = 0.0f;
		}

		const glm::vec3 start = Options.OnGrid ? toAxes * m_Start.Middle : glm::vec3(0.0f);
		m_Numbers.clear();
		for (int i = 0; i < 3; i++)
		{
			if (!isFree[i]) continue;
			if (useSteps && !IsTyping())
				way[i] = Round(start[i] + way[i], Options.MoveStep) - start[i];
			m_Numbers += fmt::format("{} {}  ", "XYZ"[i], IsTyping() ? GetTypedText(i) : ToText(way[i]));
		}
		m_Numbers.back() = 'm';

		for (const Target& target : m_Targets)
		{
			Transform value = target.Start;
			value.Position += ToParent(target.ToParent, m_Start.Axes * way);
			Write(scene, target, value);
		}
	}

	void Gizmo::DragAngle(Scene& scene, const Ray& ray, const glm::vec2& mouse, bool useSteps)
	{
		if (m_PixelsPerRadian != glm::vec2(0.0f))
			m_Angle = glm::dot(mouse - m_StartMouse, m_PixelsPerRadian) / glm::dot(m_PixelsPerRadian, m_PixelsPerRadian);
		else
		{
			const auto place = MeetPlane(ray, m_Start.Middle, m_Normal);
			if (!place && !IsTyping()) return;
			const glm::vec3 from = m_StartPoint - m_Start.Middle, to = place ? *place - m_Start.Middle : from;
			const float angle = place ? std::atan2(glm::dot(m_Normal, glm::cross(from, to)), glm::dot(from, to)) : m_LastAngle;
			m_Angle += std::remainder(angle - m_LastAngle, glm::two_pi<float>());  // From 179 to -179 degrees are only 2
			m_LastAngle = angle;
		}
		// Chapter 71e: a typed number is exact, without steps
		const float angle = IsTyping() ? glm::radians(m_Typed[0].Value) : useSteps ? Round(m_Angle, glm::radians(Options.TurnStep)) : m_Angle;
		m_ShownAngle = angle;
		m_Numbers = (IsTyping() ? GetTypedText(0) : fmt::format("{:.1f}", glm::degrees(angle))) + "\xC2\xB0";

		const bool isEach = Options.Middle == GizmoOptions::Each;
		const bool isOwn = isEach && Options.Axes == GizmoOptions::Own && m_Dragged->What == Kind::TurnAxis;
		for (Target& target : m_Targets)
		{
			Transform value = target.Start;
			if (angle != 0.0f)
			{
				const glm::vec3 axis = isOwn ? target.Axes[m_Dragged->Axis] : m_Normal;
				const glm::mat3 turn(glm::rotate(glm::mat4(1.0f), angle, axis));
				value.Rotation = GetClosestAngles(glm::transpose(target.ParentAxes) * turn * target.Axes, target.Angles);
				if (const glm::vec3 arm = target.Place - m_Start.Middle; !isEach && arm != glm::vec3(0.0f))
					value.Position += ToParent(target.ToParent, turn * arm - arm);
			}
			target.Angles = value.Rotation;
			Write(scene, target, value);
		}
	}

	void Gizmo::DragFactor(Scene& scene, const Ray& ray, const glm::vec2& mouse, bool useSteps)
	{
		const int axis = m_Dragged->Axis;
		const bool isAll = m_Dragged->What == Kind::ScaleAll;
		float factor = 1.0f;
		if (IsTyping())
			factor = m_Typed[0].Value > 0.0f ? m_Typed[0].Value : 1.0f;  // Chapter 71e. 0 is the beginning of 0.5
		else if (isAll)
			factor += (mouse.x - m_StartMouse.x - (mouse.y - m_StartMouse.y)) / Options.Size;  // To the right or up
		else
		{
			const auto place = MeetLine(ray, m_Start.Middle, m_Start.OwnAxes[axis]);
			if (!place) return;
			factor = *place / std::max(glm::dot(m_StartPoint - m_Start.Middle, m_Start.OwnAxes[axis]), 0.1f * m_Start.Size);
		}
		// At 0, the object is flat, and nothing brings it back
		factor = useSteps && !IsTyping() ? std::max(Round(factor, Options.ScaleStep), Options.ScaleStep) : std::max(factor, 0.001f);
		m_Numbers = (IsTyping() ? GetTypedText(0) + " = " : "") + fmt::format("{:.0f} %", 100.0f * factor);

		glm::vec3 factors(factor);
		for (int i = 0; i < 3 && !isAll; i++)
			factors[i] = i == axis ? factor : 1.0f;
		for (const Target& target : m_Targets)
		{
			Transform value = target.Start;
			value.Scale *= factors;
			const glm::vec3 arm = glm::transpose(m_Start.OwnAxes) * (target.Place - m_Start.Middle);
			if (Options.Middle != GizmoOptions::Each && arm != glm::vec3(0.0f))
				value.Position += ToParent(target.ToParent, m_Start.OwnAxes * (arm * (factors - 1.0f)));
			Write(scene, target, value);
		}
	}

	// ----- Placing (Chapter 71e) -----

	bool Gizmo::NeedsSurface() const
	{
		return Options.Surfaces && m_Dragged && m_Dragged->What == Kind::MoveView && !IsTyping();
	}

	// The shortest one. Several are possible only if the directions are opposite, then around the axis that we get
	static glm::mat3 GetTurn(const glm::vec3& from, const glm::vec3& to, const glm::vec3& spare)
	{
		glm::vec3 axis = glm::cross(from, to);
		const float sine = glm::length(axis), cosine = glm::dot(from, to);
		if (sine < 1e-5f && cosine > 0.0f) return glm::mat3(1.0f);
		axis = sine < 1e-5f ? spare : axis / sine;
		return glm::mat3(glm::rotate(glm::mat4(1.0f), std::atan2(sine, cosine), axis));
	}

	Placement GetPlacement(const GizmoOptions& options, const Surface& surface, const std::vector<glm::vec3>& corners, const glm::vec3& middle,
		const glm::mat3& axes, const std::optional<glm::vec3>& grid)
	{
		const glm::vec3 normal = surface.Normal;
		glm::vec3 point = surface.Point;
		if (grid)
		{
			// Steps along the two axes that fit the surface best. The third one follows, so the point stays on a slope
			const glm::vec3 size = glm::abs(normal);
			const int up = size.y >= size.x && size.y >= size.z ? 1 : size.x >= size.z ? 0 : 2;
			for (int i = 0; i < 3; i++)
			{
				if (i == up) continue;
				point[i] = (*grid)[i] + Round(surface.Point[i] - (*grid)[i], options.MoveStep);
				point[up] -= normal[i] * (point[i] - surface.Point[i]) / normal[up];
			}
		}

		const glm::mat3 turn = options.TurnToSurface ? GetTurn(axes[1], normal, axes[0]) : glm::mat3(1.0f);
		float lowest = 0.0f;
		if (options.Touching == GizmoOptions::Box && !corners.empty())
		{
			lowest = std::numeric_limits<float>::max();
			for (const glm::vec3& corner : corners)
				lowest = std::min(lowest, glm::dot(normal, turn * (corner - middle)));
		}
		return { point + (options.Distance - lowest) * normal - middle, turn };
	}

	void Gizmo::DragOnSurface(Scene& scene, const Surface& surface, bool useSteps)
	{
		// Always from the start, so the way of the mouse over other surfaces does not count
		const std::optional<glm::vec3> grid = useSteps ? std::optional(Options.OnGrid ? glm::vec3(0.0f) : m_Start.Middle) : std::nullopt;
		const auto [way, turn] = GetPlacement(Options, surface, m_Corners, m_Start.Middle, m_Start.OwnAxes, grid);
		m_Numbers = fmt::format("X {}  Y {}  Z {} m", ToText(way.x), ToText(way.y), ToText(way.z));

		for (const Target& target : m_Targets)
		{
			Transform value = target.Start;
			const glm::vec3 arm = target.Place - m_Start.Middle;
			if (Options.TurnToSurface)
				value.Rotation = GetClosestAngles(glm::transpose(target.ParentAxes) * turn * target.Axes, target.Start.Rotation);
			value.Position += ToParent(target.ToParent, way + (turn * arm - arm));
			Write(scene, target, value);
		}
	}

	std::array<bool, 3> Gizmo::GetFreeAxes() const
	{
		std::array<bool, 3> isFree = { true, false, false };  // An angle or a factor
		for (int i = 0; i < 3 && m_Dragged; i++)
		{
			switch (m_Dragged->What)
			{
				case Kind::MoveAxis: isFree[i] = i == m_Dragged->Axis; break;
				case Kind::MovePlane: isFree[i] = i != m_Dragged->Axis; break;
				case Kind::MoveView: isFree[i] = true; break;
				default: break;
			}
		}
		return isFree;
	}

	void Gizmo::Type(char letter)
	{
		if (!m_Dragged || std::string("0123456789.+-*/()").find(letter) == std::string::npos) return;
		m_Typed[m_TypedAxis].Text += letter;
		ReadTyped();
	}

	void Gizmo::EraseLetter()
	{
		if (std::string& text = m_Typed[m_TypedAxis].Text; !text.empty())
			text.pop_back();
		ReadTyped();
	}

	void Gizmo::TypeNextAxis()
	{
		const std::array<bool, 3> isFree = GetFreeAxes();
		do
			m_TypedAxis = (m_TypedAxis + 1) % 3;
		while (!isFree[m_TypedAxis]);
	}

	bool Gizmo::IsTyping() const
	{
		return std::any_of(m_Typed.begin(), m_Typed.end(), [](const TypedNumber& number) { return !number.Text.empty(); });
	}

	void Gizmo::ReadTyped()
	{
		TypedNumber& number = m_Typed[m_TypedAxis];
		if (number.Text.empty())
			number.Value = 0.0f;
		else if (const auto result = ReadCalculation(number.Text))
			number.Value = static_cast<float>(result->Number);  // "3*" makes no sense yet. Then the 3 stays
	}

	std::string Gizmo::GetTypedText(int axis) const
	{
		const TypedNumber& number = m_Typed[axis];
		return axis == m_TypedAxis ? number.Text + "|" : ToText(number.Value);
	}

	std::vector<glm::vec2> Gizmo::GetTrace() const
	{
		if (!m_Dragged) return {};
		std::vector<glm::vec3> points;
		switch (m_Dragged->What)
		{
			case Kind::MoveAxis:
			case Kind::MovePlane:
			case Kind::MoveView:
				points = { m_Start.Middle, m_Now.Middle };
				break;
			case Kind::TurnAxis:
			case Kind::TurnView:
			{
				const glm::vec3 arm = m_Start.Size * glm::normalize(m_StartPoint - m_Start.Middle);
				const glm::mat3 turn(glm::rotate(glm::mat4(1.0f), m_ShownAngle, m_Normal));
				points = { m_Start.Middle + arm, m_Start.Middle, m_Start.Middle + turn * arm };
				break;
			}
			default:
				return {};
		}
		std::vector<glm::vec2> trace;
		for (const glm::vec3& point : points)
		{
			if (const auto pixel = m_View.ToScreen(point))
				trace.push_back(*pixel);
		}
		return trace;
	}

	void DescribeGizmoOptions(VizEngine::FieldFile& file, GizmoOptions& options)
	{
		file.AddGroup("Handles", options)
			.Choice("Tool", &GizmoOptions::Tool, { "Select", "Move", "Turn", "Scale", "All" })
			.Choice("Axes", &GizmoOptions::Axes, { "World", "Own" }).Help("Own: those of the entity that was selected last. Scaling always uses them")
			.Choice("Middle", &GizmoOptions::Middle, { "Common", "Each", "Main" }).Help("What several entities turn and grow around: their common middle, each around itself, or the one that was selected last")
			.Field("Steps", &GizmoOptions::Steps).Help("Ctrl does the opposite while you drag")
			.Field("Step for Moving", &GizmoOptions::MoveStep, { 0.01f, 10.0f }).Help("Meters")
			.Field("Step for Turning", &GizmoOptions::TurnStep, { 1.0f, 90.0f }).Help("Degrees")
			.Field("Step for Scaling", &GizmoOptions::ScaleStep, { 0.01f, 1.0f }).Help("0.1 is 10 percent of the size at the start")
			.Field("Steps on a Grid", &GizmoOptions::OnGrid).Help("Move to places that are multiples of the step. Otherwise the steps count from where the drag starts")
			.Field("On Surfaces", &GizmoOptions::Surfaces).Help("The square in the middle puts the object on what is below the mouse")
			.Choice("Touching", &GizmoOptions::Touching, { "Box", "Pivot" }).Help("What touches the surface: the box around the object, or its place, which can be in its middle")
			.Field("Distance", &GizmoOptions::Distance, { -10.0f, 10.0f }).Help("Meters between the surface and the object. Less than 0: inside of it")
			.Field("Turn to the Surface", &GizmoOptions::TurnToSurface).Help("The Y axis of the object points away from the surface, such as on a slope or a wall")
			.Field("Size", &GizmoOptions::Size, { 40.0f, 250.0f }).Help("Pixels")
			.Field("Thickness", &GizmoOptions::Thickness, { 1.0f, 8.0f }).Help("Pixels")
			.Field("Numbers", &GizmoOptions::ShowNumbers).Help("Next to the mouse during a drag: way, angle or size")
			.Field("Toolbar", &GizmoOptions::ShowToolbar).Help("Above the picture");
	}
}

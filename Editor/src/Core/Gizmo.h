// Editor/src/Core/Gizmo.h
// Chapter 71d: Gizmos — handles that move, turn and scale the selected entities with the mouse.

#pragma once

#include "Selection.h"

#include <VizEngine/Core/Camera.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Core/Transform.h>

#include <optional>
#include <string>
#include <vector>

namespace VizEngine { class FieldFile; }

namespace Editor
{
	// =========================================================================
	// The mouse is a ray, a handle is a line or a plane
	// =========================================================================

	struct Ray
	{
		glm::vec3 Origin = glm::vec3(0.0f);
		glm::vec3 Direction = glm::vec3(0.0f, 0.0f, 1.0f);  // Length 1
	};

	/** Between points of the world and points of the screen. */
	struct GizmoView
	{
		VizEngine::Camera Camera;
		glm::vec2 Corner = glm::vec2(0.0f);  // Of the picture on the screen, at the top left
		glm::vec2 Size = glm::vec2(1.0f);

		Ray GetRay(const glm::vec2& mouse) const;

		/** Empty if the point is behind the camera. */
		std::optional<glm::vec2> ToScreen(const glm::vec3& point) const;

		/** How many meters one pixel has at this place. 0 or less behind the camera. */
		float GetMetersPerPixel(const glm::vec3& point) const;
	};

	/** How far along the line the point is that is closest to the ray. Empty if it is behind the ray, or almost parallel. */
	std::optional<float> MeetLine(const Ray& ray, const glm::vec3& point, const glm::vec3& direction);

	/** Where the ray meets the plane. Empty if it is behind the ray, or almost parallel. */
	std::optional<glm::vec3> MeetPlane(const Ray& ray, const glm::vec3& point, const glm::vec3& normal);

	/** The angles of a rotation. One rotation has many, so these are the ones closest to the others (Chapter 53). */
	glm::vec3 GetClosestAngles(const glm::mat3& rotation, const glm::vec3& others);

	// =========================================================================
	// Handles
	// =========================================================================

	struct GizmoOptions
	{
		enum { Select, Move, Turn, Scale, All };
		enum { World, Own };
		enum { Common, Each, Main };

		int Tool = Move;
		int Axes = World;
		int Middle = Common;

		bool Steps = false;       // Ctrl does the opposite
		float MoveStep = 0.5f;    // Meters
		float TurnStep = 15.0f;   // Degrees
		float ScaleStep = 0.1f;
		bool OnGrid = false;      // To multiples of the step, instead of steps from the start

		float Size = 90.0f;       // Pixels
		float Thickness = 3.0f;
		bool ShowNumbers = true;
		bool ShowToolbar = true;
	};

	void DescribeGizmoOptions(VizEngine::FieldFile& file, GizmoOptions& options);

	struct GizmoHandle
	{
		enum class Kind { MoveAxis, MovePlane, MoveView, TurnAxis, TurnView, ScaleAxis, ScaleAll };
		Kind What = Kind::MoveAxis;
		int Axis = 0;  // 0 to 2: x, y, z. Of a plane, the axis that is not in it

		bool operator==(const GizmoHandle&) const = default;
	};

	/** A handle on the screen. The panel draws it, and a click tests the same points. */
	struct GizmoShape
	{
		GizmoHandle Handle;
		std::vector<glm::vec2> Line;
		std::vector<glm::vec2> Area;  // Filled, such as the head of an arrow. Clockwise
		float Opacity = 1.0f;         // Weaker if it is hard to use from here
	};

	class Gizmo
	{
	public:
		GizmoOptions Options;

		/** Once per frame: where the handles are now. Hidden entities have none (Chapter 71c). */
		void Update(const VizEngine::Scene& scene, const Selection& selection, const entt::sparse_set& hidden, const GizmoView& view);

		/** The first one is on top. */
		const std::vector<GizmoShape>& GetShapes() const { return m_Shapes; }
		std::optional<GizmoHandle> Find(const glm::vec2& mouse) const;

		/** From here on, the mouse moves this handle. */
		void Begin(const GizmoHandle& handle, const glm::vec2& mouse);

		/** Everything is calculated from the start, so no error adds up. */
		void Drag(VizEngine::Scene& scene, const GizmoView& view, const glm::vec2& mouse, bool useSteps);
		void Cancel(VizEngine::Scene& scene);  // Everything goes back
		void End() { m_Dragged.reset(); }
		const std::optional<GizmoHandle>& GetDragged() const { return m_Dragged; }

		/** What the drag has done so far, such as "X 1.50 m". */
		const std::string& GetNumbers() const { return m_Numbers; }

		/** A line from the start to now, on the screen. */
		std::vector<glm::vec2> GetTrace() const;

	private:
		// A selected entity, at the start of the drag
		struct Target
		{
			entt::entity Entity = entt::null;
			VizEngine::Transform Start;
			glm::vec3 Place = glm::vec3(0.0f);         // In the world
			glm::mat3 Axes = glm::mat3(1.0f);          // In the world
			glm::mat3 ToParent = glm::mat3(1.0f);      // From a way in the world to one in its parent
			glm::mat3 ParentAxes = glm::mat3(1.0f);
			glm::vec3 Angles = glm::vec3(0.0f);        // Of the last frame. The next ones are close to them
		};

		struct Placement
		{
			glm::vec3 Middle = glm::vec3(0.0f);
			glm::mat3 Axes = glm::mat3(1.0f);     // World, or those of the main entity
			glm::mat3 OwnAxes = glm::mat3(1.0f);  // Always those of the main entity, for scaling
			float Size = 0.0f;                    // Meters. It has the same size in pixels everywhere
		};

		void AddShapes();
		void AddShape(const GizmoHandle& handle, const std::vector<glm::vec3>& line, const std::vector<glm::vec3>& area, float opacity = 1.0f);
		std::vector<glm::vec3> GetRing(const glm::vec3& normal, float radius) const;
		void Write(VizEngine::Scene& scene, const Target& target, const VizEngine::Transform& value) const;

		void DragWay(VizEngine::Scene& scene, const Ray& ray, bool useSteps);
		void DragAngle(VizEngine::Scene& scene, const Ray& ray, const glm::vec2& mouse, bool useSteps);
		void DragFactor(VizEngine::Scene& scene, const Ray& ray, const glm::vec2& mouse, bool useSteps);

		std::vector<Target> m_Targets;
		Placement m_Start;
		Placement m_Now;
		GizmoView m_View;
		std::vector<GizmoShape> m_Shapes;

		std::optional<GizmoHandle> m_Dragged;
		glm::vec2 m_StartMouse = glm::vec2(0.0f);
		glm::vec3 m_StartPoint = glm::vec3(0.0f);        // On the handle
		glm::vec3 m_Normal = glm::vec3(0.0f);            // Of the plane, or of the ring
		glm::vec2 m_PixelsPerRadian = glm::vec2(0.0f);   // Only of a ring that we see from the side
		float m_LastAngle = 0.0f;
		float m_Angle = 0.0f;                            // Added up, because it can be more than half a turn
		std::string m_Numbers;
	};
}

// VizEngine/src/VizEngine/Renderer/EntityShapes.h
// Chapter 61: Debug Drawing — shows what an entity without a mesh is, and how far it reaches.
// Chapter 67b: The Editor Program — also for the active camera, if nobody looks through it.
// Chapter 71: Selecting in the Viewport — no axes for a branch, because it has an outline now.
// Chapter 71b: Viewport Helpers — each component draws itself. For several selected entities, with all parts.
// Chapter 71c: Hiding and Locking — not for what the view hides.

#pragma once

#include "VizEngine/Core.h"
#include "LineList.h"
#include "glm.hpp"
#include <entt/entity/entity.hpp>
#include <vector>

namespace VizEngine
{
	class Scene;
	class SceneRenderer;
	struct RenderView;
	struct CameraLens;
	struct DirectionalLight;
	struct PointLight;

	/** What the function of ComponentBuilder::Shape() gets (Chapter 71b). */
	struct ShapeInput
	{
		const Scene& World;
		entt::entity Entity;
		glm::mat4 Matrix;               // Of the entity in the world. Does nothing if it has no Transform
		float AspectRatio;              // Of the window, for the view of a camera
		const SceneRenderer* Renderer;  // Knows where the sunlight really comes from. Can be nullptr
		LineList& Lines;                // Draw here, not into DebugDraw
	};

	/**
	 * Adds lines to a view: the shapes of all components that have one, such as the range of a point light,
	 * and axes for a selected entity if nothing in its branch has a mesh.
	 * Call it once per frame, after Scene::UpdateWorldTransforms().
	 * @param selected Everything below them counts too. An entity can be gone
	 * @param all Also what is not selected
	 * @param aspectRatio Of the window, for the views of the cameras
	 * @param renderer nullptr: no shape for the sun
	 * @param activeCameraToo For a picture that another camera takes (Chapter 67b)
	 */
	VizEngine_API void DrawEntityShapes(RenderView& view, const Scene& scene, const std::vector<entt::entity>& selected,
		bool all, float aspectRatio, const SceneRenderer* renderer, bool activeCameraToo = false);

	// The shapes of our own components (Chapter 71b)
	void DrawPointLight(const PointLight& light, const ShapeInput& input);
	void DrawSun(const DirectionalLight& sun, const ShapeInput& input);
	void DrawCamera(const CameraLens& lens, const ShapeInput& input);
}

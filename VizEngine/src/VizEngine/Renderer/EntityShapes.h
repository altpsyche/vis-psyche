// VizEngine/src/VizEngine/Renderer/EntityShapes.h
// Chapter 61: Debug Drawing — shows what an entity without a mesh is, and how far it reaches.
// Chapter 67b: The Editor Program — also for the active camera, if nobody looks through it.
// Chapter 71: Selecting in the Viewport — no axes for a branch, because it has an outline now.

#pragma once

#include "VizEngine/Core.h"
#include <entt/entity/entity.hpp>

namespace VizEngine
{
	class Scene;
	class SceneRenderer;

	/**
	 * Adds lines to DebugDraw: the range of a point light, the view of a camera, the direction of the sun
	 * and the box of its shadow map, and axes for the selected entity if nothing in its branch has a mesh.
	 * Call it once per frame, after Scene::UpdateWorldTransforms().
	 * @param selected Can be entt::null, or gone
	 * @param all The lights and cameras that are not selected too
	 * @param aspectRatio Of the window, for the views of the cameras
	 * @param renderer Knows where the sunlight really comes from. nullptr: no shape for the sun
	 * @param activeCameraToo For a picture that another camera takes (Chapter 67b)
	 */
	VizEngine_API void DrawEntityShapes(const Scene& scene, entt::entity selected, bool all,
		float aspectRatio, const SceneRenderer* renderer, bool activeCameraToo = false);
}

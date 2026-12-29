// Editor/src/Core/AssetPlacing.h
// Chapter 72: Asset Browser — what happens to the scene when somebody drops an asset into it.

#pragma once

#include "Gizmo.h"
#include "SceneEditing.h"

#include <VizEngine/Core/Scene.h>

#include <string>
#include <vector>

namespace Editor
{
	/** The photo becomes the sky of the scene. @return Why it cannot, or an empty text */
	std::string UseSky(VizEngine::Scene& scene, const std::string& id);

	/**
	 * The object that is below the mouse while somebody drags its asset. It is in the scene, so it looks as it will look.
	 * But until the drop, no file and no step of the history contains it.
	 */
	class DraggedObject
	{
	public:
		/**
		 * Once per frame. The first call makes the object.
		 * @param ground Height of the floor, for a ray that meets nothing
		 * @return Why there is no object, or an empty text
		 */
		std::string Move(VizEngine::Scene& scene, const std::string& id, const Ray& ray, float ground, const entt::sparse_set& hidden,
			const GizmoOptions& handles, bool useSteps, const EditingOptions& options);

		/** From now on, it is an entity like all others. */
		EditResult Drop(VizEngine::Scene& scene);

		void Remove(VizEngine::Scene& scene);

	private:
		std::string m_Asset;
		std::string m_Fault;
		VizEngine::UUID m_ID;  // Another scene can come during the drag

		// As it was made
		VizEngine::Transform m_Start;
		std::vector<glm::vec3> m_Corners;
	};
}

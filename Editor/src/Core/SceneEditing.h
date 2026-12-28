// Editor/src/Core/SceneEditing.h
// Chapter 69: Scene Hierarchy — changes of the tree, and why some are impossible.

#pragma once

#include <VizEngine/Core/Scene.h>

#include <string>
#include <vector>

namespace Editor
{
	/** Why nobody can change this entity here. Empty if it is possible. */
	std::string CheckChange(const VizEngine::Scene& scene, entt::entity entity);

	/**
	 * Why these entities cannot go to this place. Empty if they can.
	 * @param before Comes after them. It is a child of the parent, or a root if there is no parent. entt::null: the end
	 */
	std::string CheckMove(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before);

	/** Either all of them move and stay in this order, or none. Returns what CheckMove() says. */
	std::string MoveEntities(VizEngine::Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before, bool keepWorld);
}

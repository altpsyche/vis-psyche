// VizEngine/src/VizEngine/Core/Prefab.h
// Chapter 60: Prefabs — a branch of a scene as a file, and copies that stay linked to it.

#pragma once

#include "VizEngine/Core.h"
#include <entt/entity/entity.hpp>
#include <memory>
#include <string>

namespace VizEngine
{
	class Scene;
	struct Material;

	/**
	 * Write an entity and everything below it to a new file, and turn the branch into a copy of it.
	 * The entities stay the same. Refused if the file exists, or if there is already a copy of a prefab in the branch.
	 * @param path Such as "assets/prefabs/lamp.prefab"
	 */
	VizEngine_API bool SaveAsPrefab(Scene& scene, entt::entity entity, const std::string& path);

	/**
	 * Add a copy at the origin, with the rotation and the scale that the prefab has.
	 * @return Its root, or entt::null if the file is missing or broken
	 */
	VizEngine_API entt::entity AddPrefab(Scene& scene, const std::string& path);

	/**
	 * Cut the link: from now on the scene file contains the whole branch. The entities keep their IDs.
	 * @param root The root of a copy
	 */
	VizEngine_API void UnpackPrefab(Scene& scene, entt::entity root);

	/** The file that the entity comes from. Empty for an entity of the scene. */
	VizEngine_API std::string GetPrefabPath(const Scene& scene, entt::entity entity);

	/** True for the root of a copy whose file is missing. There is nothing below it, and the scene cannot be saved. */
	VizEngine_API bool IsPrefabMissing(const Scene& scene, entt::entity entity);

	/** True if the material has no file of its own and all copies of this prefab share it. */
	VizEngine_API bool IsPrefabMaterial(const Scene& scene, entt::entity entity, const std::shared_ptr<Material>& material);
}

// Editor/src/Core/MaterialEditing.h
// Chapter 70c: Values of Materials — where the materials of some entities live, and who shares them.

#pragma once

#include "FieldEditing.h"

#include <VizEngine/Core/Scene.h>

#include <string>
#include <vector>

namespace Editor
{
	struct MaterialInfo
	{
		std::string Name;                // Of the main one
		int Count = 0;                   // How many different ones
		std::vector<std::string> Files;  // Material files and prefabs. Those in the scene file have none
		Entities Users;                  // Everybody in the scene who has one of them
		std::string Fault;               // Why their values cannot be changed. Empty if they can
	};

	/** @param link The field of the owner that points to the material, such as MeshRenderer and Material */
	MaterialInfo DescribeMaterials(VizEngine::Scene& scene, const Entities& entities, const VizEngine::ComponentType& owner, const VizEngine::ComponentField& link);

	/** The entities get copies that belong to the scene. Those that share a material now still do afterwards. */
	void MakeUnique(entt::registry& registry, const Entities& entities, const VizEngine::ComponentType& owner, const VizEngine::ComponentField& link);
}

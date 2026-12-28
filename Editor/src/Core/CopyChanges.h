// Editor/src/Core/CopyChanges.h
// Chapter 70b: Values of Copies — what is different in a copy of a prefab, for the inspector.

#pragma once

#include "FieldEditing.h"
#include "SceneDocument.h"

#include <VizEngine/Core/Scene.h>

#include <map>
#include <string>
#include <vector>

namespace Editor
{
	/** One value that is different, or a part that is gone. */
	struct ChangeLine
	{
		entt::entity Entity = entt::null;  // For a part that is gone: the root of the copy
		std::string Name;
		std::string Value;                 // As in VizEngine::PartChanges. Empty for a part that is gone
		VizEngine::UUID Gone;              // Its ID in the file
	};

	/** Everything that is different in an outermost copy, in the order of the hierarchy. */
	std::vector<ChangeLine> ListChanges(const VizEngine::Scene& scene, entt::entity root, const PartChangeMap& changes);

	/** Which of these entities have another value than their file, by the name of the value. */
	std::map<std::string, Entities> CollectChanges(const VizEngine::Scene& scene, const Entities& entities, const PartChangeMap& changes);

	/** False if the values of the component belong to the entity alone: in the scene, or the place of a whole copy. */
	bool IsFromFile(const VizEngine::Scene& scene, entt::entity entity, const std::string& component);

	/** "PointLight.Range" becomes "Point Light: Range". */
	std::string DescribeValue(const std::string& value);

	/** Why the entity cannot become a prefab. Empty if it can. */
	std::string CheckNewPrefab(const VizEngine::Scene& scene, entt::entity entity);
}

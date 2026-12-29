// VizEngine/src/VizEngine/Core/SceneChanges.h
// Chapter 70e: Undo System — what is different between two texts of a scene, so that an editor can give it a name.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/UUID.h"
#include <string>
#include <vector>

namespace VizEngine
{
	class Scene;

	enum class ChangeKind
	{
		Added, Removed,        // Without those below another one that is added or removed too
		Moved,                 // In the tree
		Unpacked,              // A copy of a prefab that is none any more
		NewComponent, LostComponent,
		Value
	};

	struct SceneChange
	{
		ChangeKind Kind = ChangeKind::Value;
		UUID ID;             // Of the entity. All zero for a material, and for the scene itself
		std::string Name;    // Of the entity or the material
		std::string Value = {};  // Such as "PointLight.Range", or "PointLight" for a whole component
	};

	/**
	 * Two texts of WriteSceneText(). The work of a moment for a person, but not for each frame.
	 * @param scene As in the second text. It knows the names of the parts of prefab copies
	 */
	VizEngine_API std::vector<SceneChange> CompareScenes(const std::string& before, const std::string& after, const Scene& scene);

	/** Two texts of Assets::GetMaterialTexts() for the same file. */
	VizEngine_API std::vector<SceneChange> CompareMaterials(const std::string& before, const std::string& after);
}

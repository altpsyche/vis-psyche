// Editor/src/Core/ComponentEditing.h
// Chapter 70: Inspector — the components of several entities.
// Chapter 72: Asset Browser — GetAssetID.

#pragma once

#include "FieldEditing.h"

#include <VizEngine/Core/Scene.h>

#include <string>
#include <vector>

namespace Editor
{
	/** "IBLIntensity" becomes "IBL Intensity". The names in the files stay as they are. */
	std::string ToWords(const std::string& name);

	struct ComponentList
	{
		std::vector<const VizEngine::ComponentType*> Common;   // All entities have them
		std::vector<const VizEngine::ComponentType*> Partly;   // Only some of them
		std::vector<const VizEngine::ComponentType*> Missing;  // None of them, or only some. These can be added
		std::vector<std::string> Unknown;                      // Kept as text, because nobody has registered them (Chapter 59)
	};
	ComponentList ListComponents(const entt::registry& registry, const Entities& entities);

	/** Those that have the component already keep it as it is. */
	void AddComponent(entt::registry& registry, const Entities& entities, const VizEngine::ComponentType& type);

	/** Why it has to stay. Empty if it can go. */
	std::string CheckRemove(const VizEngine::Scene& scene, const Entities& entities, const VizEngine::ComponentType& type);
	void RemoveComponent(entt::registry& registry, const Entities& entities, const VizEngine::ComponentType& type);

	/** All values that have a default (see GetDefault). */
	void ResetComponent(entt::registry& registry, const Entities& entities, const VizEngine::ComponentType& type);

	/**
	 * The IDs that a field for a mesh, a material, a sky, a texture, a prefab or a scene can have: what is loaded, the shapes of the engine,
	 * and the files of the project. The use is only for textures (Chapter 70c). Other parts of a glTF file appear when the file is loaded.
	 */
	std::vector<std::string> ListAssets(const VizEngine::FieldValue& value, VizEngine::TextureUse use = VizEngine::TextureUse::Data);

	/** The asset or the scene that a field points to. Empty if there is none, or if it is in no file (Chapter 72). */
	std::string GetAssetID(const VizEngine::FieldValue& value);
}

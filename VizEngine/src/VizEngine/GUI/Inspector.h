// VizEngine/src/VizEngine/GUI/Inspector.h
// Chapter 58: Component Registry — shows and edits any component that is registered.
// Chapter 59: Scene Files — a list for a field that points to another entity.
// Chapter 60: Prefabs — a Transform inside a copy cannot be removed.
// Chapter 66b: Messages — a list for a field that chooses a message.
// Chapter 67c: Preferences — fields of objects that are no components, and help under the mouse.
// Chapter 69d: Missing Prefabs — a reference that waits for a file is not empty.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/ComponentRegistry.h"

namespace VizEngine
{
	class UIManager;

	/**
	 * One section for each component of the entity, and a list to add others.
	 */
	VizEngine_API void DrawInspector(UIManager& uiManager, entt::registry& registry, entt::entity entity);

	/**
	 * The widget for one value. The registry is the one that an entity in it belongs to (Chapter 59).
	 */
	VizEngine_API void DrawField(UIManager& uiManager, entt::registry& registry, const ComponentField& field, const FieldValue& value);

	/** The same for an object that is no component. It cannot point to an entity (Chapter 67c). */
	VizEngine_API void DrawField(UIManager& uiManager, const ComponentField& field, const FieldValue& value);
}

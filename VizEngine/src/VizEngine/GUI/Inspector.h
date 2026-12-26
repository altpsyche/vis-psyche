// VizEngine/src/VizEngine/GUI/Inspector.h
// Chapter 58: Component Registry — shows and edits any component that is registered.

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
	 * The widget for one value.
	 */
	VizEngine_API void DrawField(UIManager& uiManager, const ComponentField& field, const FieldValue& value);
}

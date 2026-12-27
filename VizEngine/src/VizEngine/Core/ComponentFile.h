// VizEngine/src/VizEngine/Core/ComponentFile.h
// Chapter 58: Component Registry — writes the components of an entity as JSON and reads them again.
// Chapter 59: Scene Files — components that nobody has registered are kept.
// Chapter 66b: Messages — so are messages.

#pragma once

#include "VizEngine/Core.h"
#include <entt/entity/registry.hpp>
#include <string>

namespace VizEngine
{
	/**
	 * All components of an entity that can be saved. Its ID, parent and children are not part of it.
	 */
	VizEngine_API std::string ToJson(entt::registry& registry, entt::entity entity);

	/**
	 * Add the components in the text to an entity, or change those it has already.
	 * What is missing or wrong in the text keeps its value.
	 * @return false if the text is not a JSON object
	 */
	VizEngine_API bool FromJson(const std::string& text, entt::registry& registry, entt::entity entity);
}

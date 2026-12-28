// Editor/src/Core/SceneEditing.cpp

#include "SceneEditing.h"
#include "HierarchyLines.h"

#include <VizEngine/Core/Components.h>

#include <algorithm>

namespace Editor
{
	using VizEngine::Scene;

	std::string CheckChange(const Scene& scene, entt::entity entity)
	{
		if (scene.GetRegistry().all_of<VizEngine::PrefabPart>(entity))
			return "\"" + GetName(scene, entity) + "\" belongs to a prefab. A scene does not save changes of the parts of a copy.";
		return "";
	}

	std::string CheckMove(const Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before)
	{
		const entt::registry& registry = scene.GetRegistry();
		if (parent != entt::null && !registry.all_of<VizEngine::Transform>(parent))
			return "\"" + GetName(scene, parent) + "\" has no Transform, so nothing can be below it.";

		// Otherwise something would disappear with the next saving
		for (entt::entity above = parent; above != entt::null; above = scene.GetParent(above))
		{
			if (registry.all_of<VizEngine::Transient>(above))
				return "\"" + GetName(scene, above) + "\" is made by code and not saved, and neither is anything below it.";
		}
		if (before != entt::null && registry.all_of<VizEngine::PrefabPart>(before))
			return "The parts of a prefab always come first.";

		for (entt::entity entity : entities)
		{
			if (const std::string fault = CheckChange(scene, entity); !fault.empty()) return fault;
			if (parent == entity || (parent != entt::null && scene.IsBelow(parent, entity)))
				return "\"" + GetName(scene, entity) + "\" cannot be below itself.";
			if (parent != entt::null && !registry.all_of<VizEngine::Transform>(entity))
				return "\"" + GetName(scene, entity) + "\" has no Transform, so it cannot be below something.";
		}
		return "";
	}

	std::string MoveEntities(Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before, bool keepWorld)
	{
		const std::string fault = CheckMove(scene, entities, parent, before);
		if (!fault.empty()) return fault;

		// The next one can be on its way too. Then it is the first one after it that stays
		const std::vector<entt::entity> siblings = parent != entt::null ? scene.GetChildren(parent) : scene.GetRoots();
		auto next = std::find(siblings.begin(), siblings.end(), before);
		while (next != siblings.end() && std::find(entities.begin(), entities.end(), *next) != entities.end())
			++next;
		before = next != siblings.end() ? *next : entt::null;

		for (entt::entity entity : entities)
			scene.Place(entity, parent, before, keepWorld);
		return "";
	}
}

// Editor/src/Core/CopyChanges.cpp

#include "CopyChanges.h"
#include "ComponentEditing.h"
#include "HierarchyLines.h"

#include <VizEngine/Core/Components.h>

namespace Editor
{
	// All zero if nobody has asked for the ID yet. Then it has no changes either
	static VizEngine::UUID FindID(const VizEngine::Scene& scene, entt::entity entity)
	{
		const auto* identity = scene.GetRegistry().try_get<VizEngine::Identity>(entity);
		return identity ? identity->ID : VizEngine::UUID();
	}

	static void AddChanges(const VizEngine::Scene& scene, entt::entity entity, const PartChangeMap& changes, std::vector<ChangeLine>& lines)
	{
		if (const auto change = changes.find(FindID(scene, entity)); change != changes.end())
		{
			for (const std::string& value : change->second.Values)
				lines.push_back({ entity, GetName(scene, entity), value, {} });
			for (const VizEngine::GonePart& part : change->second.Gone)
				lines.push_back({ entity, part.Name, "", part.InFile });
		}
		for (entt::entity child : scene.GetChildren(entity))
			if (scene.GetRegistry().all_of<VizEngine::PrefabPart>(child)) AddChanges(scene, child, changes, lines);
	}

	std::vector<ChangeLine> ListChanges(const VizEngine::Scene& scene, entt::entity root, const PartChangeMap& changes)
	{
		std::vector<ChangeLine> lines;
		AddChanges(scene, root, changes, lines);
		return lines;
	}

	std::map<std::string, Entities> CollectChanges(const VizEngine::Scene& scene, const Entities& entities, const PartChangeMap& changes)
	{
		std::map<std::string, Entities> values;
		for (entt::entity entity : entities)
		{
			const auto change = changes.find(FindID(scene, entity));
			if (change == changes.end()) continue;
			for (const std::string& value : change->second.Values) values[value].push_back(entity);
		}
		return values;
	}

	bool IsFromFile(const VizEngine::Scene& scene, entt::entity entity, const std::string& component)
	{
		const std::vector<entt::entity> copies = VizEngine::GetPrefabCopies(scene, entity);
		return !copies.empty() && (entity != copies.back() || (component != "Name" && component != "Transform" && component != "Disabled"));
	}

	std::string DescribeValue(const std::string& value)
	{
		const size_t dot = value.find('.');
		return dot == std::string::npos ? ToWords(value) : ToWords(value.substr(0, dot)) + ": " + ToWords(value.substr(dot + 1));
	}

	std::string CheckNewPrefab(const VizEngine::Scene& scene, entt::entity entity)
	{
		const std::vector<entt::entity> copies = VizEngine::GetPrefabCopies(scene, entity);
		if (copies.empty()) return "";
		const std::string path = VizEngine::GetPrefabPath(scene, entity);
		return entity == copies.back() ? "This is a copy of " + path + " already. Unpack it first." : "This is a part of " + path + ".";
	}
}

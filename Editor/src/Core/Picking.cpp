// Editor/src/Core/Picking.cpp

#include "Picking.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Mesh.h>

#include <algorithm>
#include <set>

namespace Editor
{
	using VizEngine::Bounds;
	using VizEngine::Scene;

	entt::entity FindNearest(const VizEngine::PickAnswer& answer, int x, int y)
	{
		entt::entity nearest = entt::null;
		int best = 0;
		for (size_t i = 0; i < answer.Entities.size(); i++)
		{
			if (answer.Entities[i] == entt::null) continue;
			const int dx = answer.Area.X + static_cast<int>(i) % answer.Area.Width - x;
			const int dy = answer.Area.Y + static_cast<int>(i) / answer.Area.Width - y;
			if (nearest != entt::null && dx * dx + dy * dy >= best) continue;
			nearest = answer.Entities[i];
			best = dx * dx + dy * dy;
		}
		return nearest;
	}

	// From the whole copy down to the entity. A copy can be inside of another one (Chapter 60b)
	static std::vector<entt::entity> ListLevels(const Scene& scene, entt::entity entity)
	{
		entt::entity top = entity;
		for (entt::entity next = entity; next != entt::null; next = scene.GetParent(top))
		{
			const entt::entity root = scene.GetPrefabRoot(next);
			if (root == entt::null) break;
			top = root;
		}
		std::vector<entt::entity> levels = { entity };
		while (levels.back() != top)
			levels.push_back(scene.GetParent(levels.back()));
		std::reverse(levels.begin(), levels.end());
		return levels;
	}

	entt::entity FindClickTarget(const Scene& scene, entt::entity hit, const Selection& selection)
	{
		const std::vector<entt::entity> levels = ListLevels(scene, hit);
		const entt::entity main = selection.GetMain();
		if (main == entt::null || main == hit) return levels.front();
		if (scene.IsBelow(main, hit)) return hit;
		for (entt::entity above : { main, scene.GetParent(main) })  // One level deeper, or next to it
		{
			const auto found = std::find(levels.begin(), levels.end() - 1, above);
			if (found != levels.end() - 1) return *(found + 1);
		}
		return levels.front();
	}

	void Click(Scene& scene, entt::entity hit, PickMode mode, bool partsAtOnce, Selection& selection)
	{
		if (hit == entt::null)
		{
			if (mode == PickMode::Replace) selection.Clear();
			return;
		}
		if (mode == PickMode::Toggle)
		{
			// Whatever is selected at this place goes away
			const std::vector<entt::entity> levels = ListLevels(scene, hit);
			const auto isSelected = [&](entt::entity entity) { return selection.Contains(scene.GetID(entity)); };
			if (const auto found = std::find_if(levels.rbegin(), levels.rend(), isSelected); found != levels.rend())
			{
				selection.Remove(scene.GetID(*found));
				return;
			}
		}
		const entt::entity target = partsAtOnce ? hit : FindClickTarget(scene, hit, selection);
		if (mode == PickMode::Replace) selection.Clear();
		selection.Add(scene.GetID(target));
	}

	void SelectAll(Scene& scene, const std::vector<entt::entity>& hits, PickMode mode, bool partsAtOnce, Selection& selection)
	{
		if (mode == PickMode::Replace) selection.Clear();
		std::set<entt::entity> found;
		entt::entity last = entt::null;
		for (entt::entity hit : hits)
		{
			// Most pixels have the same entity as the one before
			if (hit == last || !scene.GetRegistry().valid(hit)) continue;
			last = hit;
			found.insert(partsAtOnce ? hit : ListLevels(scene, hit).front());
		}
		for (entt::entity entity : found)
		{
			const VizEngine::UUID id = scene.GetID(entity);
			if (mode == PickMode::Toggle && selection.Contains(id)) selection.Remove(id);
			else selection.Add(id);
		}
	}

	std::optional<Bounds> GetWorldBox(const Scene& scene, const std::vector<entt::entity>& entities)
	{
		std::optional<Bounds> box;
		const entt::registry& registry = scene.GetRegistry();
		const auto add = [&](const Bounds& other) { box = box ? Bounds::Join(*box, other) : other; };
		const auto addMeshes = [&](const auto& self, entt::entity entity) -> bool
		{
			// The places of instances are only on the GPU (Chapter 35)
			const auto* object = registry.try_get<VizEngine::MeshRenderer>(entity);
			bool hasMesh = object && object->MeshPtr && !registry.all_of<VizEngine::Instances>(entity);
			if (hasMesh)
				add(object->MeshPtr->GetBounds().GetWorldBox(scene.ComputeWorldMatrix(entity)));
			for (entt::entity child : scene.GetChildren(entity))
				hasMesh |= self(self, child);
			return hasMesh;
		};
		for (entt::entity entity : entities)
		{
			if (!addMeshes(addMeshes, entity) && registry.all_of<VizEngine::Transform>(entity))
				add({ glm::vec3(scene.ComputeWorldMatrix(entity)[3]), glm::vec3(0.5f) });
		}
		return box;
	}
}

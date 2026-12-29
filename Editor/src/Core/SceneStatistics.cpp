// Editor/src/Core/SceneStatistics.cpp

#include "SceneStatistics.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Mesh.h>

#include <algorithm>
#include <iterator>
#include <set>

namespace Editor
{
	using VizEngine::Inactive;

	template <typename... Components>
	static size_t Count(const entt::registry& registry)
	{
		const auto view = registry.view<const Components...>(entt::exclude<Inactive>);
		return static_cast<size_t>(std::distance(view.begin(), view.end()));
	}

	SceneStatistics CountScene(const VizEngine::Scene& scene)
	{
		const entt::registry& registry = scene.GetRegistry();
		SceneStatistics result;
		result.Entities = registry.view<const VizEngine::Identity>().size();
		result.Objects = Count<VizEngine::MeshRenderer>(registry);
		for (auto [entity, instances] : registry.view<const VizEngine::Instances>(entt::exclude<Inactive>).each())
			result.Copies += instances.Count;
		result.Lights = Count<VizEngine::PointLight>(registry);
		result.Cameras = Count<VizEngine::CameraLens>(registry);
		result.Off = registry.view<const Inactive>().size();
		return result;
	}

	uint64_t CountTriangles(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities)
	{
		const entt::registry& registry = scene.GetRegistry();
		std::set<entt::entity> visited;
		const auto count = [&](const auto& self, entt::entity entity) -> uint64_t
		{
			if (!visited.insert(entity).second) return 0;
			uint64_t triangles = 0;
			if (const auto* object = registry.try_get<VizEngine::MeshRenderer>(entity); object && object->MeshPtr)
			{
				const auto* instances = registry.try_get<VizEngine::Instances>(entity);
				triangles = static_cast<uint64_t>(object->MeshPtr->GetIndexBuffer().GetCount() / 3) * (instances ? instances->Count : 1);
			}
			for (entt::entity child : scene.GetChildren(entity))
				triangles += self(self, child);
			return triangles;
		};
		uint64_t triangles = 0;
		for (entt::entity entity : entities)
			triangles += count(count, entity);
		return triangles;
	}

	std::string FormatCount(uint64_t count)
	{
		std::string text = std::to_string(count);
		for (size_t place = text.size(); place > 3; place -= 3)
			text.insert(place - 3, " ");
		return text;
	}
}

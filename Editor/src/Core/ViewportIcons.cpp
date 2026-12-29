// Editor/src/Core/ViewportIcons.cpp

#include "ViewportIcons.h"
#include "HierarchyLines.h"
#include "Icons.h"

#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>

#include <algorithm>

namespace Editor
{
	using VizEngine::ComponentRegistry;
	using VizEngine::ComponentType;

	// Without its brightness, which can be far above 1
	static glm::vec3 GetLightColor(const glm::vec3& diffuse)
	{
		const float brightness = std::max({ diffuse.r, diffuse.g, diffuse.b });
		return brightness > 0.0f ? diffuse / brightness : glm::vec3(1.0f);
	}

	std::vector<EntityIcon> ListIcons(const VizEngine::Scene& scene, const IconOptions& options, const glm::vec3& color,
		const entt::sparse_set& hidden)
	{
		std::vector<EntityIcon> icons;
		if (!options.Show) return icons;

		const entt::registry& registry = scene.GetRegistry();
		for (auto [entity, world] : registry.view<const VizEngine::WorldTransform>(entt::exclude<VizEngine::Inactive>).each())
		{
			if (hidden.contains(entity)) continue;  // Chapter 71c
			const auto add = [&, place = world.GetPosition()](const glm::vec3& tint, const std::string& letter)
			{
				icons.push_back({ entity, place, tint, letter });
			};
			if (const char* icon = FindGameIcon(scene, entity); options.Game && icon)
				add(color, icon);
			else if (options.Cameras && registry.all_of<VizEngine::CameraLens>(entity))
				add(color, Icons::Camera);
			else if (const auto* sun = registry.try_get<VizEngine::DirectionalLight>(entity); options.Sky && sun)
				add(GetLightColor(sun->Diffuse), Icons::Sun);
			else if (const auto* light = registry.try_get<VizEngine::PointLight>(entity); options.Lights && light)
				add(GetLightColor(light->Diffuse), Icons::Bulb);
			else if (options.Sky && registry.all_of<VizEngine::Environment>(entity))
				add(color, Icons::Sky);
		}
		return icons;
	}

	std::set<std::string> ListIconLetters()
	{
		std::set<std::string> letters = { Icons::Camera, Icons::Sun, Icons::Bulb, Icons::Sky, Icons::Component };
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (!type.Icon.empty())
				letters.insert(type.Icon);
		}
		return letters;
	}
}

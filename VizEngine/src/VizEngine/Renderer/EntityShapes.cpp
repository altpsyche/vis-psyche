// VizEngine/src/VizEngine/Renderer/EntityShapes.cpp

#include "EntityShapes.h"
#include "DebugDraw.h"
#include "LightManager.h"
#include "SceneRenderer.h"
#include "ShadowPass.h"
#include "VizEngine/Core/Scene.h"

#include <algorithm>

namespace VizEngine
{
	// The color of a light without its brightness, which can be far above 1
	static glm::vec4 GetLightColor(const glm::vec3& diffuse)
	{
		const float brightness = std::max({ diffuse.r, diffuse.g, diffuse.b });
		return glm::vec4(brightness > 0.0f ? diffuse / brightness : glm::vec3(1.0f), 1.0f);
	}

	static void DrawSun(const SceneRenderer& renderer)
	{
		// Not the component: the hour of the day can decide about the direction, and at night
		// the light comes from the moon (Chapter 58d)
		const LightManager& lights = *renderer.GetLightManager();
		if (!lights.HasDirectionalLight()) return;

		// It has no place. The arrow ends in the middle of the world, where the box is too
		const DirectionalLight& sun = lights.GetDirectionalLight();
		const glm::vec4 color = GetLightColor(sun.Diffuse);
		DebugDraw::Arrow(-5.0f * sun.GetDirection(), glm::vec3(0.0f), color);

		const ShadowData& shadow = renderer.GetShadowPass()->GetLastResult();
		if (shadow.Valid)
			DebugDraw::Frustum(shadow.LightSpaceMatrix, color);
	}

	// Then it has an outline (Chapter 71)
	static bool HasMesh(const Scene& scene, entt::entity entity)
	{
		const std::vector<entt::entity> children = scene.GetChildren(entity);
		return scene.GetRegistry().all_of<MeshRenderer>(entity)
			|| std::any_of(children.begin(), children.end(), [&](entt::entity child) { return HasMesh(scene, child); });
	}

	void DrawEntityShapes(const Scene& scene, entt::entity selected, bool all,
		float aspectRatio, const SceneRenderer* renderer, bool activeCameraToo)
	{
		const auto& registry = scene.GetRegistry();
		// We are inside the view of the active camera, so there is nothing to see. Unless we use another one (Chapter 67b)
		const entt::entity hidden = activeCameraToo ? entt::entity(entt::null) : scene.GetActiveCamera();

		for (auto [entity, world, light] :
			registry.view<const WorldTransform, const PointLight>(entt::exclude<Inactive>).each())
		{
			if (all || entity == selected)
				DebugDraw::Sphere(world.GetPosition(), light.GetRange(), GetLightColor(light.Diffuse));
		}

		for (auto [entity, world, lens] :
			registry.view<const WorldTransform, const CameraLens>(entt::exclude<Inactive>).each())
		{
			if ((all || entity == selected) && entity != hidden)
				DebugDraw::Frustum(scene.GetCamera(entity, aspectRatio).GetViewProjectionMatrix(), glm::vec4(1.0f));
		}

		// The renderer uses only the first one, see LightManager::Collect()
		const auto suns = registry.view<const DirectionalLight>(entt::exclude<Inactive>);
		if (renderer && suns.begin() != suns.end() && (all || *suns.begin() == selected))
			DrawSun(*renderer);

		// The selected entity can be gone. With a mesh, also in one of its children, it has an outline already
		if (registry.valid(selected) && selected != hidden
			&& registry.all_of<WorldTransform>(selected) && !HasMesh(scene, selected))
		{
			DebugDraw::Axes(registry.get<WorldTransform>(selected).Matrix);
		}
	}
}

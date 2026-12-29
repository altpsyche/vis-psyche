// VizEngine/src/VizEngine/Renderer/EntityShapes.cpp

#include "EntityShapes.h"
#include "LightManager.h"
#include "RenderView.h"
#include "SceneRenderer.h"
#include "ShadowPass.h"
#include "VizEngine/Core/ComponentRegistry.h"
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

	void DrawPointLight(const PointLight& light, const ShapeInput& input)
	{
		input.Lines.Sphere(glm::vec3(input.Matrix[3]), light.GetRange(), GetLightColor(light.Diffuse));
	}

	void DrawCamera(const CameraLens&, const ShapeInput& input)
	{
		if (input.World.GetRegistry().all_of<WorldTransform>(input.Entity))
			input.Lines.Frustum(input.World.GetCamera(input.Entity, input.AspectRatio).GetViewProjectionMatrix(), glm::vec4(1.0f));
	}

	void DrawSun(const DirectionalLight&, const ShapeInput& input)
	{
		// The renderer uses only the first one, see LightManager::Collect()
		const auto suns = input.World.GetRegistry().view<const DirectionalLight>(entt::exclude<Inactive>);
		if (!input.Renderer || *suns.begin() != input.Entity) return;

		// Not the component: the hour of the day can decide about the direction, and at night
		// the light comes from the moon (Chapter 58d)
		const LightManager& lights = *input.Renderer->GetLightManager();
		if (!lights.HasDirectionalLight()) return;

		// It has no place. The arrow ends in the middle of the world, where the box is too
		const DirectionalLight& sun = lights.GetDirectionalLight();
		const glm::vec4 color = GetLightColor(sun.Diffuse);
		input.Lines.Arrow(-5.0f * sun.GetDirection(), glm::vec3(0.0f), color);

		const ShadowData& shadow = input.Renderer->GetShadowPass()->GetLastResult();
		if (shadow.Valid)
			input.Lines.Frustum(shadow.LightSpaceMatrix, color);
	}

	// Then it has an outline (Chapter 71)
	static bool HasMesh(const Scene& scene, entt::entity entity)
	{
		const std::vector<entt::entity> children = scene.GetChildren(entity);
		return scene.GetRegistry().all_of<MeshRenderer>(entity)
			|| std::any_of(children.begin(), children.end(), [&](entt::entity child) { return HasMesh(scene, child); });
	}

	void DrawEntityShapes(RenderView& view, const Scene& scene, const std::vector<entt::entity>& selected,
		bool all, float aspectRatio, const SceneRenderer* renderer, bool activeCameraToo)
	{
		const auto& registry = scene.GetRegistry();
		LineList& lines = view.Lines;
		// We are inside the view of the active camera, so there is nothing to see. Unless we use another one (Chapter 67b)
		const entt::entity ours = activeCameraToo ? entt::entity(entt::null) : scene.GetActiveCamera();
		const auto isSelected = [&](entt::entity entity)
		{
			return std::any_of(selected.begin(), selected.end(), [&](entt::entity each)
				{ return each == entity || (registry.valid(each) && scene.IsBelow(entity, each)); });
		};

		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			// EnTT keeps the components of each type in a storage, which has the number of the type
			const auto* entities = type.DrawShape ? registry.storage(type.ID) : nullptr;
			if (!entities) continue;
			for (entt::entity entity : *entities)
			{
				if (entity == ours || view.Hidden.contains(entity) || registry.all_of<Inactive>(entity) || !(all || isSelected(entity))) continue;
				const auto* world = registry.try_get<WorldTransform>(entity);
				type.DrawShape(registry, entity, { scene, entity, world ? world->Matrix : glm::mat4(1.0f), aspectRatio, renderer, lines });
			}
		}

		// A selected entity can be gone. With a mesh, also in one of its children, it has an outline already
		for (entt::entity entity : selected)
		{
			if (registry.valid(entity) && entity != ours && !view.Hidden.contains(entity) && registry.all_of<WorldTransform>(entity) && !HasMesh(scene, entity))
				lines.Axes(registry.get<WorldTransform>(entity).Matrix);
		}
	}
}

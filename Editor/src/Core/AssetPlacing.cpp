// Editor/src/Core/AssetPlacing.cpp

#include "AssetPlacing.h"
#include "Surfaces.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>

#include <utility>

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::Scene;

	std::string UseSky(Scene& scene, const std::string& id)
	{
		entt::registry& registry = scene.GetRegistry();
		// The one that the renderer takes
		const auto skies = registry.view<VizEngine::Environment>(entt::exclude<VizEngine::Inactive>);
		entt::entity entity = skies.begin() != skies.end() ? *skies.begin() : entt::entity(entt::null);
		if (entity != entt::null && registry.all_of<VizEngine::Atmosphere>(entity))
			return "This scene computes its sky from the sun. Remove the Atmosphere of the sky first, then it can use a photo.";
		if (entity == entt::null)
		{
			entity = scene.Create("Sky");
			registry.emplace<VizEngine::Environment>(entity).IBLIntensity = 1.0f;
		}
		registry.get<VizEngine::Environment>(entity).SkyPtr = Assets::GetSky(id);
		return "";
	}

	// Where the ray meets the floor. If it goes up, a place in front of the camera
	static Surface MeetGround(const Ray& ray, float height, float distance)
	{
		const float way = ray.Direction.y != 0.0f ? (height - ray.Origin.y) / ray.Direction.y : -1.0f;
		return { ray.Origin + (way > 0.0f && way < 1000.0f ? way : distance) * ray.Direction };
	}

	std::string DraggedObject::Move(Scene& scene, const std::string& id, const Ray& ray, float ground, const entt::sparse_set& hidden,
		const GizmoOptions& handles, bool useSteps, const EditingOptions& options)
	{
		entt::registry& registry = scene.GetRegistry();
		// After a fault, not again in each frame
		if (id != m_Asset || (m_Fault.empty() && scene.Find(m_ID) == entt::null))
		{
			Remove(scene);
			m_Asset = id;
			const EditResult result = CreateFromAsset(scene, id, entt::null, glm::vec3(0.0f), options);
			m_Fault = result.Fault;
			if (result.Entities.empty()) return m_Fault;
			const entt::entity entity = result.Entities.front();
			registry.emplace<VizEngine::Transient>(entity);
			m_ID = scene.GetID(entity);
			m_Start = registry.get<VizEngine::Transform>(entity);
			m_Corners = GetCorners(scene, { entity });
		}
		const entt::entity entity = scene.Find(m_ID);
		if (entity == entt::null) return m_Fault;

		const Surface surface = SurfaceFinder(scene, { entity }, hidden).Find(ray).value_or(MeetGround(ray, ground, options.Distance));
		const glm::mat3 axes(VizEngine::Transform(glm::vec3(0.0f), m_Start.Rotation).GetModelMatrix());
		const Placement placement = GetPlacement(handles, surface, m_Corners, m_Start.Position, axes, useSteps ? std::optional(glm::vec3(0.0f)) : std::nullopt);
		VizEngine::Transform& transform = registry.get<VizEngine::Transform>(entity);
		transform.Position = m_Start.Position + placement.Way;
		if (handles.TurnToSurface)
			transform.Rotation = GetClosestAngles(placement.Turn * axes, m_Start.Rotation);
		return "";
	}

	EditResult DraggedObject::Drop(Scene& scene)
	{
		const entt::entity entity = scene.Find(m_ID);
		const std::string fault = std::exchange(*this, {}).m_Fault;
		if (entity == entt::null) return { fault, {} };
		scene.GetRegistry().remove<VizEngine::Transient>(entity);
		return { "", { entity } };
	}

	void DraggedObject::Remove(Scene& scene)
	{
		if (const entt::entity entity = scene.Find(m_ID); entity != entt::null)
			scene.Remove(entity);
		*this = {};
	}
}

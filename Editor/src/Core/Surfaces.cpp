// Editor/src/Core/Surfaces.cpp

#include "Surfaces.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Mesh.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>

namespace Editor
{
	using VizEngine::Bounds;
	using VizEngine::Scene;

	// The places of instances are only on the GPU (Chapter 35)
	static const VizEngine::Mesh* GetMesh(const Scene& scene, entt::entity entity)
	{
		const entt::registry& registry = scene.GetRegistry();
		const auto* object = registry.try_get<VizEngine::MeshRenderer>(entity);
		return object && !registry.all_of<VizEngine::Instances>(entity) ? object->MeshPtr.get() : nullptr;
	}

	static void ForBranch(const Scene& scene, entt::entity entity, const std::function<void(entt::entity)>& visit)
	{
		visit(entity);
		for (entt::entity child : scene.GetChildren(entity))
			ForBranch(scene, child, visit);
	}

	// ----- Rays into the scene -----

	SurfaceFinder::SurfaceFinder(const Scene& scene, const std::vector<entt::entity>& ignored, const entt::sparse_set& hidden)
	{
		entt::sparse_set air;
		for (entt::entity entity : ignored)
			ForBranch(scene, entity, [&](entt::entity part) { if (!air.contains(part)) air.push(part); });

		for (entt::entity entity : scene.GetRegistry().view<const VizEngine::MeshRenderer>())
		{
			if (const VizEngine::Mesh* mesh = GetMesh(scene, entity); mesh && !air.contains(entity) && !hidden.contains(entity))
				Add(mesh->GetTriangles(), mesh->GetBounds(), scene.ComputeWorldMatrix(entity), entity);
		}
	}

	void SurfaceFinder::Add(const VizEngine::Triangles& triangles, const Bounds& bounds, const glm::mat4& world, entt::entity entity)
	{
		if (std::abs(glm::determinant(glm::mat3(world))) < 1e-20f) return;  // A scale of 0. There is no way back
		m_Objects.push_back({ &triangles, bounds, glm::inverse(world), entity });
	}

	// Where the ray enters the box. 0 if it starts inside
	static std::optional<float> MeetBox(const Bounds& box, const glm::vec3& origin, const glm::vec3& direction)
	{
		float enter = 0.0f, leave = std::numeric_limits<float>::max();
		for (int i = 0; i < 3; i++)
		{
			const float half = box.HalfSize[i] + 1e-4f;  // The box of a plane has no height
			const float way = box.Center[i] - origin[i];
			if (direction[i] == 0.0f)
			{
				if (std::abs(way) > half) return {};
				continue;
			}
			const float a = (way - half) / direction[i], b = (way + half) / direction[i];
			enter = std::max(enter, std::min(a, b));
			leave = std::min(leave, std::max(a, b));
		}
		if (enter > leave) return {};
		return enter;
	}

	std::optional<Surface> SurfaceFinder::Find(const Ray& ray) const
	{
		// The direction keeps the length that the matrix gives it. So a distance is the same in the mesh and in the world
		struct Candidate { float Distance; const Object* Target; glm::vec3 Origin, Direction; };
		std::vector<Candidate> candidates;
		for (const Object& object : m_Objects)
		{
			const glm::vec3 origin(object.ToMesh * glm::vec4(ray.Origin, 1.0f)), direction(glm::mat3(object.ToMesh) * ray.Direction);
			if (const auto distance = MeetBox(object.Box, origin, direction))
				candidates.push_back({ *distance, &object, origin, direction });
		}
		std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) { return a.Distance < b.Distance; });

		std::optional<Surface> best;
		float bestDistance = std::numeric_limits<float>::max();
		for (const Candidate& candidate : candidates)
		{
			if (candidate.Distance > bestDistance) break;  // All others are behind it
			const auto hit = candidate.Target->Shape->Meet(candidate.Origin, candidate.Direction);
			if (!hit || hit->Distance >= bestDistance) continue;
			bestDistance = hit->Distance;
			// Like a normal in a shader: the inverse, transposed (Chapter 17)
			glm::vec3 normal = glm::normalize(glm::transpose(glm::mat3(candidate.Target->ToMesh)) * hit->Normal);
			if (glm::dot(normal, ray.Direction) > 0.0f)
				normal = -normal;
			best = Surface{ ray.Origin + hit->Distance * ray.Direction, normal, candidate.Target->Entity };
		}
		return best;
	}

	// ----- Falling -----

	std::vector<glm::vec3> GetCorners(const Scene& scene, const std::vector<entt::entity>& entities)
	{
		std::vector<glm::vec3> corners;
		for (entt::entity entity : entities)
		{
			const size_t before = corners.size();
			ForBranch(scene, entity, [&](entt::entity part)
			{
				const VizEngine::Mesh* mesh = GetMesh(scene, part);
				if (!mesh) return;
				const Bounds& box = mesh->GetBounds();
				const glm::mat4 world = scene.ComputeWorldMatrix(part);
				for (int i = 0; i < 8; i++)
				{
					const glm::vec3 side(i & 1 ? 1.0f : -1.0f, i & 2 ? 1.0f : -1.0f, i & 4 ? 1.0f : -1.0f);
					corners.push_back(glm::vec3(world * glm::vec4(box.Center + side * box.HalfSize, 1.0f)));
				}
			});
			if (corners.size() == before)
				corners.push_back(glm::vec3(scene.ComputeWorldMatrix(entity)[3]));
		}
		return corners;
	}

	std::optional<float> GetFall(const SurfaceFinder& finder, const std::vector<glm::vec3>& corners)
	{
		if (corners.empty()) return {};
		glm::vec3 low = corners[0], high = corners[0];
		for (const glm::vec3& corner : corners)
		{
			low = glm::min(low, corner);
			high = glm::max(high, corner);
		}

		// From the middle of its height, so an object that is sunk up to half comes up again.
		// Many rays, because one in the middle could fall through a gap
		std::optional<float> floor;
		constexpr int count = 5;
		for (int x = 0; x < count; x++)
		{
			for (int z = 0; z < count; z++)
			{
				// Not exactly at the edge, or a box beside a wall would stand on top of the wall
				const glm::vec2 part = 0.5f + 0.98f * (glm::vec2(x, z) / (count - 1.0f) - 0.5f);
				const glm::vec3 start(glm::mix(low.x, high.x, part.x), 0.5f * (low.y + high.y) + 0.001f, glm::mix(low.z, high.z, part.y));
				const auto surface = finder.Find({ start, { 0.0f, -1.0f, 0.0f } });
				if (surface && (!floor || surface->Point.y > *floor))
					floor = surface->Point.y;
			}
		}
		if (!floor) return {};
		return *floor - low.y;
	}

	std::vector<std::string> DropEntities(Scene& scene, const std::vector<entt::entity>& entities, const entt::sparse_set& hidden)
	{
		entt::registry& registry = scene.GetRegistry();
		std::vector<std::pair<float, entt::entity>> order;  // A box on another one falls after it
		for (entt::entity entity : entities)
		{
			if (!registry.all_of<VizEngine::Transform>(entity) || hidden.contains(entity)) continue;
			float low = std::numeric_limits<float>::max();
			for (const glm::vec3& corner : GetCorners(scene, { entity }))
				low = std::min(low, corner.y);
			order.push_back({ low, entity });
		}
		std::sort(order.begin(), order.end());

		std::vector<std::string> left;
		for (const auto& [low, entity] : order)
		{
			const auto fall = GetFall(SurfaceFinder(scene, { entity }, hidden), GetCorners(scene, { entity }));
			if (!fall)
			{
				const auto* name = registry.try_get<VizEngine::Name>(entity);
				left.push_back(name ? name->Value : "Entity");
				continue;
			}
			if (std::abs(*fall) < 1e-5f) continue;  // It stands already
			const entt::entity parent = scene.GetParent(entity);
			const glm::mat3 toWorld = parent != entt::null ? glm::mat3(scene.ComputeWorldMatrix(parent)) : glm::mat3(1.0f);
			if (std::abs(glm::determinant(toWorld)) < 1e-20f) continue;
			registry.get<VizEngine::Transform>(entity).Position += glm::inverse(toWorld) * glm::vec3(0.0f, *fall, 0.0f);
		}
		return left;
	}
}

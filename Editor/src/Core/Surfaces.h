// Editor/src/Core/Surfaces.h
// Chapter 71e: Placing — what is below the mouse, and what is below an object.
// Chapter 72: Asset Browser — whose surface it is.

#pragma once

#include "Gizmo.h"

#include <VizEngine/Core/Bounds.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Core/Triangles.h>

#include <optional>
#include <string>
#include <vector>

namespace Editor
{
	/** The meshes that a ray can meet. It keeps pointers to them, so use it at once. */
	class SurfaceFinder
	{
	public:
		SurfaceFinder() = default;

		/**
		 * @param ignored These entities and everything below them are made of air
		 * @param hidden As in the picture (Chapter 71c). A locked floor is still a floor
		 */
		SurfaceFinder(const VizEngine::Scene& scene, const std::vector<entt::entity>& ignored, const entt::sparse_set& hidden);

		void Add(const VizEngine::Triangles& triangles, const VizEngine::Bounds& bounds, const glm::mat4& world, entt::entity entity = entt::null);

		/** The first surface on the way. Its direction points to the side from which the ray comes. */
		std::optional<Surface> Find(const Ray& ray) const;

	private:
		struct Object
		{
			const VizEngine::Triangles* Shape;
			VizEngine::Bounds Box;
			glm::mat4 ToMesh;  // From the world
			entt::entity Entity;  // Chapter 72
		};
		std::vector<Object> m_Objects;
	};

	/** The corners of the boxes of all meshes in these branches, in the world. An entity without a mesh is one point. */
	std::vector<glm::vec3> GetCorners(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities);

	/** How far these corners have to move along Y until they stand. Empty if there is nothing below them. */
	std::optional<float> GetFall(const SurfaceFinder& finder, const std::vector<glm::vec3>& corners);

	/** Each one falls by itself, the lowest first. Returns the names of those with nothing below them. */
	std::vector<std::string> DropEntities(VizEngine::Scene& scene, const std::vector<entt::entity>& entities, const entt::sparse_set& hidden);
}

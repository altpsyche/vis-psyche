// VizEngine/src/VizEngine/Core/Scene.h
// Chapter 15: Scene Management — Scene container for SceneObjects with Render() integration.
// Chapter 51: ECS with EnTT — an entt::registry replaces the vector, handles replace indices.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/SceneObject.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include <entt/entity/registry.hpp>
#include <memory>
#include <string>

namespace VizEngine
{
	/**
	 * Scene owns the entities of the scene and their components (Chapter 51).
	 *
	 * An entity is only a number. Everything the renderer draws has a SceneObject component,
	 * and an application can add components of its own.
	 */
	class VizEngine_API Scene
	{
	public:
		Scene() = default;
		~Scene() = default;

		// Prevent copying (scenes own their entities)
		Scene(const Scene&) = delete;
		Scene& operator=(const Scene&) = delete;

		// Allow moving
		Scene(Scene&&) noexcept = default;
		Scene& operator=(Scene&&) noexcept = default;

		// =====================================================================
		// Modification
		// =====================================================================

		/**
		 * Add a new entity with a SceneObject.
		 * @param mesh The mesh to use (shared ownership)
		 * @param name Optional display name for UI
		 * @return Handle of the entity. It stays correct when other entities are removed
		 */
		entt::entity Add(std::shared_ptr<Mesh> mesh, const std::string& name = "Object");

		/**
		 * Remove an entity with all its components. Does nothing if it is already gone.
		 * @param entity The handle that Add() returned
		 */
		void Remove(entt::entity entity);

		/**
		 * Remove all entities from the scene.
		 */
		void Clear();

		// =====================================================================
		// Access
		// =====================================================================

		/** All entities and their components, for views, get(), emplace() and so on. */
		entt::registry& GetRegistry() { return m_Registry; }
		const entt::registry& GetRegistry() const { return m_Registry; }

		/** Number of entities with a SceneObject. */
		size_t Size() const { return m_Registry.view<const SceneObject>().size(); }

		/** Check if the scene has no objects. */
		bool Empty() const { return Size() == 0; }

		// =====================================================================
		// Scene Operations
		// =====================================================================

		/**
		 * Update all objects (placeholder for future animation/physics).
		 * @param deltaTime Time since last frame in seconds
		 */
		void Update(float deltaTime);

		/**
		 * Render all active objects in the scene.
		 * @param renderer The renderer to use for draw calls
		 * @param shader The shader program to use
		 * @param camera The camera for view/projection matrices
		 */
		void Render(Renderer& renderer, Shader& shader, const Camera& camera);

	private:
		entt::registry m_Registry;
	};
}


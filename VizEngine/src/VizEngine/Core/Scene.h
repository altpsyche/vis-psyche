// VizEngine/src/VizEngine/Core/Scene.h
// Chapter 15: Scene Management — Scene container for the objects of the scene.
// Chapter 51: ECS with EnTT — an entt::registry replaces the vector, handles replace indices.
// Chapter 52: Core Components — entities are built from small components. The scene has cameras.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Components.h"
#include "VizEngine/Core/Transform.h"
#include "VizEngine/Core/Camera.h"
#include <entt/entity/registry.hpp>
#include <memory>
#include <string>

namespace VizEngine
{
	/**
	 * Scene owns the entities of the scene and their components (Chapter 51).
	 *
	 * An entity is only a number. Its components decide what it is: a Transform and a MeshRenderer
	 * make an object, a Transform and a PointLight make a lamp (Chapter 52).
	 * An application can add components of its own.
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
		 * Create an entity that has only a Name. Add the components it needs (Chapter 52).
		 */
		entt::entity Create(const std::string& name);

		/**
		 * Add a new entity with a Transform and a MeshRenderer.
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
		 * Switch an entity on or off by removing or adding Disabled (Chapter 52).
		 */
		void SetEnabled(entt::entity entity, bool enabled);
		bool IsEnabled(entt::entity entity) const { return !m_Registry.all_of<Disabled>(entity); }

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

		/**
		 * The camera that a Transform and a CameraLens describe, for this frame (Chapter 52).
		 * Without one of them it is a default camera. A camera has no roll and no scale.
		 */
		Camera GetCamera(entt::entity entity, float aspectRatio) const;

	private:
		entt::registry m_Registry;
	};
}


// VizEngine/src/VizEngine/Core/Components.h
// Chapter 52: Core Components — the parts that SceneObject was made of, and the lens of a camera.
// Chapter 53: Systems Architecture — Hierarchy, and the results of the world transform system.
// Chapter 56b: Shared Materials — many entities can use one material.
// Transform, PointLight and DirectionalLight are components too. They stay in their own files.

#pragma once

#include "VizEngine/Core/Material.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Transform.h"
#include "VizEngine/OpenGL/VertexBuffer.h"
#include <entt/entity/entity.hpp>
#include <memory>
#include <string>

namespace VizEngine
{
	// Display name. The object list of the Sandbox shows the entities that have one
	struct Name
	{
		std::string Value;
	};

	// Draws a mesh at the Transform of the entity
	struct MeshRenderer
	{
		// Both are shared. A change of the material affects every entity that uses it (Chapter 56b)
		std::shared_ptr<Mesh> MeshPtr;
		std::shared_ptr<Material> Surface = std::make_shared<Material>();  // Never nullptr
	};

	// Draws the mesh of the MeshRenderer once per matrix in the buffer (Chapter 35).
	// The buffer must be linked to that mesh. A Transform has no effect on the instances
	struct Instances
	{
		int Count = 0;
		std::shared_ptr<VertexBuffer> Matrices;
	};

	// What a camera needs besides a Transform
	struct CameraLens
	{
		float FOV = 45.0f;  // Vertical, in degrees
		float NearPlane = 0.1f;
		float FarPlane = 100.0f;
	};

	// Without data: it only matters whether an entity has it.
	// The renderer leaves out meshes and lights that are disabled, and everything below them
	struct Disabled {};

	// Connects an entity with its parent and its children (Chapter 53).
	// Only Scene::SetParent() writes it, because each link has a counterpart in another entity
	struct Hierarchy
	{
		entt::entity Parent = entt::null;
		entt::entity FirstChild = entt::null;
		entt::entity LastChild = entt::null;
		entt::entity Previous = entt::null;  // The children of one parent form a list
		entt::entity Next = entt::null;
	};

	// Scene::UpdateWorldTransforms() writes the next two. Everybody else only reads them (Chapter 53)

	// Where the entity is in the world. Transform says where it is relative to its parent
	struct WorldTransform
	{
		glm::mat4 Matrix = glm::mat4(1.0f);

		// What Matrix was computed from. If it is still the same, there is nothing to do
		Transform Local;
		entt::entity Parent = entt::null;

		glm::vec3 GetPosition() const { return glm::vec3(Matrix[3]); }
	};

	// The entity or one of its ancestors is Disabled. This is what the renderer asks for
	struct Inactive {};
}

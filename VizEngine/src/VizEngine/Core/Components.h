// VizEngine/src/VizEngine/Core/Components.h
// Chapter 52: Core Components — the parts that SceneObject was made of, and the lens of a camera.
// Chapter 53: Systems Architecture — Hierarchy, and the results of the world transform system.
// Chapter 56b: Shared Materials — many entities can use one material.
// Chapter 58b: Environment — the sky, and how the picture is finished.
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
	class Sky;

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

	// The sky and the light that comes from it (Chapter 58b).
	// A scene uses one environment at a time: the renderer takes the newest one that is active
	struct Environment
	{
		std::shared_ptr<Sky> SkyPtr;  // nullptr: only the background color, and no light from the sky
		float IBLIntensity = 0.3f;
		glm::vec3 GroundColor = glm::vec3(0.15f, 0.15f, 0.2f);  // For surfaces that look down (Chapter 38)
		float GroundIntensity = 0.5f;
		glm::vec3 Background = glm::vec3(0.1f, 0.1f, 0.15f);
	};

	// What happens to the finished picture (Chapters 39 to 41). Only works next to an Environment.
	// How bright the display is belongs to the user, so gamma is not here (Chapter 58b)
	struct PostProcessing
	{
		float Exposure = 1.0f;
		int ToneMapping = 3;  // ACES. The names are in ComponentRegistry.cpp
		float WhitePoint = 4.0f;

		float BloomThreshold = 1.5f;
		float BloomKnee = 0.5f;
		float BloomIntensity = 0.04f;  // 0: no bloom
		int BloomBlurPasses = 5;

		bool ColorGrading = false;
		float LUTContribution = 1.0f;
		float Saturation = 1.0f;
		float Contrast = 1.0f;
		float Brightness = 0.0f;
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

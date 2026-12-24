// VizEngine/src/VizEngine/Core/Components.h
// Chapter 52: Core Components — the parts that SceneObject was made of, and the lens of a camera.
// Transform, PointLight and DirectionalLight are components too. They stay in their own files.

#pragma once

#include "VizEngine/Core/Material.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/OpenGL/VertexBuffer.h"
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
		std::shared_ptr<Mesh> MeshPtr;  // Shared - many entities can use the same mesh
		Material Surface = {};          // A copy of its own, so a change affects only this entity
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
	// The renderer leaves out meshes and lights that are disabled
	struct Disabled {};
}

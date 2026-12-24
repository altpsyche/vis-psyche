// VizEngine/src/VizEngine/Core/SceneObject.h
// Chapter 15: Scene Management — SceneObject bundles mesh, transform, and material for rendering.
// Chapter 34: Normal Mapping — NormalTexturePtr added.
// Chapter 35: Instancing — InstanceCount field for hardware-instanced draws.
// Chapter 37: PBR Implementation — Metallic added.
// Chapter 42: Material System — MaterialRef field for the production material pipeline.
// Chapter 42b: glTF Material Maps — metallic-roughness, occlusion and emissive maps added.
// Chapter 51: ECS with EnTT — a component of an entity instead of an element of a vector.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Transform.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/OpenGL/Texture.h"
#include "glm.hpp"
#include <memory>

namespace VizEngine
{
	// Forward declaration
	class RenderMaterial;

	/**
	 * SceneObject bundles everything needed to render an object in the scene.
	 *
	 * Material properties can be specified in two ways:
	 * 1. Direct properties (Color, Roughness, Metallic) - Simple, good for learning
	 * 2. RenderMaterial reference - A material of its own (Chapter 42)
	 *
	 * The SceneRenderer draws with the direct properties and does not read MaterialRef yet.
	 * Code that draws objects itself can use it.
	 *
	 * Since Chapter 51 this is a component: an entity with a SceneObject is drawn.
	 */
	struct VizEngine_API SceneObject
	{
		// Geometry
		std::shared_ptr<Mesh> MeshPtr;              // Shared - many objects can use same mesh

		// Transform
		Transform ObjectTransform;                   // Position, rotation, scale (unique per object)

		// Material (Option 1: Direct properties - simple, for learning)
		glm::vec4 Color = glm::vec4(1.0f);          // Per-object tint color / albedo
		float Roughness = 0.5f;                      // 0 = smooth, 1 = rough
		float Metallic = 0.0f;                       // 0 = dielectric, 1 = metal
		std::shared_ptr<Texture> TexturePtr;        // Optional albedo texture

		// glTF material maps: each one left null falls back to the scalar or interpolated value above
		std::shared_ptr<Texture> NormalTexturePtr;
		std::shared_ptr<Texture> MetallicRoughnessTexturePtr;
		std::shared_ptr<Texture> OcclusionTexturePtr;

		// Light the surface gives off itself: factor * map. No upper limit, black = none
		std::shared_ptr<Texture> EmissiveTexturePtr;
		glm::vec3 EmissiveFactor = glm::vec3(0.0f);

		// Material (Option 2: a material of its own, not read by the SceneRenderer yet)
		std::shared_ptr<RenderMaterial> MaterialRef;

		// Instancing (Chapter 35)
		int InstanceCount = 0;                       // 0 = normal draw, >0 = instanced draw

		// State
		bool Active = true;                          // Enable/disable rendering
		std::string Name = "Object";                 // Display name for UI

		// Helper to check if using material reference
		bool HasMaterialRef() const { return MaterialRef != nullptr; }

		SceneObject() = default;

		SceneObject(std::shared_ptr<Mesh> mesh)
			: MeshPtr(mesh) {}

		SceneObject(std::shared_ptr<Mesh> mesh, const Transform& transform)
			: MeshPtr(mesh), ObjectTransform(transform) {}

		SceneObject(std::shared_ptr<Mesh> mesh, const Transform& transform, const glm::vec4& color)
			: MeshPtr(mesh), ObjectTransform(transform), Color(color) {}
	};
}


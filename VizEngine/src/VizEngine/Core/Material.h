// VizEngine/src/VizEngine/Core/Material.h
// Chapter 20: Model Loader Materials — material struct for glTF models.
// Chapter 34: Normal Mapping — NormalTexture added.
// Chapter 37: PBR Implementation — Metallic added.
// Chapter 42b: glTF Material Maps — the remaining maps, emissive, alpha mode and Bind() added.
// Chapter 52b: Finishing the Material — the render passes read all fields. BindAlpha() replaces Bind().

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/OpenGL/Texture.h"
#include "glm.hpp"
#include <memory>
#include <string>

namespace VizEngine
{
	// Forward declaration
	class Shader;

	/**
	 * PBR Material using the metallic-roughness workflow (glTF standard).
	 * 
	 * This is separate from the Phong Material in Light.h.
	 * Use this for models loaded from glTF files.
	 */
	struct VizEngine_API Material
	{
		std::string Name = "Unnamed";

		// PBR base properties
		glm::vec4 BaseColor = glm::vec4(1.0f);  // RGBA albedo color
		float Metallic = 0.0f;                   // 0 = dielectric, 1 = metal
		float Roughness = 0.5f;                  // 0 = smooth/mirror, 1 = rough
		float AO = 1.0f;                         // Ambient occlusion (1.0 = no occlusion)

		// Textures (nullptr if not present)
		std::shared_ptr<Texture> BaseColorTexture = nullptr;
		std::shared_ptr<Texture> MetallicRoughnessTexture = nullptr;  // G=roughness, B=metallic
		std::shared_ptr<Texture> NormalTexture = nullptr;
		std::shared_ptr<Texture> OcclusionTexture = nullptr;
		std::shared_ptr<Texture> EmissiveTexture = nullptr;

		// Emissive
		glm::vec3 EmissiveFactor = glm::vec3(0.0f);

		// Alpha mode
		enum class AlphaMode { Opaque, Mask, Blend };
		AlphaMode Alpha = AlphaMode::Opaque;
		float AlphaCutoff = 0.5f;

		// Double-sided rendering
		bool DoubleSided = false;

		Material() = default;

		// Simple constructor with just color
		explicit Material(const glm::vec4& baseColor)
			: BaseColor(baseColor) {}

		// Constructor with color and metallic/roughness
		Material(const glm::vec4& baseColor, float metallic, float roughness)
			: BaseColor(baseColor), Metallic(metallic), Roughness(roughness) {}

		// Upload what decides about the shape: opacity, cutoff and the texture with the alpha channel.
		// For the passes that need no other part of the material (Chapter 52b)
		void BindAlpha(Shader& shader) const;

		// Blended over the picture, after all opaque objects. An alpha below 1 is enough,
		// except for a mask, where it only moves the cutoff
		bool IsTransparent() const
		{
			return Alpha == AlphaMode::Blend || (Alpha == AlphaMode::Opaque && BaseColor.a < 1.0f);
		}

		// Opacity below which there is no surface. 0 = keep everything
		float GetCutoff() const { return Alpha == AlphaMode::Mask ? AlphaCutoff : 0.0f; }

		// Helper methods
		bool HasBaseColorTexture() const { return BaseColorTexture != nullptr; }
		bool HasMetallicRoughnessTexture() const { return MetallicRoughnessTexture != nullptr; }
		bool HasNormalTexture() const { return NormalTexture != nullptr; }
		bool HasOcclusionTexture() const { return OcclusionTexture != nullptr; }
		bool HasEmissiveTexture() const { return EmissiveTexture != nullptr; }
		bool HasAnyTexture() const 
		{ 
			return HasBaseColorTexture() || HasMetallicRoughnessTexture() || 
			       HasNormalTexture() || HasOcclusionTexture() || HasEmissiveTexture(); 
		}
	};
}



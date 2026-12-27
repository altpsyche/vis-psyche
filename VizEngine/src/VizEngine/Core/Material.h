// VizEngine/src/VizEngine/Core/Material.h
// Chapter 20: Model Loader Materials — material struct for glTF models.
// Chapter 34: Normal Mapping — NormalTexture added.
// Chapter 37: PBR Implementation — Metallic added.
// Chapter 42b: glTF Material Maps — the remaining maps, emissive and AO added.
// Chapter 42c: Alpha and Double-Sided Surfaces — alpha mode, cutoff and double-sided added.
// Chapter 52: Core Components — part of MeshRenderer. BindAlpha(), IsTransparent() and GetCutoff() come from SceneObject.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/OpenGL/Texture.h"
#include "glm.hpp"
#include <memory>
#include <string>

namespace VizEngine
{
    class Shader;

    struct VizEngine_API Material
    {
        std::string Name = "Unnamed";

        // PBR base properties
        glm::vec4 BaseColor = glm::vec4(1.0f);  // RGBA albedo tint
        float     Metallic = 0.0f;               // 0 = dielectric, 1 = metal
        float     Roughness = 0.5f;              // 0 = smooth/mirror, 1 = rough/matte
        float     AO = 1.0f;                     // Ambient occlusion (1.0 = no occlusion)

        // Textures (nullptr if not present)
        std::shared_ptr<Texture> BaseColorTexture = nullptr;
        std::shared_ptr<Texture> MetallicRoughnessTexture = nullptr;  // G=roughness, B=metallic
        std::shared_ptr<Texture> NormalTexture = nullptr;
        std::shared_ptr<Texture> OcclusionTexture = nullptr;          // R=occlusion
        std::shared_ptr<Texture> EmissiveTexture = nullptr;

        // Emissive
        glm::vec3 EmissiveFactor = glm::vec3(0.0f);

        // Alpha mode
        enum class AlphaMode { Opaque, Mask, Blend };
        AlphaMode Alpha = AlphaMode::Opaque;
        float     AlphaCutoff = 0.5f;

        // Double-sided rendering
        bool DoubleSided = false;

        Material() = default;

        explicit Material(const glm::vec4& baseColor)
            : BaseColor(baseColor) {}

        Material(const glm::vec4& baseColor, float metallic, float roughness)
            : BaseColor(baseColor), Metallic(metallic), Roughness(roughness) {}

        // Upload what decides about the shape: opacity, cutoff and the texture with the alpha channel.
        // For the passes that need no other part of the material
        void BindAlpha(Shader& shader) const;

        // Blended over the picture, after all opaque objects. An alpha below 1 is enough,
        // except for a mask, where it only moves the cutoff
        bool IsTransparent() const
        {
            return Alpha == AlphaMode::Blend || (Alpha == AlphaMode::Opaque && BaseColor.a < 1.0f);
        }

        // Opacity below which there is no surface. 0 = keep everything
        float GetCutoff() const { return Alpha == AlphaMode::Mask ? AlphaCutoff : 0.0f; }
    };

}  // namespace VizEngine

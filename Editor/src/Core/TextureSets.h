// Editor/src/Core/TextureSets.h
// Chapter 72h: New Assets — which textures belong together, and where each one goes in a material.

#pragma once

#include <memory>
#include <string>
#include <vector>

namespace VizEngine { struct Material; }

namespace Editor
{
	/** The textures of one material, by their IDs. An empty one is not there. */
	struct TextureSet
	{
		std::string Name = "new material";  // Such as "brick" for brick_diff_1k.jpg and brick_nor_gl_1k.jpg
		std::string Color = {};
		std::string MetallicRoughness = {};
		std::string Normal = {};
		std::string Occlusion = {};
		std::string Emissive = {};
		bool HasMetallic = false;  // Or MetallicRoughness is a gray picture with the roughness only
	};

	/**
	 * Sorts textures by the words at the end of their names. One without a word that we know is a color.
	 * @param leftOut Gets those without a place in a material, such as normal maps for DirectX
	 */
	std::vector<TextureSet> FindTextureSets(const std::vector<std::string>& ids, std::vector<std::string>& leftOut);

	/** Loads the textures. */
	std::shared_ptr<VizEngine::Material> MakeMaterial(const TextureSet& set);
}

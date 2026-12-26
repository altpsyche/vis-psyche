// VizEngine/src/VizEngine/Core/JsonFiles.h
// Chapter 59: Scene Files — what the files for components, materials and scenes have in common.
// Only for the .cpp files of the engine. Applications use ComponentFile.h, Assets.h and SceneFile.h

#pragma once

#include "VizEngine/Core/UUID.h"
#include "json.hpp"  // Comes with tinygltf

#include <entt/entity/registry.hpp>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace VizEngine
{
	struct Material;

	// Keeps the order of the entries. With float instead of double, 0.3 is written as 0.3 and not as 0.30000001192092896
	using json = nlohmann::basic_json<nlohmann::ordered_map, std::vector, std::string, bool, int64_t, uint64_t, float>;

	// What the components of one entity cannot know: the rest of the file
	struct FileContext
	{
		std::map<UUID, entt::entity> Entities;             // Everything that a reference can point to
		std::vector<std::shared_ptr<Material>> Materials;  // Those without a file of their own
		bool HasMaterials = false;                         // Only a scene file has a place for them
	};

	json WriteComponents(entt::registry& registry, entt::entity entity, FileContext& context);
	void ReadComponents(const json& components, entt::registry& registry, entt::entity entity, const FileContext& context);

	json WriteMaterial(const Material& material);
	void ReadMaterial(const json& root, const std::string& file, Material& material);  // The file is for the log

	// First into a second file: if this fails halfway, the old one is still there (Chapter 55b)
	bool WriteJson(const std::filesystem::path& file, const json& root);
}

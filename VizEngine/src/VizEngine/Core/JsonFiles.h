// VizEngine/src/VizEngine/Core/JsonFiles.h
// Chapter 59: Scene Files — what the files for components, materials and scenes have in common.
// Chapter 60: Prefabs — the contents of a prefab, and what its file has in common with a scene file.
// Only for the .cpp files of the engine. Applications use ComponentFile.h, Assets.h and SceneFile.h

#pragma once

#include "VizEngine/Core/UUID.h"
#include "json.hpp"  // Comes with tinygltf

#include <entt/entity/registry.hpp>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace VizEngine
{
	struct Material;
	class Scene;

	// Keeps the order of the entries. With float instead of double, 0.3 is written as 0.3 and not as 0.30000001192092896
	using json = nlohmann::basic_json<nlohmann::ordered_map, std::vector, std::string, bool, int64_t, uint64_t, float>;

	// What the components of one entity cannot know: the rest of the file
	struct FileContext
	{
		std::map<UUID, entt::entity> Entities;             // For reading: everything that a reference can point to
		std::map<entt::entity, UUID> IDs;                  // For writing: what each entity is called in this file (Chapter 60)
		std::vector<std::shared_ptr<Material>> Materials;  // Those without a file of their own
		bool HasMaterials = false;                         // Only a scene file has a place for them
	};

	json WriteComponents(entt::registry& registry, entt::entity entity, FileContext& context);
	void ReadComponents(const json& components, entt::registry& registry, entt::entity entity, const FileContext& context);

	// What a prefab file contains (Chapter 60). It never changes: a new version of the file is a new object
	struct Prefab
	{
		std::string Path;
		bool IsMissing = false;  // Or not readable. Then the rest is empty

		json Entities;           // The first one is the root
		std::vector<std::shared_ptr<Material>> Materials;  // All copies share them
		UUID RootID;
		json Root;               // The components of the root, written by us. To see what is different at a copy
	};

	// False if the file is missing or makes no sense. The log says why
	bool ReadPrefab(const std::filesystem::path& file, Prefab& prefab);

	// The root of a copy as an entry of a scene file: only what is different from the prefab (Chapter 60)
	void WriteDifferences(json& entry, entt::registry& registry, entt::entity root, const Prefab& prefab, FileContext& context);
	void ReadDifferences(const json& entry, entt::registry& registry, entt::entity root, const FileContext& context);

	// The parts of a scene file that a prefab file has too (Chapter 60)
	std::vector<entt::entity> CollectSaved(const Scene& scene, entt::entity entity);  // With everything below it
	void WriteEntities(json& root, Scene& scene, const std::vector<entt::entity>& saved, FileContext& context);
	bool ReadRoot(const std::filesystem::path& file, json& root);
	void ReadMaterials(const json& root, const std::string& file, FileContext& context);
	std::optional<UUID> ReadID(const json& object, const char* key);
	entt::entity CreateCopy(Scene& scene, const std::shared_ptr<const Prefab>& prefab, const UUID& id);

	json WriteMaterial(const Material& material);
	void ReadMaterial(const json& root, const std::string& file, Material& material);  // The file is for the log

	// First into a second file: if this fails halfway, the old one is still there (Chapter 55b)
	bool WriteJson(const std::filesystem::path& file, const json& root);
}

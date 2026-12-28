// VizEngine/src/VizEngine/Core/JsonFiles.h
// Chapter 59: Scene Files — what the files for components, materials and scenes have in common.
// Chapter 60: Prefabs — the contents of a prefab, and what its file has in common with a scene file.
// Chapter 60b: Editing Prefabs — prefabs inside of a prefab.
// Chapter 67c: Preferences — single fields, for objects that are no components.
// Chapter 69b: Editing Entities — IsComplete and CollectIDs, for the copies in a text.
// Chapter 69c: Changes in Copies — what is different at each part of a copy.
// Chapter 69d: Missing Prefabs — a scene keeps what it says about missing parts.
// Chapter 70: Inspector — WriteFields.
// Chapter 70b: Values of Copies — the parents of all parts.
// Only for the .cpp files of the engine. Applications use ComponentFile.h, Assets.h and SceneFile.h

#pragma once

#include "VizEngine/Core/ComponentRegistry.h"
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
	struct PrefabPart;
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
		bool IsQuiet = false;                              // No warnings, because nothing is saved (Chapter 60b)
		bool KeepsMissing = false;                         // IDs of missing parts stay. Only in scenes, prefab files have other IDs (Chapter 69d)
	};

	FileContext MakeContext(entt::registry& registry);  // With all entities of a scene
	json WriteFields(const ComponentType& type, entt::registry& registry, entt::entity entity, FileContext& context);  // One component (Chapter 70)
	json WriteComponents(entt::registry& registry, entt::entity entity, FileContext& context);
	void ReadComponents(const json& components, entt::registry& registry, entt::entity entity, const FileContext& context);

	// One field of any object (Chapter 67c). Without an entry, the value stays
	void WriteField(json& object, const ComponentField& field, const FieldValue& value);
	void ReadField(const json& object, const ComponentField& field, const FieldValue& value);

	// What a prefab file contains (Chapter 60). It never changes: a new version of the file is a new object
	struct Prefab
	{
		std::string Path;
		bool IsMissing = false;  // Or not readable. Then the rest is empty

		json Entities;           // The first one is the root
		std::vector<std::shared_ptr<Material>> Materials;  // All copies share them
		UUID RootID;
		json Root;               // The components of the root, written by us. To see what is different at a copy

		// The prefabs inside, by path. If one of them changes, this one gets a new object too (Chapter 60b)
		std::map<std::string, std::shared_ptr<const Prefab>> Nested;

		// Like Root, for each part of an untouched copy, also inside of nested prefabs (Chapter 69c). By the ID in this file
		std::map<UUID, json> Parts;
		std::vector<std::shared_ptr<Material>> AllMaterials;  // First ours, then those of the nested prefabs
		std::map<UUID, UUID> Parents;  // Of each part, by the IDs in this file (Chapter 70b)
	};

	// False if the file is missing or makes no sense. The log says why
	bool ReadPrefab(const std::filesystem::path& file, Prefab& prefab);
	bool ConnectPrefab(Prefab& prefab);  // Fill in everything from Root on. False if it contains itself (Chapter 60b)

	// Chapter 69b
	bool IsComplete(const Prefab& prefab);  // No file is missing, also not inside
	bool HasMissing(const entt::registry& registry);  // The same question for all copies of a scene (Chapter 69d)
	std::vector<UUID> CollectIDs(const Prefab& prefab);  // Of everything in the file, also inside of nested prefabs. The root comes first

	// The ID of a part in the scene, or in the file of a copy further out (Chapter 60b)
	UUID GetPartID(const entt::registry& registry, const PrefabPart& part, entt::entity fileOf = entt::null);

	// The root of a copy (Chapter 60) or one of its parts (Chapter 69c): only what is different from the prefab
	void WriteDifferences(json& entry, entt::registry& registry, entt::entity entity, entt::entity root, const Prefab& prefab, FileContext& context);
	void ReadDifferences(const json& entry, entt::registry& registry, entt::entity entity, const FileContext& context);

	// The whole copy as an entry of a scene file or of a prefab file: the root, and "Parts" (Chapter 69c)
	void WriteCopy(json& entry, Scene& scene, entt::entity root, FileContext& context);
	void ReadCopy(const json& entry, Scene& scene, entt::entity root, const FileContext& context);
	void RemoveParts(const json& entry, Scene& scene, entt::entity root);  // Those that the entry says are gone. Comes before ReadCopy()

	// The parts of a scene file that a prefab file has too (Chapter 60)
	std::vector<entt::entity> CollectSaved(const Scene& scene, entt::entity entity);  // With everything below it
	// Parts are left out, except for those of the given copy (Chapter 60b)
	void WriteEntities(json& root, Scene& scene, const std::vector<entt::entity>& saved, FileContext& context, entt::entity copy = entt::null);
	bool ReadRoot(const std::filesystem::path& file, json& root);
	void ReadMaterials(const json& root, const std::string& file, FileContext& context);
	std::optional<UUID> ReadID(const json& object, const char* key);
	const json& FindObject(const json& entry, const char* key);  // Empty if there is none (Chapter 60b)
	entt::entity CreateCopy(Scene& scene, const std::shared_ptr<const Prefab>& prefab, const UUID& id);

	json WriteMaterial(const Material& material);
	void ReadMaterial(const json& root, const std::string& file, Material& material);  // The file is for the log

	// First into a second file: if this fails halfway, the old one is still there (Chapter 55b)
	bool WriteJson(const std::filesystem::path& file, const json& root);
}

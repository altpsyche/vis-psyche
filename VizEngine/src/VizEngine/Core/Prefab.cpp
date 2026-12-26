#include "Prefab.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Components.h"
#include "JsonFiles.h"
#include "Paths.h"
#include "Scene.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <map>

namespace fs = std::filesystem;

namespace VizEngine
{
	using MaterialMap = std::map<std::shared_ptr<Material>, std::shared_ptr<Material>>;

	// Every field of the entity that points to a material in the map gets the new one
	static void ReplaceMaterials(entt::registry& registry, entt::entity entity, const MaterialMap& materials)
	{
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			void* component = type.Find(registry, entity);
			if (!component) continue;
			for (const ComponentField& field : type.Fields)
			{
				const FieldValue value = field.Get(component);
				auto* const* material = std::get_if<std::shared_ptr<Material>*>(&value);
				if (!material) continue;

				const auto other = materials.find(**material);
				if (other != materials.end()) **material = other->second;
			}
		}
	}

	bool SaveAsPrefab(Scene& scene, entt::entity entity, const std::string& path)
	{
		entt::registry& registry = scene.GetRegistry();
		const fs::path file = Paths::Resolve(Assets::CleanID(path));
		if (file.empty() || fs::exists(file))
		{
			VP_CORE_ERROR("Cannot save a prefab as \"{}\". The file exists already, or the path is wrong", path);
			return false;
		}
		if (!registry.valid(entity)) return false;

		const std::vector<entt::entity> saved = CollectSaved(scene, entity);
		if (saved.empty() || std::any_of(saved.begin(), saved.end(), [&](entt::entity each) { return registry.any_of<PrefabCopy, PrefabPart>(each); }))
		{
			VP_CORE_ERROR("Cannot save this as a prefab. It is not saved with the scene, or there is a copy of a prefab in it");
			return false;
		}

		json root;
		FileContext context;
		WriteEntities(root, scene, saved, context);

		// The place and what is going on right now belong to this copy, not to the prefab
		json& components = root["Entities"][0]["Components"];
		if (components.contains("Transform"))
			components["Transform"]["Position"] = { 0.0f, 0.0f, 0.0f };
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			for (const ComponentField& field : type.Fields)
			{
				if (field.Hidden && components.contains(type.Name))
					components[type.Name].erase(field.Name);
			}
		}
		if (!WriteJson(file, root)) return false;

		const auto prefab = Assets::LoadPrefab(path);
		if (prefab->IsMissing) return false;

		// The same as in every other copy: the IDs, and the materials that all copies share
		MaterialMap materials;
		for (size_t i = 0; i < context.Materials.size(); i++)
			materials[context.Materials[i]] = prefab->Materials[i];
		const UUID id = scene.GetID(entity);
		for (entt::entity each : saved)
		{
			ReplaceMaterials(registry, each, materials);
			if (each == entity) continue;

			UUID& partID = registry.get<Identity>(each).ID;
			registry.emplace<PrefabPart>(each, partID);
			partID = UUID::Combine(id, partID);
		}
		registry.emplace<PrefabCopy>(entity, prefab);
		VP_CORE_INFO("Saved {} entities to {}", saved.size(), prefab->Path);
		return true;
	}

	bool ReadPrefab(const fs::path& file, Prefab& prefab)
	{
		const std::string name = Paths::ToUtf8(file);
		json root;
		if (!ReadRoot(file, root)) return false;

		// Every copy needs the same IDs each time, so we cannot invent one for an entity
		entt::registry registry;  // Only for the root, see below
		FileContext context;
		context.HasMaterials = true;
		for (const json& entry : root["Entities"])
		{
			const auto id = ReadID(entry, "ID");
			if (!id || context.Entities.contains(*id))
			{
				VP_CORE_ERROR("{}: \"ID\" of an entity is missing, wrong or used twice", name);
				return false;
			}
			if (entry.contains("Prefab"))
			{
				VP_CORE_ERROR("{}: a prefab cannot contain another one yet", name);
				return false;
			}
			const entt::entity entity = registry.create();
			context.Entities[*id] = entity;
			context.IDs[entity] = *id;
		}
		if (context.Entities.empty())
		{
			VP_CORE_ERROR("{} has no entities", name);
			return false;
		}
		ReadMaterials(root, name, context);
		prefab.Entities = std::move(root["Entities"]);
		prefab.Materials = context.Materials;
		prefab.RootID = *ReadID(prefab.Entities[0], "ID");

		// Not the text in the file: an angle can come back with another last digit (Chapter 58),
		// and what the file leaves out has a default
		const entt::entity first = context.Entities[prefab.RootID];
		if (const auto components = prefab.Entities[0].find("Components"); components != prefab.Entities[0].end() && components->is_object())
			ReadComponents(*components, registry, first, context);
		prefab.Root = WriteComponents(registry, first, context);
		return true;
	}

	entt::entity CreateCopy(Scene& scene, const std::shared_ptr<const Prefab>& prefab, const UUID& id)
	{
		// As in LoadScene(): entities, components, parents. The IDs in the context are those of the prefab file
		entt::registry& registry = scene.GetRegistry();
		FileContext context;
		context.Materials = prefab->Materials;
		std::vector<entt::entity> created;
		for (const json& entry : prefab->Entities)
		{
			const UUID inFile = *ReadID(entry, "ID");
			created.push_back(scene.CreateWithID(created.empty() ? id : UUID::Combine(id, inFile)));
			context.Entities[inFile] = created.back();
		}

		if (created.empty())  // The file is missing. Keep the place for it
		{
			created.push_back(scene.CreateWithID(id));
			registry.emplace<Name>(created[0], prefab->Path);
			registry.emplace<Transform>(created[0]);
		}
		const entt::entity root = created[0];

		for (size_t i = 0; i < prefab->Entities.size(); i++)
		{
			const auto components = prefab->Entities[i].find("Components");
			if (components != prefab->Entities[i].end() && components->is_object())
				ReadComponents(*components, registry, created[i], context);
		}

		for (size_t i = 1; i < created.size(); i++)
		{
			// Everything has to be below the root
			const auto parentID = ReadID(prefab->Entities[i], "Parent");
			const auto parent = parentID ? context.Entities.find(*parentID) : context.Entities.end();
			if (parent == context.Entities.end() || !scene.SetParent(created[i], parent->second, false))
			{
				VP_CORE_WARN("{}: an entity has no parent that is possible. It is now below the root", prefab->Path);
				scene.SetParent(created[i], root, false);
			}
		}

		for (size_t i = 1; i < created.size(); i++)
			registry.emplace<PrefabPart>(created[i], *ReadID(prefab->Entities[i], "ID"));
		registry.emplace<PrefabCopy>(root, prefab);
		return root;
	}

	entt::entity AddPrefab(Scene& scene, const std::string& path)
	{
		const auto prefab = Assets::GetPrefab(path);
		return prefab->IsMissing ? entt::null : CreateCopy(scene, prefab, UUID::Create());
	}

	void UnpackPrefab(Scene& scene, entt::entity root)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(root) || !registry.all_of<PrefabCopy>(root)) return;

		// Materials without a file belong to the prefab and all its copies, so this branch needs its own
		MaterialMap materials;
		for (const auto& material : registry.get<PrefabCopy>(root).Source->Materials)
			materials[material] = std::make_shared<Material>(*material);

		std::vector<entt::entity> parts;
		for (entt::entity part : registry.view<PrefabPart>())
		{
			if (scene.GetPrefabRoot(part) == root) parts.push_back(part);
		}
		for (entt::entity part : parts)
		{
			ReplaceMaterials(registry, part, materials);
			registry.remove<PrefabPart>(part);
		}
		ReplaceMaterials(registry, root, materials);
		registry.remove<PrefabCopy>(root);
	}

	std::string GetPrefabPath(const Scene& scene, entt::entity entity)
	{
		const entt::entity root = scene.GetPrefabRoot(entity);
		return root != entt::null ? scene.GetRegistry().get<PrefabCopy>(root).Source->Path : "";
	}

	bool IsPrefabMissing(const Scene& scene, entt::entity entity)
	{
		const auto* copy = scene.GetRegistry().try_get<PrefabCopy>(entity);
		return copy && copy->Source->IsMissing;
	}

	bool IsPrefabMaterial(const Scene& scene, entt::entity entity, const std::shared_ptr<Material>& material)
	{
		const entt::entity root = scene.GetPrefabRoot(entity);
		if (root == entt::null || !Assets::FindID(material).empty()) return false;
		const auto& materials = scene.GetRegistry().get<PrefabCopy>(root).Source->Materials;
		return std::find(materials.begin(), materials.end(), material) != materials.end();
	}
}

#include "Prefab.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Components.h"
#include "JsonFiles.h"
#include "Paths.h"
#include "Scene.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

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
				ForEachValue<std::shared_ptr<Material>>(value, [&](std::shared_ptr<Material>& material, int)
				{
					const auto other = materials.find(material);
					if (other != materials.end()) material = other->second;
				});
			}
		}
	}

	// =========================================================================
	// Prefabs inside of prefabs (Chapter 60b)
	// =========================================================================

	// nullptr if the entry of a prefab file is not a link
	static std::shared_ptr<const Prefab> GetNested(const Prefab& prefab, const json& entry)
	{
		const auto link = entry.find("Prefab");
		return link != entry.end() ? prefab.Nested.at(link->get<std::string>()) : nullptr;
	}

	static bool Contains(const Prefab& prefab, const std::string& path)
	{
		return prefab.Path == path || std::any_of(prefab.Nested.begin(), prefab.Nested.end(),
			[&](const auto& entry) { return Contains(*entry.second, path); });
	}

	bool IsComplete(const Prefab& prefab)
	{
		return !prefab.IsMissing && std::all_of(prefab.Nested.begin(), prefab.Nested.end(),
			[](const auto& entry) { return IsComplete(*entry.second); });
	}

	bool HasMissing(const entt::registry& registry)
	{
		for (auto [entity, copy] : registry.view<PrefabCopy>().each())
			if (copy.Source->IsMissing) return true;  // Copies inside are copies too
		return false;
	}

	// Nothing is missing, and the file has not changed since the last UpdatePrefabs()
	static bool IsReady(const PrefabCopy& copy)
	{
		return IsComplete(*copy.Source) && copy.Source == Assets::GetPrefab(copy.Source->Path);
	}

	std::vector<UUID> CollectIDs(const Prefab& prefab)
	{
		std::vector<UUID> ids;
		for (const json& entry : prefab.Entities)
		{
			const UUID id = *ReadID(entry, "ID");
			ids.push_back(id);
			const auto nested = GetNested(prefab, entry);
			const std::vector<UUID> inside = nested ? CollectIDs(*nested) : std::vector<UUID>();
			for (size_t i = 1; i < inside.size(); i++)
				ids.push_back(UUID::Combine(id, inside[i]));
		}
		return ids;
	}

	UUID GetPartID(const entt::registry& registry, const PrefabPart& part, entt::entity fileOf)
	{
		UUID id = part.InFile;
		for (entt::entity copy = part.Copy; copy != fileOf;)
		{
			const auto* outer = registry.try_get<PrefabPart>(copy);
			if (!outer) return UUID::Combine(registry.get<Identity>(copy).ID, id);
			id = UUID::Combine(outer->InFile, id);
			copy = outer->Copy;
		}
		return id;
	}

	std::vector<entt::entity> GetPrefabCopies(const Scene& scene, entt::entity entity)
	{
		std::vector<entt::entity> copies;
		for (entt::entity copy = scene.GetPrefabRoot(entity); copy != entt::null;)
		{
			copies.push_back(copy);
			const auto* part = scene.GetRegistry().try_get<PrefabPart>(copy);
			copy = part ? part->Copy : entt::null;
		}
		return copies;
	}

	// The copy with all its parts, also those of copies inside. The others are entities of the scene directly below
	static void CollectParts(const Scene& scene, entt::entity entity, std::vector<entt::entity>& parts, std::vector<entt::entity>& others)
	{
		parts.push_back(entity);
		for (entt::entity child : scene.GetChildren(entity))
		{
			if (scene.GetRegistry().all_of<PrefabPart>(child))
				CollectParts(scene, child, parts, others);
			else
				others.push_back(child);
		}
	}

	// The entities are in the prefab file, or will be, under the ID that they had in the scene. Parents come first
	static void MakeParts(entt::registry& registry, const std::vector<entt::entity>& entities, entt::entity copy)
	{
		for (entt::entity entity : entities)
		{
			if (entity == copy) continue;
			UUID& id = registry.get<Identity>(entity).ID;
			if (!registry.all_of<PrefabPart>(entity))  // Else it is a part of a copy inside
				registry.emplace<PrefabPart>(entity, id, copy);
			id = GetPartID(registry, registry.get<PrefabPart>(entity));
		}
	}

	// False if one of the entities is a copy that cannot be in this prefab. The log says why
	static bool CanContain(const entt::registry& registry, const std::vector<entt::entity>& entities, const std::string& path)
	{
		for (entt::entity entity : entities)
		{
			const auto* copy = registry.try_get<PrefabCopy>(entity);
			if (!copy || (IsReady(*copy) && !Contains(*copy->Source, path))) continue;
			VP_CORE_ERROR("{} cannot be inside of {}. A file is missing or has just changed, or the prefab would contain itself", copy->Source->Path, path);
			return false;
		}
		return true;
	}

	// An angle that comes back from the degrees in a file can have another last digit (Chapter 58). It would count as a change
	static void RoundAngles(entt::registry& registry, const std::vector<entt::entity>& entities)
	{
		for (entt::entity entity : entities)
		{
			for (const ComponentType& type : ComponentRegistry::GetAll())
			{
				void* component = type.Find(registry, entity);
				if (!component) continue;
				for (const ComponentField& field : type.Fields)
				{
					const FieldValue value = field.Get(component);
					ForEachValue<glm::vec3>(value, [&](glm::vec3& angles, int) { if (field.Degrees) angles = glm::radians(glm::degrees(angles)); });
				}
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
		if (saved.empty() || registry.any_of<PrefabCopy, PrefabPart>(entity))
		{
			VP_CORE_ERROR("Cannot save this as a prefab. It is not saved with the scene, or it belongs to a prefab already");
			return false;
		}
		if (!CanContain(registry, saved, Assets::CleanID(path))) return false;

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
		for (entt::entity each : saved)
			ReplaceMaterials(registry, each, materials);
		MakeParts(registry, saved, entity);
		registry.emplace<PrefabCopy>(entity, prefab);
		RoundAngles(registry, saved);  // Chapter 70b
		VP_CORE_INFO("Saved {} entities to {}", saved.size(), prefab->Path);
		return true;
	}

	bool ReadPrefab(const fs::path& file, Prefab& prefab)
	{
		const std::string name = Paths::ToUtf8(file);
		json root;
		if (!ReadRoot(file, root)) return false;

		// Every copy needs the same IDs each time, so we cannot invent one for an entity
		for (const json& entry : root["Entities"])
		{
			if (ReadID(entry, "ID")) continue;
			VP_CORE_ERROR("{}: \"ID\" of an entity is missing or wrong", name);
			return false;
		}
		if (root["Entities"].empty() || root["Entities"][0].contains("Prefab"))
		{
			VP_CORE_ERROR("{} has no entities, or the first one is itself a copy", name);
			return false;
		}
		FileContext context;
		ReadMaterials(root, name, context);
		prefab.Entities = std::move(root["Entities"]);
		prefab.Materials = std::move(context.Materials);
		prefab.RootID = *ReadID(prefab.Entities[0], "ID");
		return ConnectPrefab(prefab);
	}

	static void DescribeCopy(Prefab& prefab);  // Needs FillCopy()

	bool ConnectPrefab(Prefab& prefab)
	{
		for (json& entry : prefab.Entities)
		{
			const auto link = entry.find("Prefab");
			if (link == entry.end()) continue;

			const auto nested = link->is_string() ? Assets::GetPrefab(link->get<std::string>()) : nullptr;
			if (!nested || Contains(*nested, prefab.Path))
			{
				VP_CORE_ERROR("{}: {} is not a prefab that can be in here. It would contain itself", prefab.Path, link->dump());
				return false;
			}
			*link = nested->Path;
			prefab.Nested[nested->Path] = nested;
		}

		std::set<UUID> ids;
		for (const UUID& id : CollectIDs(prefab))
		{
			if (ids.insert(id).second) continue;
			VP_CORE_ERROR("{}: two entities have the \"ID\" {}", prefab.Path, id.ToText());
			return false;
		}

		DescribeCopy(prefab);
		return true;
	}

	// Take away what is not in the file any more, except for types that are never saved
	static void RemoveOthers(entt::registry& registry, entt::entity entity, const json& components, const json& added)
	{
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			// Without its Transform, an entity would lose its children
			if (type.Saved && type.Name != "Transform" && type.Has(registry, entity)
				&& !components.contains(type.Name) && !added.contains(type.Name))
				type.Remove(registry, entity);
		}
		registry.remove<UnknownComponents, KeptReferences>(entity);
	}

	// Give the root and its parts the contents of the prefab. Parts that exist already are found by their ID in the scene
	// and are used again (Chapter 60b). Returns all entities by their ID in the prefab file
	static std::map<UUID, entt::entity> FillCopy(Scene& scene, entt::entity root, const std::shared_ptr<const Prefab>& prefab,
		const std::map<UUID, entt::entity>& existing)
	{
		// As in LoadScene(): entities, components, parents. The IDs in the context are those of the prefab file
		entt::registry& registry = scene.GetRegistry();
		registry.emplace_or_replace<PrefabCopy>(root, prefab);
		if (prefab->IsMissing)  // Keep the place for it
		{
			registry.emplace_or_replace<Name>(root, prefab->Path);
			registry.emplace_or_replace<Transform>(root);
			return {};
		}

		FileContext context;
		context.Materials = prefab->Materials;
		context.Entities[prefab->RootID] = root;
		std::vector<entt::entity> entities = { root };
		for (size_t i = 1; i < prefab->Entities.size(); i++)
		{
			const json& entry = prefab->Entities[i];
			const PrefabPart part{ *ReadID(entry, "ID"), root };
			const UUID id = GetPartID(registry, part);
			const auto known = existing.find(id);
			const entt::entity entity = known != existing.end() ? known->second : scene.CreateWithID(id);
			entities.push_back(entity);
			context.Entities[part.InFile] = entity;
			registry.emplace_or_replace<PrefabPart>(entity, part);

			const auto nested = GetNested(*prefab, entry);
			RemoveOthers(registry, entity, nested ? nested->Root : FindObject(entry, "Components"), FindObject(entry, "Added"));
			registry.remove<PrefabCopy>(entity);
			if (!nested) continue;
			const std::map<UUID, entt::entity> all = FillCopy(scene, entity, nested, existing);
			RemoveParts(entry, scene, entity);  // Chapter 69c
			for (const auto& [inside, each] : all)
			{
				if (each != entity && registry.valid(each)) context.Entities[UUID::Combine(part.InFile, inside)] = each;
			}
		}

		for (size_t i = 0; i < entities.size(); i++)
		{
			const json& entry = prefab->Entities[i];
			if (i > 0 && registry.all_of<PrefabCopy>(entities[i]))
			{
				ReadCopy(entry, scene, entities[i], context);
				continue;
			}

			// What the file leaves out has its default, also at an entity that exists already
			const json& components = FindObject(entry, "Components");
			for (const auto& [name, object] : components.items())
			{
				const ComponentType* type = ComponentRegistry::Find(name);
				if (type && type->Has(registry, entities[i])) type->Add(registry, entities[i]);
			}
			ReadComponents(components, registry, entities[i], context);
		}

		for (size_t i = 1; i < entities.size(); i++)
		{
			// Everything has to be below the root
			const auto parentID = ReadID(prefab->Entities[i], "Parent");
			const auto parent = parentID ? context.Entities.find(*parentID) : context.Entities.end();
			if (parent == context.Entities.end() || !scene.SetParent(entities[i], parent->second, false))
			{
				VP_CORE_WARN("{}: an entity has no parent that is possible. It is now below the root", prefab->Path);
				scene.SetParent(entities[i], root, false);
			}
		}
		return std::move(context.Entities);
	}

	entt::entity CreateCopy(Scene& scene, const std::shared_ptr<const Prefab>& prefab, const UUID& id)
	{
		const entt::entity root = scene.CreateWithID(id);
		FillCopy(scene, root, prefab, {});
		return root;
	}

	// Root and Parts, from an untouched copy (Chapter 69c). Not the text in the file: an angle can come back with another
	// last digit (Chapter 58), what the file leaves out has a default, and a nested copy has values from two files
	static void DescribeCopy(Prefab& prefab)
	{
		prefab.AllMaterials = prefab.Materials;
		for (const auto& [path, nested] : prefab.Nested)
			prefab.AllMaterials.insert(prefab.AllMaterials.end(), nested->AllMaterials.begin(), nested->AllMaterials.end());

		Scene scene;
		entt::registry& registry = scene.GetRegistry();
		const std::shared_ptr<const Prefab> self(std::shared_ptr<void>(), &prefab);  // Does not own it
		const entt::entity root = CreateCopy(scene, self, UUID::Create());
		std::vector<entt::entity> parts, others;
		CollectParts(scene, root, parts, others);

		FileContext context;
		context.HasMaterials = true;
		context.Materials = prefab.AllMaterials;
		for (entt::entity entity : parts)
			context.IDs[entity] = entity == root ? prefab.RootID : GetPartID(registry, registry.get<PrefabPart>(entity), root);
		for (entt::entity entity : parts)
			(entity == root ? prefab.Root : prefab.Parts[context.IDs[entity]]) = WriteComponents(registry, entity, context);
		for (size_t i = 1; i < parts.size(); i++)
			prefab.Parents[context.IDs[parts[i]]] = context.IDs[scene.GetParent(parts[i])];  // Chapter 70b
	}

	// =========================================================================
	// Changes in a copy (Chapter 69c)
	// =========================================================================

	// Those that are in the prefab file, by their ID there
	static std::map<UUID, entt::entity> FindParts(const Scene& scene, entt::entity root, const Prefab& prefab)
	{
		std::vector<entt::entity> parts, others;
		CollectParts(scene, root, parts, others);
		std::map<UUID, entt::entity> found;
		for (size_t i = 1; i < parts.size(); i++)
		{
			const UUID id = GetPartID(scene.GetRegistry(), scene.GetRegistry().get<PrefabPart>(parts[i]), root);
			if (prefab.Parts.contains(id)) found[id] = parts[i];
		}
		return found;
	}

	// These always belong to the copy and never to the file. So do hidden fields
	static bool IsPersonal(const std::string& component)
	{
		return component == "Name" || component == "Transform" || component == "Disabled";
	}

	// ----- A copy without its file (Chapter 69d) -----

	// Materials without a file are numbers in the list of the scene file. Calls the function for each of them in an entry
	template <typename Function>
	static void ForEachMaterial(json& entry, Function function)
	{
		for (const char* group : { "Components", "Added" })
		{
			if (!entry.contains(group) || !entry[group].is_object()) continue;
			for (auto&& [name, object] : entry[group].items())
			{
				const ComponentType* type = ComponentRegistry::Find(name);
				if (!type || !object.is_object()) continue;
				for (const ComponentField& field : type->Fields)
				{
					const auto number = object.find(field.Name);
					if (!field.IsMaterial || number == object.end()) continue;
					if (number->is_number_unsigned()) function(*number);
					if (!number->is_array()) continue;
					for (json& element : *number)  // Chapter 70d
						if (element.is_number_unsigned()) function(element);
				}
			}
		}
		if (!entry.contains("Parts") || !entry["Parts"].is_object()) return;
		for (auto&& [id, own] : entry["Parts"].items())
			if (own.is_object()) ForEachMaterial(own, function);
	}

	static void Keep(json entry, entt::registry& registry, entt::entity root, const FileContext& context)
	{
		KeptEntry kept;
		ForEachMaterial(entry, [&](json& number)
		{
			const size_t index = number.get<size_t>();
			number = nullptr;
			if (index >= context.Materials.size()) return;
			number = kept.Materials.size();
			kept.Materials.push_back(context.Materials[index]);
		});
		kept.Text = entry.dump();
		registry.emplace_or_replace<KeptEntry>(root, std::move(kept));
	}

	static json GetKept(const entt::registry& registry, entt::entity root, FileContext& context)
	{
		const auto* kept = registry.try_get<KeptEntry>(root);
		if (!kept) return json::object();
		json entry = json::parse(kept->Text);
		ForEachMaterial(entry, [&](json& number)
		{
			auto& list = context.Materials;
			const auto& material = kept->Materials[number.get<size_t>()];
			const auto known = std::find(list.begin(), list.end(), material);
			number = static_cast<size_t>(known - list.begin());
			if (known == list.end()) list.push_back(material);
		});
		return entry;
	}

	// The copy has only a name, a place and a switch. For everything else, the entry has to wait
	static void ReadPlaceholder(const json& entry, entt::registry& registry, entt::entity entity, const FileContext& context)
	{
		json place = json::object();
		for (const char* group : { "Components", "Added" })
		{
			for (const auto& [name, object] : FindObject(entry, group).items())
				if (IsPersonal(name)) place[group][name] = object;
		}
		for (const json& name : entry.value("Removed", json::array()))
			if (name == "Disabled") place["Removed"].push_back(name);
		ReadDifferences(place, registry, entity, context);
	}

	// The kept entry, and over it what somebody has changed since then. Untouched: its components after ReadPlaceholder() of an empty entry
	static void WritePlaceholder(json& entry, const json& kept, const json& untouched, entt::registry& registry, entt::entity entity, FileContext& context)
	{
		for (const auto& [key, value] : kept.items())
			entry[key] = value;

		const json now = WriteComponents(registry, entity, context);
		json removed = entry.value("Removed", json::array());
		const auto isRemoved = [&](const std::string& name) { return std::find(removed.begin(), removed.end(), json(name)) != removed.end(); };
		for (const auto& [name, object] : now.items())
		{
			if (isRemoved(name)) removed.erase(std::find(removed.begin(), removed.end(), json(name)));
			const char* group = untouched.contains(name) && !FindObject(entry, "Added").contains(name) ? "Components" : "Added";
			const json& known = FindObject(FindObject(entry, group), name.c_str());
			const json& before = FindObject(untouched, name.c_str());
			json changed = known;
			for (const auto& [field, value] : object.items())
			{
				// A field of the kept entry always. Its new value can be the same as in a placeholder
				if (known.contains(field) || !before.contains(field) || value != before[field]) changed[field] = value;
			}
			const bool isNew = !untouched.contains(name) && !FindObject(entry, group).contains(name);
			if (isNew || changed != known) entry[group][name] = changed;
		}
		if (!now.contains("Disabled"))
		{
			if (untouched.contains("Disabled") && !isRemoved("Disabled")) removed.push_back("Disabled");
			if (entry.contains("Added")) entry["Added"].erase("Disabled");
		}
		if (entry.contains("Added") && entry["Added"].empty()) entry.erase("Added");
		if (!removed.empty()) entry["Removed"] = std::move(removed);
		else entry.erase("Removed");
	}

	// Name and Transform as FillCopy() makes them
	static json DescribePlaceholder(const std::string& path)
	{
		entt::registry registry;
		const entt::entity entity = registry.create();
		registry.emplace<Name>(entity, path);
		registry.emplace<Transform>(entity);
		FileContext context;
		return WriteComponents(registry, entity, context);
	}

	void WriteCopy(json& entry, Scene& scene, entt::entity root, FileContext& context)
	{
		entt::registry& registry = scene.GetRegistry();
		const Prefab& prefab = *registry.get<PrefabCopy>(root).Source;
		const json kept = GetKept(registry, root, context);  // Chapter 69d
		if (prefab.IsMissing)
		{
			WritePlaceholder(entry, kept, DescribePlaceholder(prefab.Path), registry, root, context);
			return;
		}
		WriteDifferences(entry, registry, root, root, prefab, context);

		const std::map<UUID, entt::entity> found = FindParts(scene, root, prefab);
		std::map<UUID, json> parts;
		for (const auto& [id, original] : prefab.Parts)
		{
			const auto part = found.find(id);
			json own;  // null: the part is gone
			if (part != found.end())
			{
				own = json::object();
				if (IsPrefabMissing(scene, part->second))
					WritePlaceholder(own, FindObject(FindObject(kept, "Parts"), id.ToText().c_str()), original, registry, part->second, context);
				else
					WriteDifferences(own, registry, part->second, root, prefab, context);
				if (own.empty()) continue;
			}
			parts[id] = std::move(own);
		}
		for (const auto& [key, own] : FindObject(kept, "Parts").items())
		{
			const auto id = UUID::FromText(key);
			if (id && !prefab.Parts.contains(*id)) parts[*id] = own;
		}
		for (auto& [id, own] : parts)
			entry["Parts"][id.ToText()] = std::move(own);
	}

	void RemoveParts(const json& entry, Scene& scene, entt::entity root)
	{
		entt::registry& registry = scene.GetRegistry();
		const std::map<UUID, entt::entity> found = FindParts(scene, root, *registry.get<PrefabCopy>(root).Source);
		for (const auto& [key, own] : FindObject(entry, "Parts").items())
		{
			const auto id = own.is_null() ? UUID::FromText(key) : std::nullopt;
			const auto part = id ? found.find(*id) : found.end();
			if (part == found.end() || !registry.valid(part->second)) continue;

			// With everything below, also what the prefab file has got there since then
			std::vector<entt::entity> parts, others;
			CollectParts(scene, part->second, parts, others);
			for (entt::entity each : parts)
				registry.destroy(each);
		}
	}

	void ReadCopy(const json& entry, Scene& scene, entt::entity root, const FileContext& context)
	{
		entt::registry& registry = scene.GetRegistry();
		const Prefab& prefab = *registry.get<PrefabCopy>(root).Source;
		registry.remove<KeptEntry>(root);
		if (prefab.IsMissing)  // Chapter 69d
		{
			ReadPlaceholder(entry, registry, root, context);
			json kept = entry;
			for (const char* key : { "ID", "Parent", "Prefab" }) kept.erase(key);
			if (context.KeepsMissing) Keep(std::move(kept), registry, root, context);
			return;
		}
		ReadDifferences(entry, registry, root, context);

		const bool keepsParts = context.KeepsMissing && !IsComplete(prefab);
		json kept = json::object();
		const std::map<UUID, entt::entity> found = FindParts(scene, root, prefab);
		for (const auto& [key, own] : FindObject(entry, "Parts").items())
		{
			const auto id = UUID::FromText(key);
			const auto part = id ? found.find(*id) : found.end();
			const bool isPlaceholder = part != found.end() && IsPrefabMissing(scene, part->second);
			if (keepsParts && (isPlaceholder || part == found.end())) kept["Parts"][key] = own;

			if (isPlaceholder)
				ReadPlaceholder(own, registry, part->second, context);
			else if (part != found.end())
				ReadDifferences(own, registry, part->second, context);
			else if (!own.is_null() && !keepsParts)
				VP_CORE_WARN("{} has no part {}. What was different there is left out", prefab.Path, key);
		}
		if (!kept.empty()) Keep(std::move(kept), registry, root, context);
	}

	entt::entity AddPrefab(Scene& scene, const std::string& path)
	{
		const auto prefab = Assets::GetPrefab(path);
		return !IsComplete(*prefab) ? entt::null : CreateCopy(scene, prefab, UUID::Create());
	}

	entt::entity AddPrefab(Scene& scene, const std::shared_ptr<const Prefab>& prefab)
	{
		if (prefab) return AddPrefab(scene, prefab->Path);
		VP_CORE_ERROR("There is no prefab to add. A field is empty");
		return entt::null;
	}

	void UnpackPrefab(Scene& scene, entt::entity root)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(root) || !registry.all_of<PrefabCopy>(root)) return;
		if (registry.all_of<PrefabPart>(root))
		{
			VP_CORE_ERROR("Only the outermost copy can be unpacked");
			return;
		}
		if (!IsComplete(*registry.get<PrefabCopy>(root).Source))  // Nobody knows what it would have to contain (Chapter 69d)
		{
			VP_CORE_ERROR("Cannot unpack the copy of {}. A file is missing", GetPrefabPath(scene, root));
			return;
		}

		// Materials without a file belong to the prefab and all its copies, so this branch needs its own
		MaterialMap materials;
		for (const auto& material : registry.get<PrefabCopy>(root).Source->Materials)
			materials[material] = std::make_shared<Material>(*material);

		std::vector<entt::entity> parts, others;
		CollectParts(scene, root, parts, others);
		registry.remove<PrefabCopy>(root);
		for (entt::entity entity : parts)
		{
			ReplaceMaterials(registry, entity, materials);
			const auto* part = registry.try_get<PrefabPart>(entity);
			if (!part) continue;
			if (part->Copy == root)
				registry.remove<PrefabPart>(entity);
			else  // A copy inside stays one. The IDs of its parts now start with its own (Chapter 60b)
				registry.get<Identity>(entity).ID = GetPartID(registry, *part);
		}
	}

	// =========================================================================
	// Copies follow their file (Chapter 60b)
	// =========================================================================

	// The result of WriteDifferences() without what is personal, or only that
	static void Filter(json& own, bool personal)
	{
		for (const char* group : { "Components", "Added" })
		{
			json filtered = json::object();
			for (const auto& [name, object] : FindObject(own, group).items())
			{
				const ComponentType* type = ComponentRegistry::Find(name);
				if (!type || IsPersonal(name))
				{
					if (IsPersonal(name) == personal) filtered[name] = object;
					continue;
				}
				json fields = json::object();
				for (const ComponentField& field : type->Fields)
				{
					if (field.Hidden == personal && object.contains(field.Name)) fields[field.Name] = object[field.Name];
				}
				if (!fields.empty() || (!personal && group == std::string("Added"))) filtered[name] = fields;
			}
			own[group] = std::move(filtered);
		}

		json removed = json::array();
		for (const json& name : own.value("Removed", json::array()))
		{
			if (IsPersonal(name.get<std::string>()) == personal) removed.push_back(name);
		}
		own["Removed"] = std::move(removed);
	}

	static FileContext MakeSceneContext(entt::registry& registry)
	{
		FileContext context = MakeContext(registry);
		context.HasMaterials = true;
		context.KeepsMissing = true;  // Chapter 69d
		return context;
	}

	// What gets the values of the file again: nothing, some parts (Chapter 69c), or everything
	struct Reverted
	{
		bool IsAll = false;
		std::set<UUID> Parts = {};  // Their IDs in the file. More than one if they come back together (Chapter 70b)
	};

	// Take the parts out of the result of WriteCopy()
	static void ForgetParts(json& own, const Prefab& prefab, const std::set<UUID>& parts)
	{
		if (parts.empty() || !own.contains("Parts")) return;
		std::set<std::string> back;
		for (const UUID& part : parts)
		{
			const auto entry = own["Parts"].find(part.ToText());
			if (entry == own["Parts"].end()) continue;
			if (entry->is_null()) back.insert(part.ToText());
			own["Parts"].erase(part.ToText());
		}

		// A reference is empty because its target was gone. It comes back with the target (Chapter 70b)
		const auto forget = [&back](json& entry, const json& original)
		{
			if (!entry.is_object() || !entry.contains("Components")) return;
			for (auto&& [name, object] : entry["Components"].items())
			{
				const json& before = FindObject(original, name.c_str());
				std::vector<std::string> fields;
				for (const auto& [field, value] : object.items())
				{
					const json target = before.value(field, json());
					if (value.is_null() && target.is_string() && back.contains(target.get<std::string>())) fields.push_back(field);
				}
				for (const std::string& field : fields) object.erase(field);
			}
		};
		forget(own, prefab.Root);
		for (auto&& [key, entry] : own["Parts"].items())
		{
			const auto original = prefab.Parts.find(UUID::FromText(key).value_or(UUID()));
			if (original != prefab.Parts.end()) forget(entry, original->second);
		}
	}

	static void UpdateCopy(Scene& scene, entt::entity root, const std::shared_ptr<const Prefab>& prefab, FileContext& context, const Reverted& reverted)
	{
		entt::registry& registry = scene.GetRegistry();
		{
			// While everything is still in its place. What they ask for can also remove the copy (Chapter 66)
			std::vector<entt::entity> parts, others;
			CollectParts(scene, root, parts, others);
			scene.EndBehaviours(parts, true);
			scene.RemoveWaiting();
			if (!registry.valid(root)) return;
		}
		const std::shared_ptr<const Prefab> old = registry.get<PrefabCopy>(root).Source;

		// First remove, because that can correct the Transform (Chapter 58). Then look at what the root has of its own
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (!type.Saved || type.Name == "Transform" || prefab->Root.contains(type.Name) || !type.Has(registry, root)) continue;
			if (reverted.IsAll ? !IsPersonal(type.Name) : old->Root.contains(type.Name)) type.Remove(registry, root);
		}
		for (const auto& [id, part] : FindParts(scene, root, *old))  // The same for each part (Chapter 69c)
		{
			const auto now = prefab->Parts.find(id);
			if (now == prefab->Parts.end()) continue;
			for (const ComponentType& type : ComponentRegistry::GetAll())
			{
				if (type.Saved && type.Name != "Transform" && type.Has(registry, part)
					&& old->Parts.at(id).contains(type.Name) && !now->second.contains(type.Name))
					type.Remove(registry, part);
			}
		}
		json own;
		WriteCopy(own, scene, root, context);
		if (reverted.IsAll)
		{
			Filter(own, true);
			own.erase("Parts");
		}
		else
			ForgetParts(own, *old, reverted.Parts);
		registry.remove<UnknownComponents, KeptReferences>(root);

		const UUID rootID = scene.GetID(root);
		std::set<UUID> before, after;
		for (const UUID& id : CollectIDs(*old)) before.insert(UUID::Combine(rootID, id));
		for (const UUID& id : CollectIDs(*prefab)) after.insert(UUID::Combine(rootID, id));

		std::vector<entt::entity> parts, others;
		CollectParts(scene, root, parts, others);
		std::map<UUID, entt::entity> existing;
		std::set<entt::entity> gone;
		for (size_t i = 1; i < parts.size(); i++)
		{
			UUID& id = registry.get<Identity>(parts[i]).ID;
			if (after.contains(id))
				existing[id] = parts[i];
			else if (GetPrefabCopies(scene, parts[i]).back() != root)
				id = GetPartID(registry, registry.get<PrefabPart>(parts[i]));  // In a copy that has just become one of the scene again, see below
			else if (before.contains(id) && parts[i] != scene.GetActiveCamera())
				gone.insert(parts[i]);
			else
			{
				// The camera. It belongs to the scene from now on
				id = UUID::Create();
				registry.remove<PrefabPart>(parts[i]);
				others.push_back(parts[i]);
			}
		}

		// Entities of the scene stay where they are, also if their parent goes
		std::vector<entt::entity> parents;
		for (entt::entity other : others)
		{
			if (gone.contains(scene.GetParent(other))) scene.SetParent(other, root);
			parents.push_back(scene.GetParent(other));
		}

		// Detach everything. Otherwise two parts could not change places, and the order would be wrong
		for (entt::entity other : others)
			scene.SetParent(other, entt::null, false);
		for (const auto& [id, part] : existing)
		{
			registry.remove<PrefabPart>(part);  // A part cannot be detached
			scene.SetParent(part, entt::null, false);
		}
		for (entt::entity part : gone)
			registry.destroy(part);

		FillCopy(scene, root, prefab, existing);
		RemoveParts(own, scene, root);
		ReadCopy(own, scene, root, context);
		for (size_t i = 0; i < others.size(); i++)
			scene.SetParent(others[i], parents[i], false);
	}

	// Kept IDs that somebody has now, after some copies have got their parts (Chapter 69d)
	static void FindMissing(Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();
		const FileContext context = MakeContext(registry);
		const bool canWait = HasMissing(registry);  // For another file
		const auto find = [&](const UUID& id)
		{
			const auto entity = context.Entities.find(id);
			if (entity == context.Entities.end() && !canWait) VP_CORE_WARN("No prefab has a part {}. What pointed to it is empty now", id.ToText());
			return entity != context.Entities.end() ? entity->second : entt::null;
		};

		for (auto [entity, kept] : registry.view<KeptReferences>().each())
		{
			for (const ComponentType& type : ComponentRegistry::GetAll())
			{
				void* component = type.Find(registry, entity);
				if (!component) continue;
				for (const ComponentField& field : type.Fields)
				{
					const FieldValue value = field.Get(component);
					ForEachValue<entt::entity>(value, [&](entt::entity& target, int element)
					{
						const auto id = kept.IDs.find(KeptReferences::GetKey(type.Name, field.Name, element));
						if (id != kept.IDs.end() && !registry.valid(target)) target = find(id->second);
					});
				}
			}
		}
		for (entt::entity entity : scene.GetRoots())  // In the order of the file
		{
			const auto* kept = registry.try_get<KeptParent>(entity);
			if (const entt::entity parent = kept ? find(kept->ID) : entt::null; parent != entt::null)
				scene.SetParent(entity, parent, false);
		}
		if (const UUID camera = scene.GetMissingCamera(); camera != UUID())
		{
			if (const entt::entity entity = find(camera); entity != entt::null) scene.SetActiveCamera(entity);
		}
		if (!canWait)
		{
			registry.clear<KeptReferences, KeptParent>();
			scene.SetMissingCamera({});
		}

		std::vector<entt::entity> cubes;
		for (entt::entity cube : registry.view<MissingCube>())
			if (!IsPrefabMissing(scene, scene.GetParent(cube))) cubes.push_back(cube);
		for (entt::entity cube : cubes)
			registry.destroy(cube);
	}

	void UpdatePrefabs(Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();
		std::map<std::shared_ptr<const Prefab>, std::shared_ptr<const Prefab>> newest;
		std::vector<entt::entity> old;
		bool wasMissing = false;  // Chapter 69d
		for (auto [root, copy] : registry.view<PrefabCopy>(entt::exclude<PrefabPart>).each())
		{
			const auto [entry, isNew] = newest.try_emplace(copy.Source);
			if (isNew) entry->second = Assets::GetPrefab(copy.Source->Path);
			if (entry->second == copy.Source || !IsComplete(*entry->second)) continue;
			old.push_back(root);
			wasMissing |= !IsComplete(*copy.Source);
		}
		if (old.empty()) return;

		for (entt::entity entity : registry.view<entt::entity>(entt::exclude<Transient>))  // Chapter 62
			scene.GetID(entity);  // The roots can point to all of them
		FileContext context = MakeSceneContext(registry);
		for (entt::entity root : old)
			if (registry.valid(root))  // The behaviours of another copy can have removed it (Chapter 66)
				UpdateCopy(scene, root, newest[registry.get<PrefabCopy>(root).Source], context, {});
		if (wasMissing) FindMissing(scene);
	}

	bool IsPrefabComplete(const Scene& scene, entt::entity root)
	{
		const auto* copy = scene.GetRegistry().try_get<PrefabCopy>(root);
		return copy && IsComplete(*copy->Source);
	}

	std::set<std::string> GetMissingPrefabs(const Scene& scene)
	{
		std::set<std::string> files;
		for (auto [entity, copy] : scene.GetRegistry().view<PrefabCopy>().each())
			if (copy.Source->IsMissing) files.insert(copy.Source->Path);
		return files;
	}

	// =========================================================================
	// Another file for a missing one (Chapter 69d)
	// =========================================================================

	static std::vector<entt::entity> FindCopies(const Scene& scene, const std::string& missing)
	{
		std::vector<entt::entity> copies;
		for (auto [root, copy] : scene.GetRegistry().view<PrefabCopy>(entt::exclude<PrefabPart>).each())
			if (copy.Source->IsMissing && copy.Source->Path == missing) copies.push_back(root);
		return copies;
	}

	OtherPrefab CheckOtherPrefab(Scene& scene, const std::string& missing, const std::string& path)
	{
		const entt::registry& registry = scene.GetRegistry();
		const auto prefab = Assets::GetPrefab(path);
		OtherPrefab result;
		std::set<UUID> ids;
		for (entt::entity root : FindCopies(scene, missing))
		{
			result.Copies++;
			for (const UUID& id : CollectIDs(*prefab)) ids.insert(UUID::Combine(scene.GetID(root), id));
			FileContext context;
			const json entry = GetKept(registry, root, context);
			for (const auto& [key, own] : FindObject(entry, "Parts").items())
			{
				const auto id = UUID::FromText(key);
				result.LostParts += !id || !prefab->Parts.contains(*id);
			}
		}
		const auto count = [&](const UUID& id) { result.References++; result.FoundReferences += ids.contains(id); };
		for (auto [entity, kept] : registry.view<KeptReferences>().each())
			for (const auto& [name, id] : kept.IDs) count(id);
		for (auto [entity, kept] : registry.view<KeptParent>().each()) count(kept.ID);
		if (scene.GetMissingCamera() != UUID()) count(scene.GetMissingCamera());
		return result;
	}

	// Fields that point to the missing file (Chapter 70d)
	static void ReplacePrefab(entt::registry& registry, const std::string& missing, const std::shared_ptr<const Prefab>& other)
	{
		for (entt::entity entity : registry.view<entt::entity>())
		{
			for (const ComponentType& type : ComponentRegistry::GetAll())
			{
				void* component = type.Find(registry, entity);
				if (!component) continue;
				for (const ComponentField& field : type.Fields)
				{
					ForEachValue<std::shared_ptr<const Prefab>>(field.Get(component), [&](std::shared_ptr<const Prefab>& prefab, int)
					{
						if (prefab && prefab->Path == missing) prefab = other;
					});
				}
			}
		}
	}

	bool UseOtherPrefab(Scene& scene, const std::string& missing, const std::string& path)
	{
		const auto prefab = Assets::GetPrefab(path);
		if (!IsComplete(*prefab))
		{
			VP_CORE_ERROR("{} cannot take the place of {}. A file is missing or broken", prefab->Path, missing);
			return false;
		}
		entt::registry& registry = scene.GetRegistry();
		for (entt::entity entity : registry.view<entt::entity>(entt::exclude<Transient>))
			scene.GetID(entity);
		FileContext context = MakeSceneContext(registry);
		for (entt::entity root : FindCopies(scene, missing))
			if (registry.valid(root)) UpdateCopy(scene, root, prefab, context, {});
		FindMissing(scene);
		ReplacePrefab(registry, missing, prefab);  // Chapter 70d
		return true;
	}

	void RevertPrefab(Scene& scene, entt::entity root)
	{
		entt::registry& registry = scene.GetRegistry();
		const auto* copy = registry.valid(root) ? registry.try_get<PrefabCopy>(root) : nullptr;
		if (!copy) return;
		const auto prefab = Assets::GetPrefab(copy->Source->Path);
		if (registry.all_of<PrefabPart>(root) || !IsComplete(*copy->Source) || !IsComplete(*prefab))
		{
			VP_CORE_ERROR("Cannot revert the copy of {}. It is inside another copy, or a file is missing", prefab->Path);
			return;
		}
		FileContext context = MakeSceneContext(registry);
		UpdateCopy(scene, root, prefab, context, { .IsAll = true });
	}

	void RevertPart(Scene& scene, entt::entity part)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(part) || !registry.all_of<PrefabPart>(part)) return;
		const entt::entity root = GetPrefabCopies(scene, part).back();
		const std::shared_ptr<const Prefab> prefab = registry.get<PrefabCopy>(root).Source;
		if (!IsReady(registry.get<PrefabCopy>(root)))
		{
			VP_CORE_ERROR("Cannot revert a part of {}. A file is missing or has just changed", prefab->Path);
			return;
		}
		FileContext context = MakeSceneContext(registry);
		UpdateCopy(scene, root, prefab, context, { .Parts = { GetPartID(registry, registry.get<PrefabPart>(part), root) } });
	}

	// "Spin.Speed" for a changed field, "Spin" for a component that is new or gone
	static std::vector<std::string> ListValues(const json& own)
	{
		std::vector<std::string> names;
		for (const auto& [name, object] : FindObject(own, "Components").items())
		{
			if (!object.is_object()) names.push_back(name);
			else for (const auto& [field, value] : object.items()) names.push_back(name + "." + field);
		}
		for (const auto& [name, object] : FindObject(own, "Added").items()) names.push_back(name);
		for (const json& name : own.value("Removed", json::array())) names.push_back(name.get<std::string>());
		return names;
	}

	std::map<UUID, PartChanges> GetPartChanges(Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();
		FileContext context = MakeSceneContext(registry);
		context.IsQuiet = true;
		std::map<UUID, PartChanges> changes;
		for (auto [root, copy] : registry.view<PrefabCopy>(entt::exclude<PrefabPart>).each())
		{
			json entry;
			WriteCopy(entry, scene, root, context);
			const UUID rootID = scene.GetID(root);
			const json& parts = FindObject(entry, "Parts");
			for (const auto& [key, own] : parts.items())
			{
				const UUID id = *UUID::FromText(key);
				if (!copy.Source->Parts.contains(id)) continue;  // Its file is missing (Chapter 69d)
				if (!own.is_null())
				{
					changes[UUID::Combine(rootID, id)].Values = ListValues(own);
					continue;
				}
				const auto parent = parts.find(copy.Source->Parents.at(id).ToText());
				if (parent != parts.end() && parent->is_null()) continue;  // It went together with that one (Chapter 70b)
				const json& name = FindObject(copy.Source->Parts.at(id), "Name");
				changes[rootID].Gone.push_back({ id, name.value("Value", key) });
			}

			// Chapter 70b
			if (copy.Source->IsMissing) continue;
			Filter(entry, false);
			if (std::vector<std::string> values = ListValues(entry); !values.empty())
				changes[rootID].Values = std::move(values);
		}
		return changes;
	}

	// =========================================================================
	// Changes go into the file (Chapter 60b)
	// =========================================================================

	std::vector<std::string> GetOwnValues(Scene& scene, entt::entity root)
	{
		entt::registry& registry = scene.GetRegistry();
		const auto* copy = registry.valid(root) ? registry.try_get<PrefabCopy>(root) : nullptr;
		if (!copy || copy->Source->IsMissing) return {};

		json own;
		FileContext context = MakeSceneContext(registry);
		context.IsQuiet = true;
		WriteDifferences(own, registry, root, root, *copy->Source, context);
		Filter(own, false);

		return ListValues(own);
	}

	bool ApplyToPrefab(Scene& scene, entt::entity root, bool withRootValues)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(root) || !registry.all_of<PrefabCopy>(root)) return false;
		const std::shared_ptr<const Prefab> old = registry.get<PrefabCopy>(root).Source;
		for (entt::entity copy : GetPrefabCopies(scene, root))
		{
			if (IsReady(registry.get<PrefabCopy>(copy))) continue;
			VP_CORE_ERROR("Cannot write {}. A file is missing or has just changed", old->Path);
			return false;
		}

		std::vector<entt::entity> parts, others;
		CollectParts(scene, root, parts, others);
		FileContext context;
		context.HasMaterials = true;
		context.Materials = old->Materials;  // They keep their numbers
		context.IDs[root] = old->RootID;
		parts.erase(parts.begin());
		for (entt::entity part : parts)
			context.IDs[part] = GetPartID(registry, registry.get<PrefabPart>(part), root);
		if (!CanContain(registry, parts, old->Path)) return false;

		// The root as it is in the file
		json first = old->Entities[0];
		if (withRootValues)
		{
			json own;
			WriteDifferences(own, registry, root, root, *old, context);
			Filter(own, false);
			json& components = first["Components"];
			for (const auto& [name, object] : own["Components"].items())
			{
				if (object.is_object() && components[name].is_object()) components[name].update(object);
				else components[name] = object;
			}
			components.update(own["Added"]);
			for (const json& name : own["Removed"]) components.erase(name.get<std::string>());
		}

		json file;
		WriteEntities(file, scene, parts, context, root);
		file["Entities"].insert(file["Entities"].begin(), std::move(first));
		if (!WriteJson(Paths::Resolve(old->Path), file)) return false;
		const auto prefab = Assets::LoadPrefab(old->Path);
		if (prefab->IsMissing) return false;

		// A material that this copy brought in is now one of the prefab
		MaterialMap materials;
		for (size_t i = 0; i < context.Materials.size(); i++)
			materials[context.Materials[i]] = prefab->Materials[i];
		ReplaceMaterials(registry, root, materials);
		for (entt::entity part : parts)  // Else it would count as a change (Chapter 69c)
			ReplaceMaterials(registry, part, materials);
		UpdatePrefabs(scene);
		VP_CORE_INFO("Saved {} entities to {}", prefab->Entities.size(), prefab->Path);
		return true;
	}

	bool AddToPrefab(Scene& scene, entt::entity entity, entt::entity copy)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(entity) || registry.all_of<PrefabPart>(entity)) return false;
		const std::vector<entt::entity> copies = GetPrefabCopies(scene, scene.GetParent(entity));
		const entt::entity root = copy == entt::null && !copies.empty() ? copies.front() : copy;
		const std::vector<entt::entity> added = CollectSaved(scene, entity);
		if (std::find(copies.begin(), copies.end(), root) == copies.end() || added.empty()
			|| !std::all_of(copies.begin(), copies.end(), [&](entt::entity each) { return IsReady(registry.get<PrefabCopy>(each)); })
			|| std::find(added.begin(), added.end(), scene.GetActiveCamera()) != added.end())
		{
			VP_CORE_ERROR("Cannot add this to a prefab. It is not directly below a copy, is not saved, or contains the active camera, or a file is missing");
			return false;
		}
		const std::shared_ptr<const Prefab> old = registry.get<PrefabCopy>(root).Source;
		if (!CanContain(registry, added, old->Path)) return false;

		// The old text and the new entries. Other changes of this copy stay out of the file (Chapter 69d)
		std::vector<entt::entity> parts, others;
		CollectParts(scene, root, parts, others);
		FileContext context;
		context.HasMaterials = true;
		context.Materials = old->Materials;  // They keep their numbers
		for (entt::entity part : parts)
			context.IDs[part] = part == root ? old->RootID : GetPartID(registry, registry.get<PrefabPart>(part), root);
		if (!old->Parts.contains(context.IDs[scene.GetParent(entity)]) && scene.GetParent(entity) != root)
		{
			VP_CORE_ERROR("Cannot add this to {}. Its parent is not in that file", old->Path);
			return false;
		}
		json file;
		WriteEntities(file, scene, added, context);
		file["Entities"].insert(file["Entities"].begin(), old->Entities.begin(), old->Entities.end());
		if (!WriteJson(Paths::Resolve(old->Path), file)) return false;
		const auto prefab = Assets::LoadPrefab(old->Path);
		if (prefab->IsMissing) return false;

		MaterialMap materials;
		for (size_t i = 0; i < context.Materials.size(); i++)
			materials[context.Materials[i]] = prefab->Materials[i];
		for (entt::entity part : parts)
			ReplaceMaterials(registry, part, materials);
		for (entt::entity each : added)
			ReplaceMaterials(registry, each, materials);
		MakeParts(registry, added, root);
		UpdatePrefabs(scene);
		VP_CORE_INFO("Added {} entities to {}", added.size(), prefab->Path);
		return true;
	}

	// =========================================================================
	// One change (Chapter 70b)
	// =========================================================================

	// "PointLight.Range" is a field, "PointLight" a whole component
	static std::pair<std::string, std::string> SplitValue(const std::string& value)
	{
		const size_t dot = value.find('.');
		return { value.substr(0, dot), dot != std::string::npos ? value.substr(dot + 1) : "" };
	}

	// What the file of this copy gives to the entity
	static const json& GetOriginal(const entt::registry& registry, entt::entity entity, entt::entity copy)
	{
		static const json s_Empty = json::object();
		const Prefab& prefab = *registry.get<PrefabCopy>(copy).Source;
		if (entity == copy) return prefab.Root;
		const auto part = prefab.Parts.find(GetPartID(registry, registry.get<PrefabPart>(entity), copy));
		return part != prefab.Parts.end() ? part->second : s_Empty;
	}

	bool RevertValue(Scene& scene, entt::entity entity, const std::string& value)
	{
		entt::registry& registry = scene.GetRegistry();
		const std::vector<entt::entity> copies = GetPrefabCopies(scene, entity);
		if (copies.empty()) return false;
		const entt::entity root = copies.back();
		const Prefab& prefab = *registry.get<PrefabCopy>(root).Source;
		if (!IsReady(registry.get<PrefabCopy>(root)))
		{
			VP_CORE_ERROR("Cannot revert a value of {}. A file is missing or has just changed", prefab.Path);
			return false;
		}
		const auto [component, field] = SplitValue(value);
		const json& original = GetOriginal(registry, entity, root);
		const bool isInFile = original.contains(component);
		if ((entity == root && IsPersonal(component)) || (!isInFile && !field.empty())) return false;

		// The IDs and the numbers of the materials are those of the file
		FileContext context;
		context.Materials = prefab.AllMaterials;
		context.Entities = FindParts(scene, root, prefab);
		context.Entities[prefab.RootID] = root;

		json entry;
		if (!isInFile)
			entry["Removed"] = json::array({ component });
		else if (const ComponentType* type = ComponentRegistry::Find(component))
		{
			json object = json::object();
			for (const ComponentField& each : type->Fields)
			{
				if ((!field.empty() && each.Name != field) || (entity == root && each.Hidden)) continue;
				object[each.Name] = original[component].value(each.Name, json());

				// Its target can be a part that is gone
				const auto target = object[each.Name].is_string() ? UUID::FromText(object[each.Name].get<std::string>()) : std::nullopt;
				if (target && prefab.Parts.contains(*target) && !context.Entities.contains(*target)) object[each.Name] = nullptr;
			}
			entry[field.empty() ? "Added" : "Components"][component] = std::move(object);  // A component that is gone comes back only as a whole
		}
		else
			entry["Added"][component] = original[component];
		ReadDifferences(entry, registry, entity, context);
		return true;
	}

	// The part and all others below it, by their IDs in the file
	static std::set<UUID> CollectBelow(const Prefab& prefab, const UUID& part)
	{
		std::set<UUID> found;
		for (const auto& [id, parent] : prefab.Parents)
		{
			for (UUID each = id; prefab.Parents.contains(each) && !found.contains(id); each = prefab.Parents.at(each))
				if (each == part) found.insert(id);
		}
		return found;
	}

	void RestorePart(Scene& scene, entt::entity root, const UUID& part)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(root) || !registry.all_of<PrefabCopy>(root) || registry.all_of<PrefabPart>(root)) return;
		const std::shared_ptr<const Prefab> prefab = registry.get<PrefabCopy>(root).Source;
		if (!IsReady(registry.get<PrefabCopy>(root)))
		{
			VP_CORE_ERROR("Cannot bring back a part of {}. A file is missing or has just changed", prefab->Path);
			return;
		}
		for (entt::entity entity : registry.view<entt::entity>(entt::exclude<Transient>))
			scene.GetID(entity);
		FileContext context = MakeSceneContext(registry);
		UpdateCopy(scene, root, prefab, context, { .Parts = CollectBelow(*prefab, part) });
	}

	// ----- Into the file -----

	// The IDs that the entities of a copy have in its file, and its materials with their numbers
	static FileContext MakeFileContext(const Scene& scene, entt::entity copy)
	{
		const entt::registry& registry = scene.GetRegistry();
		const Prefab& prefab = *registry.get<PrefabCopy>(copy).Source;
		FileContext context;
		context.HasMaterials = true;
		context.Materials = prefab.Materials;
		std::vector<entt::entity> parts, others;
		CollectParts(scene, copy, parts, others);
		for (entt::entity part : parts)
			context.IDs[part] = part == copy ? prefab.RootID : GetPartID(registry, registry.get<PrefabPart>(part), copy);
		return context;
	}

	// Does the result of WriteDifferences() say something about it?
	static bool HasValue(const json& own, const std::string& component, const std::string& field)
	{
		const json& changed = FindObject(own, "Components");
		const json& added = FindObject(own, "Added");
		if (!field.empty()) return FindObject(changed, component.c_str()).contains(field) || FindObject(added, component.c_str()).contains(field);
		const json removed = own.value("Removed", json::array());
		return changed.contains(component) || added.contains(component) || std::find(removed.begin(), removed.end(), json(component)) != removed.end();
	}

	std::string CheckApply(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value)
	{
		entt::registry& registry = scene.GetRegistry();
		const std::vector<entt::entity> copies = GetPrefabCopies(scene, entity);
		if (std::find(copies.begin(), copies.end(), copy) == copies.end()) return "This entity does not belong to the copy";
		if (!std::all_of(copies.begin(), copies.end(), [&](entt::entity each) { return IsReady(registry.get<PrefabCopy>(each)); }))
			return "A file is missing or has just changed";

		const auto [component, field] = SplitValue(value);
		const Prefab& prefab = *registry.get<PrefabCopy>(copy).Source;
		const ComponentType* type = ComponentRegistry::Find(component);
		if (!type) return "Nobody has registered this component";
		if (entity == copy && IsPersonal(component)) return "Each copy has its own";
		if (!field.empty() && (!type->Has(registry, entity) || !GetOriginal(registry, entity, copy).contains(component)))
			return "The file does not have this component. Apply the whole component";

		FileContext context = MakeFileContext(scene, copy);
		context.IsQuiet = true;
		if (void* found = type->Find(registry, entity))
		{
			const auto* kept = registry.try_get<KeptReferences>(entity);
			for (const ComponentField& each : type->Fields)
			{
				if (!field.empty() && each.Name != field) continue;
				if (entity == copy && each.Hidden)
				{
					if (!field.empty()) return "Each copy has its own";
					continue;
				}
				bool isOutside = false;
				ForEachValue<entt::entity>(each.Get(found), [&](entt::entity target, int element)
				{
					isOutside |= registry.valid(target) ? !context.IDs.contains(target)
						: kept && kept->IDs.contains(KeptReferences::GetKey(component, each.Name, element));
				});
				if (isOutside) return each.Name + " points to an entity that is not in this copy";
			}
		}
		json own;
		WriteDifferences(own, registry, entity, copy, prefab, context);
		if (entity == copy) Filter(own, false);
		return HasValue(own, component, field) ? "" : "The file has this value already";
	}

	// Of an entity below a copy: the entity that has an entry in the file. A copy inside stands for all its parts
	static entt::entity FindEntryOf(const entt::registry& registry, entt::entity entity, entt::entity copy)
	{
		while (entity != copy && registry.get<PrefabPart>(entity).Copy != copy)
			entity = registry.get<PrefabPart>(entity).Copy;
		return entity;
	}

	static size_t FindEntry(const Prefab& prefab, const UUID& id)
	{
		const auto entry = std::find_if(prefab.Entities.begin(), prefab.Entities.end(), [&](const json& each) { return ReadID(each, "ID") == id; });
		return static_cast<size_t>(entry - prefab.Entities.begin());
	}

	// The entry of a file says about a part inside of another copy only what is different there. Make it say the same about one value
	static void CopyValue(const json& from, json& to, const std::string& component, const std::string& field)
	{
		if (!to.is_object()) to = json::object();  // The file had nothing to say about this part
		if (field.empty())
		{
			json removed = json::array();
			for (const json& name : to.value("Removed", json::array()))
				if (name != component) removed.push_back(name);
			for (const json& name : from.value("Removed", json::array()))
				if (name == component) removed.push_back(name);
			to["Removed"] = std::move(removed);
		}
		for (const char* group : { "Components", "Added" })
		{
			const json now = FindObject(from, group).value(component, json());
			json& all = to[group];
			if (!all.is_object()) all = json::object();
			if (field.empty())
			{
				all.erase(component);
				if (now.is_object()) all[component] = now;
			}
			else if (now.is_object() && now.contains(field))
				all[component][field] = now[field];
			else if (all.contains(component))
			{
				all[component].erase(field);
				if (all[component].empty() && group == std::string("Components")) all.erase(component);
			}
		}
		for (const char* group : { "Components", "Added", "Removed" })
			if (to.contains(group) && to[group].empty()) to.erase(group);
	}

	// The file gets these entries. Then the copy has its materials, and all copies follow
	static bool WriteEntries(Scene& scene, entt::entity copy, json entries, FileContext& context)
	{
		entt::registry& registry = scene.GetRegistry();
		const std::string path = registry.get<PrefabCopy>(copy).Source->Path;
		const size_t known = registry.get<PrefabCopy>(copy).Source->Materials.size();

		// The rest of the file stays as somebody has written it. Only new materials come at the end of the list
		json file, all;
		if (!ReadRoot(Paths::Resolve(path), file)) return false;
		WriteEntities(all, scene, {}, context);
		file["Version"] = all["Version"];
		if (known == 0) file["Materials"] = json::array();
		for (size_t i = known; i < context.Materials.size(); i++)
			file["Materials"].push_back(all["Materials"][i]);
		file["Entities"] = std::move(entries);
		if (!WriteJson(Paths::Resolve(path), file)) return false;
		const auto prefab = Assets::LoadPrefab(path);
		if (prefab->IsMissing) return false;

		MaterialMap materials;
		for (size_t i = 0; i < context.Materials.size(); i++)
		{
			materials[context.Materials[i]] = prefab->Materials[i];
			if (i < known) *prefab->Materials[i] = *context.Materials[i];  // Unsaved values stay unsaved (Chapter 70c)
		}
		for (const auto& [part, id] : context.IDs)
			ReplaceMaterials(registry, part, materials);
		UpdatePrefabs(scene);
		return true;
	}

	bool ApplyValue(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value)
	{
		entt::registry& registry = scene.GetRegistry();
		if (const std::string fault = CheckApply(scene, entity, copy, value); !fault.empty())
		{
			VP_CORE_ERROR("Cannot write {}: {}", value, fault);
			return false;
		}
		const auto [component, field] = SplitValue(value);
		const ComponentType& type = *ComponentRegistry::Find(component);
		const std::shared_ptr<const Prefab> old = registry.get<PrefabCopy>(copy).Source;
		FileContext context = MakeFileContext(scene, copy);
		json entries = old->Entities;
		const entt::entity owner = FindEntryOf(registry, entity, copy);
		json& entry = entries[FindEntry(*old, context.IDs[owner])];

		if (owner != copy && registry.all_of<PrefabCopy>(owner))
		{
			json now;
			WriteDifferences(now, registry, entity, owner, *registry.get<PrefabCopy>(owner).Source, context);
			if (entity == owner)
				CopyValue(now, entry, component, field);
			else
			{
				const std::string id = GetPartID(registry, registry.get<PrefabPart>(entity), owner).ToText();
				json& parts = entry["Parts"];
				CopyValue(now, parts[id], component, field);
				if (parts[id].empty()) parts.erase(id);
				if (parts.empty()) entry.erase("Parts");
			}
		}
		else if (!type.Has(registry, entity))
			entry["Components"].erase(component);
		else
		{
			const json now = WriteFields(type, registry, entity, context);
			json& object = entry["Components"][component];
			if (!object.is_object()) object = json::object();
			for (const ComponentField& each : type.Fields)
			{
				if ((field.empty() || each.Name == field) && !(entity == copy && each.Hidden))
					object[each.Name] = now.value(each.Name, json());
			}
		}
		if (!WriteEntries(scene, copy, std::move(entries), context)) return false;
		VP_CORE_INFO("Saved {} to {}", value, old->Path);
		return true;
	}

	// Nothing points to these IDs any more
	static void ClearReferences(json& value, const std::set<UUID>& ids)
	{
		for (json& each : value)
		{
			if (each.is_structured()) ClearReferences(each, ids);
			else if (each.is_string())
			{
				const auto id = UUID::FromText(each.get<std::string>());
				if (id && ids.contains(*id)) each = nullptr;
			}
		}
	}

	bool ApplyRemoval(Scene& scene, entt::entity root, const UUID& part)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(root) || !registry.all_of<PrefabCopy>(root) || registry.all_of<PrefabPart>(root)) return false;
		const std::shared_ptr<const Prefab> old = registry.get<PrefabCopy>(root).Source;
		if (!IsReady(registry.get<PrefabCopy>(root)) || !old->Parts.contains(part))
		{
			VP_CORE_ERROR("Cannot take a part out of {}. It is not there, or a file is missing or has just changed", old->Path);
			return false;
		}
		const std::set<UUID> gone = CollectBelow(*old, part);
		json entries = json::array();
		for (json entry : old->Entities)
		{
			const UUID id = *ReadID(entry, "ID");
			if (gone.contains(id)) continue;
			if (const auto nested = GetNested(*old, entry))
			{
				for (const auto& [inside, original] : nested->Parts)
					if (gone.contains(UUID::Combine(id, inside))) entry["Parts"][inside.ToText()] = nullptr;
			}
			ClearReferences(entry, gone);
			entries.push_back(std::move(entry));
		}
		FileContext context = MakeFileContext(scene, root);
		if (!WriteEntries(scene, root, std::move(entries), context)) return false;
		VP_CORE_INFO("Took {} entities out of {}", gone.size(), old->Path);
		return true;
	}

	std::string FindOtherValue(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value)
	{
		const entt::registry& registry = scene.GetRegistry();
		const auto [component, field] = SplitValue(value);
		bool isOutside = false;
		for (entt::entity outer : GetPrefabCopies(scene, entity))
		{
			if (outer == copy) isOutside = true;
			else if (isOutside)
			{
				const Prefab& prefab = *registry.get<PrefabCopy>(outer).Source;
				const entt::entity owner = FindEntryOf(registry, entity, outer);
				const size_t index = FindEntry(prefab, registry.get<PrefabPart>(owner).InFile);
				if (index >= prefab.Entities.size()) continue;
				const json& entry = prefab.Entities[index];
				const json& own = entity == owner ? entry
					: FindObject(FindObject(entry, "Parts"), GetPartID(registry, registry.get<PrefabPart>(entity), owner).ToText().c_str());
				if (HasValue(own, component, field)) return prefab.Path;
			}
		}
		return "";
	}

	// =========================================================================
	// Older versions of a file (Chapter 70e)
	// =========================================================================

	std::string ReadPrefabFile(const std::string& path)
	{
		std::ifstream stream(Paths::Resolve(path), std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	bool RestorePrefabFile(const std::string& path, const std::string& expected, const std::string& text)
	{
		const json now = json::parse(ReadPrefabFile(path), nullptr, false), known = json::parse(expected, nullptr, false);
		const auto getEntities = [](const json& file) { return file.is_object() ? file.value("Entities", json()) : json(); };
		if (getEntities(now) != getEntities(known))
		{
			VP_CORE_WARN("Another program has changed {}. The file stays as it is", path);
			return false;
		}
		if (text.empty())
		{
			std::error_code error;
			return fs::remove(Paths::Resolve(path), error);
		}

		// A material that was saved since then keeps its values of today
		json file = json::parse(text, nullptr, false);
		if (!file.is_object()) return false;
		const auto getMaterials = [](const json& root) { return root.is_object() ? root.value("Materials", json::array()) : json::array(); };
		const json materials = getMaterials(now), old = getMaterials(known);
		for (size_t i = 0; i < materials.size() && i < old.size() && i < file["Materials"].size(); i++)
			if (materials[i] != old[i]) file["Materials"][i] = materials[i];
		const std::string unsaved = Assets::GetMaterialTexts()[path];
		if (!WriteJson(Paths::Resolve(path), file)) return false;
		const auto prefab = Assets::LoadPrefab(path);
		Assets::ReadChangedMaterials(unsaved);
		return !prefab->IsMissing;
	}

	ValueTexts GetValueTexts(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value)
	{
		entt::registry& registry = scene.GetRegistry();
		const Prefab& prefab = *registry.get<PrefabCopy>(copy).Source;
		const auto [component, field] = SplitValue(value);
		const ComponentType* type = ComponentRegistry::Find(component);
		if (!type || field.empty() || !type->Has(registry, entity)) return {};

		FileContext context = MakeSceneContext(registry);
		context.IsQuiet = true;
		const json now = WriteFields(*type, registry, entity, context);
		const auto known = std::find_if(type->Fields.begin(), type->Fields.end(), [&](const auto& other) { return other.Name == field; });
		if (known == type->Fields.end()) return {};
		const auto describeOne = [&](const json& each, const auto& materials, const auto& getName) -> std::string
		{
			if (each.is_null()) return "None";
			if (each.is_boolean()) return each.get<bool>() ? "On" : "Off";
			if (each.is_array())
			{
				std::string text;
				for (const json& number : each) text += (text.empty() ? "" : ", ") + number.dump();
				return text;
			}
			if (each.is_string())
			{
				const auto id = UUID::FromText(each.get<std::string>());
				return id ? getName(*id) : each.get<std::string>();
			}
			if (known->IsMaterial && each.is_number_unsigned() && each.get<size_t>() < materials.size())
				return materials[each.get<size_t>()]->Name;
			return each.dump();
		};
		const auto describe = [&](const json& all, const auto& materials, const auto& getName) -> std::string
		{
			if (!known->IsList || !all.is_array()) return describeOne(all, materials, getName);
			if (all.empty()) return "Empty";
			std::string text;  // One line for each element, but not for a thousand (Chapter 70d)
			for (size_t i = 0; i < all.size() && i < 10; i++)
				text += "\n" + std::to_string(i + 1) + ": " + describeOne(all[i], materials, getName);
			return all.size() > 10 ? text + "\nand " + std::to_string(all.size() - 10) + " more" : text;
		};
		ValueTexts texts;
		texts.InFile = describe(FindObject(GetOriginal(registry, entity, copy), component.c_str()).value(field, json()), prefab.AllMaterials, [&](const UUID& id)
		{
			const auto part = prefab.Parts.find(id);
			return FindObject(part != prefab.Parts.end() ? part->second : prefab.Root, "Name").value("Value", id.ToText());
		});
		texts.InCopy = describe(now.value(field, json()), context.Materials, [&](const UUID& id)
		{
			const auto* name = registry.try_get<Name>(scene.Find(id));
			return name ? name->Value : id.ToText();
		});
		return texts;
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

	bool IsPrefabMissing(const std::shared_ptr<const Prefab>& prefab)
	{
		return prefab && Assets::GetPrefab(prefab->Path)->IsMissing;
	}

	void ShowMissingPrefabs(Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();
		std::vector<entt::entity> missing;
		for (entt::entity copy : registry.view<PrefabCopy>())
		{
			if (IsPrefabMissing(scene, copy)) missing.push_back(copy);
		}
		for (entt::entity copy : missing)
		{
			const entt::entity cube = scene.Add(Assets::GetMesh("builtin/cube"), "Missing");
			registry.get<MeshRenderer>(cube).Surface->BaseColor = glm::vec4(1.0f, 0.0f, 1.0f, 1.0f);
			registry.emplace<Transient>(cube);
			registry.emplace<MissingCube>(cube);
			scene.SetParent(cube, copy, false);
		}
	}

	bool IsPrefabMaterial(const Scene& scene, entt::entity entity, const std::shared_ptr<Material>& material)
	{
		return Assets::FindID(material).empty() && !FindMaterialFile(scene, entity, material).empty();
	}

	std::string FindMaterialFile(const Scene& scene, entt::entity entity, const std::shared_ptr<Material>& material)
	{
		if (const std::string id = Assets::FindID(material); !id.empty()) return id;
		for (entt::entity root : GetPrefabCopies(scene, entity))
		{
			const Prefab& prefab = *scene.GetRegistry().get<PrefabCopy>(root).Source;
			if (std::find(prefab.Materials.begin(), prefab.Materials.end(), material) != prefab.Materials.end()) return prefab.Path;
		}
		return "";
	}
}

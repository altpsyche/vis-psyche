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
				auto* const* material = std::get_if<std::shared_ptr<Material>*>(&value);
				if (!material) continue;

				const auto other = materials.find(**material);
				if (other != materials.end()) **material = other->second;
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
	static void MakeParts(entt::registry& registry, const std::vector<entt::entity>& entities, entt::entity copy, bool isNew)
	{
		for (entt::entity entity : entities)
		{
			if (entity == copy) continue;
			UUID& id = registry.get<Identity>(entity).ID;
			if (!registry.all_of<PrefabPart>(entity))  // Else it is a part of a copy inside
				registry.emplace<PrefabPart>(entity, id, copy, isNew);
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
		MakeParts(registry, saved, entity, false);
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
		registry.remove<UnknownComponents>(entity);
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

	void WriteCopy(json& entry, Scene& scene, entt::entity root, FileContext& context)
	{
		entt::registry& registry = scene.GetRegistry();
		const Prefab& prefab = *registry.get<PrefabCopy>(root).Source;
		WriteDifferences(entry, registry, root, root, prefab, context);

		const std::map<UUID, entt::entity> found = FindParts(scene, root, prefab);
		json parts = json::object();
		for (const auto& [id, original] : prefab.Parts)
		{
			const auto part = found.find(id);
			json own;  // null: the part is gone
			if (part != found.end())
			{
				own = json::object();
				WriteDifferences(own, registry, part->second, root, prefab, context);
				if (own.empty()) continue;
			}
			parts[id.ToText()] = std::move(own);
		}
		if (!parts.empty()) entry["Parts"] = std::move(parts);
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
		ReadDifferences(entry, registry, root, context);

		const std::map<UUID, entt::entity> found = FindParts(scene, root, prefab);
		for (const auto& [key, own] : FindObject(entry, "Parts").items())
		{
			const auto id = UUID::FromText(key);
			if (const auto part = id ? found.find(*id) : found.end(); part != found.end())
				ReadDifferences(own, registry, part->second, context);
			else if (!own.is_null())
				VP_CORE_WARN("{} has no part {}. What was different there is left out", prefab.Path, key);
		}
	}

	entt::entity AddPrefab(Scene& scene, const std::string& path)
	{
		const auto prefab = Assets::GetPrefab(path);
		return !IsComplete(*prefab) ? entt::null : CreateCopy(scene, prefab, UUID::Create());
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

	// These always belong to the copy and never to the file. So do hidden fields
	static bool IsPersonal(const std::string& component)
	{
		return component == "Name" || component == "Transform" || component == "Disabled";
	}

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
		return context;
	}

	// What gets the values of the file again: nothing, one part (Chapter 69c), or everything
	struct Reverted
	{
		bool IsAll = false;
		std::string Part = "";  // Its ID in the file
	};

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
		else if (own.contains("Parts"))
			own["Parts"].erase(reverted.Part);
		registry.remove<UnknownComponents>(root);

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
				// AddToPrefab() without ApplyToPrefab(), or the camera. It belongs to the scene (again)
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

	void UpdatePrefabs(Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();
		std::map<std::shared_ptr<const Prefab>, std::shared_ptr<const Prefab>> newest;
		std::vector<entt::entity> old;
		for (auto [root, copy] : registry.view<PrefabCopy>(entt::exclude<PrefabPart>).each())
		{
			const auto [entry, isNew] = newest.try_emplace(copy.Source);
			if (isNew) entry->second = Assets::GetPrefab(copy.Source->Path);
			// If something is missing, the references to it are lost already. Only LoadScene() brings them back
			if (entry->second != copy.Source && IsComplete(*copy.Source) && IsComplete(*entry->second)) old.push_back(root);
		}
		if (old.empty()) return;

		for (entt::entity entity : registry.view<entt::entity>(entt::exclude<Transient>))  // Chapter 62
			scene.GetID(entity);  // The roots can point to all of them
		FileContext context = MakeSceneContext(registry);
		for (entt::entity root : old)
			if (registry.valid(root))  // The behaviours of another copy can have removed it (Chapter 66)
				UpdateCopy(scene, root, newest[registry.get<PrefabCopy>(root).Source], context, {});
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
		UpdateCopy(scene, root, prefab, context, { .Part = GetPartID(registry, registry.get<PrefabPart>(part), root).ToText() });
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
			for (const auto& [key, own] : FindObject(entry, "Parts").items())
			{
				const UUID id = *UUID::FromText(key);
				const UUID rootID = registry.get<Identity>(root).ID;
				if (own.is_null())
				{
					const json& name = FindObject(copy.Source->Parts.at(id), "Name");
					changes[rootID].Gone.push_back(name.value("Value", key));
				}
				else
					changes[UUID::Combine(rootID, id)].Values = ListValues(own);
			}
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

	bool AddToPrefab(Scene& scene, entt::entity entity)
	{
		entt::registry& registry = scene.GetRegistry();
		if (!registry.valid(entity) || registry.all_of<PrefabPart>(entity)) return false;
		const entt::entity root = scene.GetPrefabRoot(scene.GetParent(entity));
		const std::vector<entt::entity> added = CollectSaved(scene, entity);
		if (root == entt::null || added.empty() || !IsReady(registry.get<PrefabCopy>(root))
			|| std::find(added.begin(), added.end(), scene.GetActiveCamera()) != added.end())
		{
			VP_CORE_ERROR("Cannot add this to a prefab. It is not directly below a copy, is not saved, or contains the active camera");
			return false;
		}
		if (!CanContain(registry, added, registry.get<PrefabCopy>(root).Source->Path)) return false;

		for (entt::entity each : added)
			scene.GetID(each);
		MakeParts(registry, added, root, true);
		return true;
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
			scene.SetParent(cube, copy, false);
		}
	}

	bool IsPrefabMaterial(const Scene& scene, entt::entity entity, const std::shared_ptr<Material>& material)
	{
		if (!Assets::FindID(material).empty()) return false;
		for (entt::entity root : GetPrefabCopies(scene, entity))
		{
			const auto& materials = scene.GetRegistry().get<PrefabCopy>(root).Source->Materials;
			if (std::find(materials.begin(), materials.end(), material) != materials.end()) return true;
		}
		return false;
	}
}

#include "SceneFile.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Components.h"
#include "JsonFiles.h"
#include "Paths.h"
#include "Scene.h"
#include "VizEngine/Log.h"

#include <fstream>
#include <map>
#include <set>

namespace fs = std::filesystem;

namespace VizEngine
{
	// Goes up when an older engine would read a new file in the wrong way. 2: links to prefabs (Chapter 60),
	// 3: changed parts of their copies (Chapter 69c)
	static constexpr int s_Version = 3;

	// The entity and everything below it, as in the object list. A parent comes before its children
	static void Collect(const Scene& scene, entt::entity entity, std::vector<entt::entity>& saved)
	{
		if (scene.GetRegistry().all_of<Transient>(entity)) return;

		saved.push_back(entity);
		for (entt::entity child : scene.GetChildren(entity))
			Collect(scene, child, saved);
	}

	std::vector<entt::entity> CollectSaved(const Scene& scene, entt::entity entity)
	{
		std::vector<entt::entity> saved;
		Collect(scene, entity, saved);
		return saved;
	}

	// Those without a file. WriteComponents() has filled the list
	static json WriteMaterials(const FileContext& context)
	{
		json materials = json::array();
		for (const auto& material : context.Materials)
		{
			json entry;
			entry["name"] = material->Name;
			entry.update(WriteMaterial(*material));
			materials.push_back(std::move(entry));
		}
		return materials;
	}

	void WriteEntities(json& root, Scene& scene, const std::vector<entt::entity>& saved, FileContext& context, entt::entity copy)
	{
		entt::registry& registry = scene.GetRegistry();
		context.HasMaterials = true;
		for (entt::entity entity : saved)
			context.IDs.try_emplace(entity, scene.GetID(entity));  // A part can have its ID already (Chapter 60b)

		const std::set<entt::entity> written(saved.begin(), saved.end());
		json entities = json::array();
		for (entt::entity entity : saved)
		{
			// The link stands for it (Chapter 60), if there is one (Chapter 69b)
			if (const auto* part = registry.try_get<PrefabPart>(entity); part && part->Copy != copy && written.contains(part->Copy)) continue;

			json entry;
			entry["ID"] = context.IDs[entity].ToText();
			if (const auto parent = context.IDs.find(scene.GetParent(entity)); parent != context.IDs.end())
				entry["Parent"] = parent->second.ToText();
			else if (const auto* kept = registry.try_get<KeptParent>(entity); kept && context.KeepsMissing)
				entry["Parent"] = kept->ID.ToText();  // Chapter 69d

			if (const auto* link = registry.try_get<PrefabCopy>(entity))
			{
				entry["Prefab"] = link->Source->Path;
				WriteCopy(entry, scene, entity, context);
			}
			else
				entry["Components"] = WriteComponents(registry, entity, context);
			entities.push_back(std::move(entry));
		}

		root["Version"] = s_Version;
		root["Materials"] = WriteMaterials(context);
		root["Entities"] = std::move(entities);
	}

	// Everything that belongs into the file
	static std::vector<entt::entity> CollectScene(const Scene& scene)
	{
		std::vector<entt::entity> saved;
		for (entt::entity root : scene.GetRoots())
			Collect(scene, root, saved);
		return saved;
	}

	static json WriteScene(Scene& scene)
	{
		for (entt::entity entity : scene.GetRegistry().view<entt::entity>(entt::exclude<Transient>))
			scene.GetID(entity);  // Every entity that we save needs one from here on (Chapter 62)

		json root;
		root["Version"] = s_Version;
		if (const entt::entity camera = scene.GetActiveCamera(); camera != entt::null)
			root["Camera"] = scene.GetID(camera).ToText();
		else if (scene.GetMissingCamera() != UUID())
			root["Camera"] = scene.GetMissingCamera().ToText();  // Chapter 69d
		FileContext context;
		context.KeepsMissing = true;
		WriteEntities(root, scene, CollectScene(scene), context);
		return root;
	}

	bool SaveScene(const fs::path& file, Scene& scene)
	{
		const json root = WriteScene(scene);
		if (!WriteJson(file, root)) return false;

		VP_CORE_INFO("Saved {} entities to {}", root["Entities"].size(), Paths::ToUtf8(file));
		return true;
	}

	std::string WriteSceneText(Scene& scene)
	{
		return WriteScene(scene).dump(2) + '\n';  // As in WriteJson()
	}

	// The ID in an entry of a JSON object. Nothing if it is missing or wrong
	std::optional<UUID> ReadID(const json& object, const char* key)
	{
		const auto entry = object.find(key);
		return entry != object.end() && entry->is_string() ? UUID::FromText(entry->get<std::string>()) : std::nullopt;
	}

	const json& FindObject(const json& entry, const char* key)
	{
		static const json s_Empty = json::object();
		const auto object = entry.find(key);
		return object != entry.end() && object->is_object() ? *object : s_Empty;
	}

	// After parsing, wherever the text came from (Chapter 67e)
	static bool CheckRoot(const json& root, const std::string& name)
	{
		if (!root.is_object() || !root.contains("Entities") || !root["Entities"].is_array())
		{
			VP_CORE_ERROR("{} is missing or has no entities", name);
			return false;
		}
		const auto version = root.find("Version");
		if (version == root.end() || !version->is_number_integer() || version->get<int>() > s_Version)
		{
			VP_CORE_ERROR("{} has no version, or comes from a newer engine", name);
			return false;
		}
		return true;
	}

	bool ReadRoot(const fs::path& file, json& root)
	{
		std::ifstream stream(file);
		root = json::parse(stream, nullptr, false);  // false: no exception (Chapter 55)
		return CheckRoot(root, Paths::ToUtf8(file));
	}

	void ReadMaterials(const json& root, const std::string& file, FileContext& context)
	{
		const auto materials = root.find("Materials");
		if (materials == root.end() || !materials->is_array()) return;

		for (const json& entry : *materials)
		{
			auto material = std::make_shared<Material>();
			if (const auto text = entry.find("name"); text != entry.end() && text->is_string())
				material->Name = text->get<std::string>();
			ReadMaterial(entry, file, *material);
			context.Materials.push_back(std::move(material));
		}
	}

	// Add all entities of the text to the scene, in its order
	static std::vector<entt::entity> ReadEntities(const json& root, const std::string& name, Scene& scene, FileContext& context)
	{
		entt::registry& registry = scene.GetRegistry();

		// First all entities, without anything. A component or a child can come before what it points to
		std::vector<entt::entity> created;
		for (const json& entry : root["Entities"])
		{
			auto id = ReadID(entry, "ID");
			if (!id || context.Entities.contains(*id))
			{
				VP_CORE_WARN("{}: \"ID\" of an entity is missing, wrong or used twice. It gets a new one", name);
				id = UUID::Create();
			}

			const auto link = entry.find("Prefab");
			if (link == entry.end() || !link->is_string())
			{
				created.push_back(context.Entities[*id] = scene.CreateWithID(*id));
				continue;
			}

			// The whole copy, because the scene can point to what is inside (Chapter 60)
			created.push_back(CreateCopy(scene, Assets::GetPrefab(link->get<std::string>()), *id));
			RemoveParts(entry, scene, created.back());  // Before somebody can find them
			for (entt::entity part : CollectSaved(scene, created.back()))
				context.Entities[scene.GetID(part)] = part;
		}

		// An ID that nobody has can belong to a missing part. If nothing is missing, it is an error (Chapter 69d)
		context.KeepsMissing = HasMissing(registry);

		for (size_t i = 0; i < created.size(); i++)
		{
			const json& entry = root["Entities"][i];
			if (registry.all_of<PrefabCopy>(created[i]))
				ReadCopy(entry, scene, created[i], context);
			else if (const auto components = entry.find("Components"); components != entry.end() && components->is_object())
				ReadComponents(*components, registry, created[i], context);
		}

		// Parents last, because both sides need a Transform. The numbers in it are relative already
		for (size_t i = 0; i < created.size(); i++)
		{
			const json& entry = root["Entities"][i];
			if (!entry.contains("Parent")) continue;

			const auto id = ReadID(entry, "Parent");
			const auto parent = id ? context.Entities.find(*id) : context.Entities.end();
			if (id && parent == context.Entities.end() && context.KeepsMissing)
				registry.emplace_or_replace<KeptParent>(created[i], *id);
			else if (parent == context.Entities.end() || !scene.SetParent(created[i], parent->second, false))
				VP_CORE_WARN("{}: {} cannot be the parent of an entity. That one gets no parent", name, entry["Parent"].dump());
		}
		return created;
	}

	static void ReadScene(const json& root, const std::string& name, Scene& scene)
	{
		scene.Clear();
		FileContext context;
		ReadMaterials(root, name, context);
		const std::vector<entt::entity> created = ReadEntities(root, name, scene, context);

		const auto id = ReadID(root, "Camera");
		if (const auto camera = id ? context.Entities.find(*id) : context.Entities.end(); camera != context.Entities.end())
			scene.SetActiveCamera(camera->second);
		else if (id && context.KeepsMissing)
			scene.SetMissingCamera(*id);
		else
			VP_CORE_WARN("{}: the scene has no camera", name);
	}

	// Both first look at the text. If something is wrong there, the scene stays as it is
	bool LoadScene(const fs::path& file, Scene& scene)
	{
		json root;
		if (!ReadRoot(file, root)) return false;
		ReadScene(root, Paths::ToUtf8(file), scene);
		VP_CORE_INFO("Loaded {} entities from {}", root["Entities"].size(), Paths::ToUtf8(file));  // Not for a text: undo reads one each time (Chapter 70e)
		return true;
	}

	bool ReadSceneText(const std::string& text, const std::string& name, Scene& scene)
	{
		const json root = json::parse(text, nullptr, false);
		if (!CheckRoot(root, name)) return false;
		ReadScene(root, name, scene);
		return true;
	}

	// =========================================================================
	// Some entities as text (Chapter 69b)
	// =========================================================================

	std::string WriteBranches(Scene& scene, const std::vector<entt::entity>& entities)
	{
		std::vector<entt::entity> saved;
		for (entt::entity entity : entities)
			Collect(scene, entity, saved);

		// A parent or a reference outside of the text keeps its ID. Perhaps the scene has it when the text comes back
		entt::registry& registry = scene.GetRegistry();
		FileContext context = MakeContext(registry);
		context.KeepsMissing = true;
		for (entt::entity entity : saved)
			context.IDs[entity] = scene.GetID(entity);

		// The ID of a part starts at its outermost copy (Chapter 60b). In the text, that can be another one than in the scene
		const std::set<entt::entity> written(saved.begin(), saved.end());
		for (entt::entity entity : saved)
		{
			entt::entity copy = entity;
			for (const PrefabPart* part; (part = registry.try_get<PrefabPart>(copy)) && written.contains(part->Copy);)
				copy = part->Copy;
			if (copy != entity)
				context.IDs[entity] = UUID::Combine(context.IDs[copy], GetPartID(registry, registry.get<PrefabPart>(entity), copy));
		}

		json root;
		WriteEntities(root, scene, saved, context);
		return root.dump(2) + '\n';
	}

	// Wherever they are in the text, also in components that nobody has registered
	static void ReplaceIDs(json& value, const std::map<std::string, std::string>& ids)
	{
		if (value.is_string())
		{
			const auto id = ids.find(value.get<std::string>());
			if (id != ids.end()) value = id->second;
		}
		else if (value.is_structured())
		{
			for (json& each : value)
				ReplaceIDs(each, ids);
		}
	}

	// A material without a file that the scene has already is used again. Otherwise, each copy would bring another one
	static void ShareMaterials(Scene& scene, std::vector<std::shared_ptr<Material>>& materials)
	{
		if (materials.empty()) return;
		entt::registry& registry = scene.GetRegistry();
		for (entt::entity entity : registry.view<entt::entity>(entt::exclude<PrefabCopy, PrefabPart>))  // Those belong to the prefab
		{
			for (const ComponentType& type : ComponentRegistry::GetAll())
			{
				void* component = type.Find(registry, entity);
				if (!component) continue;
				for (const ComponentField& field : type.Fields)
				{
					const FieldValue value = field.Get(component);
					ForEachValue<std::shared_ptr<Material>>(value, [&](const std::shared_ptr<Material>& known, int)
					{
						if (!known || !Assets::FindID(known).empty()) return;
						for (auto& material : materials)
						{
							if (material->Name == known->Name && WriteMaterial(*material) == WriteMaterial(*known))
								material = known;
						}
					});
				}
			}
		}
	}

	std::vector<entt::entity> ReadBranches(const std::string& text, const std::string& name, Scene& scene)
	{
		json root = json::parse(text, nullptr, false);
		if (!CheckRoot(root, name)) return {};

		std::map<std::string, std::string> ids;  // From the old to the new ones
		for (const json& entry : root["Entities"])
		{
			const UUID id = ReadID(entry, "ID").value_or(UUID());
			const UUID newID = UUID::Create();
			ids[id.ToText()] = newID.ToText();

			const auto link = entry.find("Prefab");
			if (link == entry.end() || !link->is_string()) continue;
			const auto prefab = Assets::GetPrefab(link->get<std::string>());
			if (!IsComplete(*prefab))
			{
				VP_CORE_ERROR("{}: {} is missing, so nothing is added", name, prefab->Path);
				return {};
			}
			for (const UUID& part : CollectIDs(*prefab))
				ids.try_emplace(UUID::Combine(id, part).ToText(), UUID::Combine(newID, part).ToText());
		}

		FileContext context = MakeContext(scene.GetRegistry());
		std::vector<bool> isOutermost;
		for (json& entry : root["Entities"])
		{
			const auto parent = ReadID(entry, "Parent");
			isOutermost.push_back(!parent || !ids.contains(parent->ToText()));
			if (parent && isOutermost.back() && !context.Entities.contains(*parent))
				entry.erase("Parent");  // It was in another scene
		}
		ReplaceIDs(root["Entities"], ids);
		ReadMaterials(root, name, context);
		ShareMaterials(scene, context.Materials);

		std::vector<entt::entity> outermost;
		const std::vector<entt::entity> created = ReadEntities(root, name, scene, context);
		for (size_t i = 0; i < created.size(); i++)
		{
			if (isOutermost[i]) outermost.push_back(created[i]);
		}
		return outermost;
	}

	// =========================================================================
	// One component (Chapter 70)
	// =========================================================================

	std::string WriteComponent(Scene& scene, entt::entity entity, const std::string& component, const std::string& field)
	{
		entt::registry& registry = scene.GetRegistry();
		const ComponentType* type = ComponentRegistry::Find(component);
		if (!type || !type->Saved || !type->Has(registry, entity)) return "";

		// Everything that a field can point to has an ID, also if nobody has asked for it yet
		for (entt::entity each : registry.view<entt::entity>(entt::exclude<Transient>))
			scene.GetID(each);
		FileContext context = MakeContext(registry);
		context.HasMaterials = true;
		context.KeepsMissing = true;

		json object = WriteFields(*type, registry, entity, context);
		for (const ComponentField& each : type->Fields)
		{
			if (!field.empty() && each.Name != field)
				object.erase(each.Name);
			else if (!object.contains(each.Name))
				object[each.Name] = nullptr;  // No target or no sky is a value too
		}
		json root;
		root["Component"] = component;
		root["Values"] = std::move(object);
		root["Materials"] = WriteMaterials(context);
		return root.dump(2) + '\n';
	}

	std::string FindComponent(const std::string& text, const std::string& field)
	{
		const json root = json::parse(text, nullptr, false);
		if (!root.is_object() || !root.contains("Component") || !root.contains("Values")) return "";
		if (!root["Component"].is_string() || !root["Values"].is_object()) return "";
		if (!field.empty() && !root["Values"].contains(field)) return "";
		const std::string name = root["Component"];
		return ComponentRegistry::Find(name) ? name : "";
	}

	bool ReadComponent(const std::string& text, const std::string& name, Scene& scene, const std::vector<entt::entity>& entities,
		const std::string& field)
	{
		const std::string component = FindComponent(text, field);
		if (component.empty())
		{
			VP_CORE_ERROR("{} contains no component of this project", name);
			return false;
		}
		const json root = json::parse(text);
		const json values = field.empty() ? root["Values"] : json{ { field, root["Values"][field] } };
		entt::registry& registry = scene.GetRegistry();
		FileContext context = MakeContext(registry);
		context.KeepsMissing = HasMissing(registry);
		ReadMaterials(root, name, context);
		ShareMaterials(scene, context.Materials);
		for (entt::entity entity : entities)
			ReadComponents({ { component, values } }, registry, entity, context);
		return true;
	}
}

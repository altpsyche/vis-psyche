#include "SceneFile.h"
#include "Assets.h"
#include "Components.h"
#include "JsonFiles.h"
#include "Paths.h"
#include "Scene.h"
#include "VizEngine/Log.h"

#include <fstream>

namespace fs = std::filesystem;

namespace VizEngine
{
	// Goes up when an older engine would read a new file in the wrong way. 2: links to prefabs (Chapter 60)
	static constexpr int s_Version = 2;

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

	void WriteEntities(json& root, Scene& scene, const std::vector<entt::entity>& saved, FileContext& context, entt::entity copy)
	{
		entt::registry& registry = scene.GetRegistry();
		context.HasMaterials = true;
		for (entt::entity entity : saved)
			context.IDs.try_emplace(entity, scene.GetID(entity));  // A part can have its ID already (Chapter 60b)

		json entities = json::array();
		for (entt::entity entity : saved)
		{
			// The link stands for it (Chapter 60)
			if (const auto* part = registry.try_get<PrefabPart>(entity); part && part->Copy != copy) continue;

			json entry;
			entry["ID"] = context.IDs[entity].ToText();
			if (const auto parent = context.IDs.find(scene.GetParent(entity)); parent != context.IDs.end())
				entry["Parent"] = parent->second.ToText();

			if (const auto* link = registry.try_get<PrefabCopy>(entity))
			{
				entry["Prefab"] = link->Source->Path;
				WriteDifferences(entry, registry, entity, *link->Source, context);
			}
			else
				entry["Components"] = WriteComponents(registry, entity, context);
			entities.push_back(std::move(entry));
		}

		json materials = json::array();
		for (const auto& material : context.Materials)  // WriteComponents() has filled it
		{
			json entry;
			entry["name"] = material->Name;
			entry.update(WriteMaterial(*material));
			materials.push_back(std::move(entry));
		}

		root["Version"] = s_Version;
		root["Materials"] = std::move(materials);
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

	std::string CheckScene(const Scene& scene)
	{
		const entt::registry& registry = scene.GetRegistry();
		const std::vector<entt::entity> saved = CollectScene(scene);

		// Its parts are not there, so references to them would get lost (Chapter 60)
		for (entt::entity entity : saved)
		{
			const auto* copy = registry.try_get<PrefabCopy>(entity);
			if (copy && copy->Source->IsMissing)
				return copy->Source->Path + " is missing. Repair it and load the scene again, or delete the copy";
		}

		// They would be in neither of the two files (Chapter 60b)
		for (entt::entity entity : saved)
		{
			const auto* part = registry.try_get<PrefabPart>(entity);
			if (part && part->IsNew)
				return registry.get<PrefabCopy>(part->Copy).Source->Path + " has new parts. Apply them to the prefab, or revert the copy";
		}
		return "";
	}

	static json WriteScene(Scene& scene)
	{
		for (entt::entity entity : scene.GetRegistry().view<entt::entity>(entt::exclude<Transient>))
			scene.GetID(entity);  // Every entity that we save needs one from here on (Chapter 62)

		json root;
		root["Version"] = s_Version;
		if (const entt::entity camera = scene.GetActiveCamera(); camera != entt::null)
			root["Camera"] = scene.GetID(camera).ToText();
		FileContext context;
		WriteEntities(root, scene, CollectScene(scene), context);
		return root;
	}

	bool SaveScene(const fs::path& file, Scene& scene)
	{
		if (const std::string fault = CheckScene(scene); !fault.empty())
		{
			VP_CORE_ERROR("The scene is not saved, because {}", fault);
			return false;
		}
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

	static void ReadScene(const json& root, const std::string& name, Scene& scene)
	{
		scene.Clear();
		entt::registry& registry = scene.GetRegistry();
		FileContext context;
		ReadMaterials(root, name, context);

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
			for (entt::entity part : CollectSaved(scene, created.back()))
				context.Entities[scene.GetID(part)] = part;
		}

		for (size_t i = 0; i < created.size(); i++)
		{
			const json& entry = root["Entities"][i];
			if (registry.all_of<PrefabCopy>(created[i]))
				ReadDifferences(entry, registry, created[i], context);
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
			if (parent == context.Entities.end() || !scene.SetParent(created[i], parent->second, false))
				VP_CORE_WARN("{}: {} cannot be the parent of an entity. That one gets no parent", name, entry["Parent"].dump());
		}

		const auto id = ReadID(root, "Camera");
		if (const auto camera = id ? context.Entities.find(*id) : context.Entities.end(); camera != context.Entities.end())
			scene.SetActiveCamera(camera->second);
		else
			VP_CORE_WARN("{}: the scene has no camera", name);

		VP_CORE_INFO("Loaded {} entities from {}", created.size(), name);
	}

	// Both first look at the text. If something is wrong there, the scene stays as it is
	bool LoadScene(const fs::path& file, Scene& scene)
	{
		json root;
		if (!ReadRoot(file, root)) return false;
		ReadScene(root, Paths::ToUtf8(file), scene);
		return true;
	}

	bool ReadSceneText(const std::string& text, const std::string& name, Scene& scene)
	{
		const json root = json::parse(text, nullptr, false);
		if (!CheckRoot(root, name)) return false;
		ReadScene(root, name, scene);
		return true;
	}
}

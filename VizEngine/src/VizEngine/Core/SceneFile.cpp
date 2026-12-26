#include "SceneFile.h"
#include "Components.h"
#include "JsonFiles.h"
#include "Paths.h"
#include "Scene.h"
#include "VizEngine/Log.h"

#include <fstream>

namespace fs = std::filesystem;

namespace VizEngine
{
	// Goes up when an old file can no longer be read as it is
	static constexpr int s_Version = 1;

	// The entity and everything below it, as in the object list. A parent comes before its children
	static void Collect(const Scene& scene, entt::entity entity, std::vector<entt::entity>& saved)
	{
		if (scene.GetRegistry().all_of<Transient>(entity)) return;

		saved.push_back(entity);
		for (entt::entity child : scene.GetChildren(entity))
			Collect(scene, child, saved);
	}

	bool SaveScene(const fs::path& file, Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();
		for (entt::entity entity : registry.view<entt::entity>())
			scene.GetID(entity);  // Every entity needs one from here on

		std::vector<entt::entity> saved;
		for (entt::entity root : scene.GetRoots())
			Collect(scene, root, saved);

		FileContext context;
		context.HasMaterials = true;
		for (entt::entity entity : saved)
			context.Entities[scene.GetID(entity)] = entity;

		json entities = json::array();
		for (entt::entity entity : saved)
		{
			json entry;
			entry["ID"] = scene.GetID(entity).ToText();
			if (const entt::entity parent = scene.GetParent(entity); parent != entt::null)
				entry["Parent"] = scene.GetID(parent).ToText();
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

		json root;
		root["Version"] = s_Version;
		if (const entt::entity camera = scene.GetActiveCamera(); camera != entt::null)
			root["Camera"] = scene.GetID(camera).ToText();
		root["Materials"] = std::move(materials);
		root["Entities"] = std::move(entities);
		if (!WriteJson(file, root)) return false;

		VP_CORE_INFO("Saved {} entities to {}", saved.size(), Paths::ToUtf8(file));
		return true;
	}

	// The ID in an entry of a JSON object. Nothing if it is missing or wrong
	static std::optional<UUID> ReadID(const json& object, const char* key)
	{
		const auto entry = object.find(key);
		return entry != object.end() && entry->is_string() ? UUID::FromText(entry->get<std::string>()) : std::nullopt;
	}

	bool LoadScene(const fs::path& file, Scene& scene)
	{
		// First look at the text. If something is wrong here, the scene stays as it is
		const std::string name = Paths::ToUtf8(file);
		std::ifstream stream(file);
		const json root = json::parse(stream, nullptr, false);  // false: no exception (Chapter 55)
		if (!root.is_object() || !root.contains("Entities") || !root["Entities"].is_array())
		{
			VP_CORE_ERROR("{} is missing or not a scene", name);
			return false;
		}
		const auto version = root.find("Version");
		if (version == root.end() || !version->is_number_integer() || version->get<int>() > s_Version)
		{
			VP_CORE_ERROR("{} has no version, or comes from a newer engine", name);
			return false;
		}

		scene.Clear();
		FileContext context;
		if (const auto materials = root.find("Materials"); materials != root.end() && materials->is_array())
		{
			for (const json& entry : *materials)
			{
				auto material = std::make_shared<Material>();
				if (const auto text = entry.find("name"); text != entry.end() && text->is_string())
					material->Name = text->get<std::string>();
				ReadMaterial(entry, name, *material);
				context.Materials.push_back(std::move(material));
			}
		}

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
			created.push_back(context.Entities[*id] = scene.CreateWithID(*id));
		}

		entt::registry& registry = scene.GetRegistry();
		for (size_t i = 0; i < created.size(); i++)
		{
			const auto components = root["Entities"][i].find("Components");
			if (components != root["Entities"][i].end() && components->is_object())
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
		return true;
	}
}

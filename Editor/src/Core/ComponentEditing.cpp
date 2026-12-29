// Editor/src/Core/ComponentEditing.cpp

#include "ComponentEditing.h"
#include "HierarchyLines.h"
#include "SceneDocument.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Model.h>

#include <algorithm>
#include <set>

namespace Editor
{
	using VizEngine::ComponentType;

	std::string ToWords(const std::string& name)
	{
		const auto isUpper = [&](size_t i) { return i < name.size() && name[i] >= 'A' && name[i] <= 'Z'; };
		const auto isLower = [&](size_t i) { return i < name.size() && name[i] >= 'a' && name[i] <= 'z'; };
		std::string words;
		for (size_t i = 0; i < name.size(); i++)
		{
			// A word begins after a small letter, and with the last capital letter of a group
			if (i > 0 && isUpper(i) && (isLower(i - 1) || (isUpper(i - 1) && isLower(i + 1)))) words += ' ';
			words += name[i];
		}
		return words;
	}

	ComponentList ListComponents(const entt::registry& registry, const Entities& entities)
	{
		ComponentList list;
		for (const ComponentType& type : VizEngine::ComponentRegistry::GetAll())
		{
			if (!type.InInspector) continue;
			const auto count = std::count_if(entities.begin(), entities.end(), [&](entt::entity entity) { return type.Has(registry, entity); });
			const bool hasAll = count == static_cast<std::ptrdiff_t>(entities.size());
			(hasAll ? list.Common : list.Missing).push_back(&type);
			if (count > 0 && !hasAll) list.Partly.push_back(&type);
		}

		std::set<std::string> unknown;
		for (entt::entity entity : entities)
		{
			if (const auto* texts = registry.try_get<VizEngine::UnknownComponents>(entity))
				for (const auto& [name, text] : texts->Texts) unknown.insert(name);
		}
		list.Unknown.assign(unknown.begin(), unknown.end());
		return list;
	}

	void AddComponent(entt::registry& registry, const Entities& entities, const ComponentType& type)
	{
		for (entt::entity entity : entities)
			if (!type.Has(registry, entity)) type.Add(registry, entity);
	}

	std::string CheckRemove(const VizEngine::Scene& scene, const Entities& entities, const ComponentType& type)
	{
		if (!type.Removable) return "Each entity needs it.";
		if (type.Name != "Transform") return "";

		// The tree is made of Transforms (Chapter 53), and a copy needs its tree (Chapter 60)
		for (entt::entity entity : entities)
		{
			if (scene.GetRegistry().any_of<VizEngine::PrefabCopy, VizEngine::PrefabPart>(entity))
				return "\"" + GetName(scene, entity) + "\" belongs to a copy of a prefab, which needs it.";
			if (scene.GetParent(entity) != entt::null || !scene.GetChildren(entity).empty())
				return "\"" + GetName(scene, entity) + "\" has a parent or children, and their places depend on it.";
		}
		return "";
	}

	void RemoveComponent(entt::registry& registry, const Entities& entities, const ComponentType& type)
	{
		for (entt::entity entity : entities)
			if (type.Has(registry, entity)) type.Remove(registry, entity);
	}

	void ResetComponent(entt::registry& registry, const Entities& entities, const ComponentType& type)
	{
		for (const VizEngine::ComponentField& field : type.Fields)
		{
			const FieldPlace place{ &type, &field };
			if (field.Hidden) continue;
			if (const auto value = GetDefault(place)) SetValue(registry, entities, place, *value);
		}
	}

	std::vector<std::string> ListAssets(const VizEngine::FieldValue& value, VizEngine::TextureUse use)
	{
		std::set<std::string> ids;
		// The parts of all glTF files that are loaded
		const auto addParts = [&](const auto& addPartsOf)
		{
			for (const auto& asset : VizEngine::Assets::GetList())
			{
				if (!asset.ID.ends_with(".glb") && !asset.ID.ends_with(".gltf")) continue;
				if (const auto model = VizEngine::Assets::GetModel(asset.ID)) addPartsOf(asset.ID + "#", *model);
			}
		};
		const auto addFiles = [&](const char* ending)
		{
			for (const std::string& file : ListFiles(ending)) ids.insert(file);
		};

		if (std::holds_alternative<std::shared_ptr<VizEngine::Mesh>*>(value))
		{
			ids = { "builtin/cube", "builtin/plane/10/1", "builtin/pyramid", "builtin/sphere/0.5/32" };
			for (const auto& asset : VizEngine::Assets::GetList())
				if (asset.ID.starts_with("builtin/")) ids.insert(asset.ID);  // Also shapes with other sizes
			addParts([&](const std::string& file, const VizEngine::Model& model)
			{
				for (size_t i = 0; i < model.GetMeshCount(); i++) ids.insert(file + model.GetMeshPart(i));
			});
		}
		else if (std::holds_alternative<std::shared_ptr<VizEngine::Material>*>(value))
		{
			addParts([&](const std::string& file, const VizEngine::Model& model)
			{
				for (size_t i = 0; i < model.GetMaterials().size(); i++) ids.insert(file + "material/" + std::to_string(i));
			});
			addFiles(".material");
		}
		else if (std::holds_alternative<std::shared_ptr<VizEngine::Sky>*>(value))
			addFiles(".hdr");
		else if (std::holds_alternative<std::shared_ptr<VizEngine::Texture>*>(value))  // Chapter 70c
		{
			addParts([&](const std::string& file, const VizEngine::Model& model)
			{
				const auto& textures = model.GetTextures(use);
				for (size_t i = 0; i < textures.size(); i++)
					if (textures[i]) ids.insert(file + "texture/" + std::to_string(i));  // The model has loaded it for this use
			});
			for (const char* ending : { ".png", ".jpg", ".jpeg", ".tga", ".bmp" }) addFiles(ending);
		}
		else if (std::holds_alternative<std::shared_ptr<const VizEngine::Prefab>*>(value))  // Chapter 70d
			addFiles(".prefab");
		else if (std::holds_alternative<VizEngine::SceneLink*>(value))
			addFiles(".scene");
		return { ids.begin(), ids.end() };
	}

	// Chapter 72
	static std::string FindValueID(const VizEngine::SceneLink* value) { return value->Path; }
	template <typename Asset> static std::string FindValueID(const std::shared_ptr<Asset>* value) { return *value ? VizEngine::Assets::FindID(*value) : ""; }
	template <typename Value> static std::string FindValueID(const Value*) { return ""; }

	std::string GetAssetID(const VizEngine::FieldValue& value)
	{
		return std::visit([](const auto* pointer) { return FindValueID(pointer); }, value);
	}
}

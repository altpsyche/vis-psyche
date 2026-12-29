// Editor/src/Core/MaterialEditing.cpp

#include "MaterialEditing.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Prefab.h>

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace Editor
{
	using VizEngine::ComponentField;
	using VizEngine::ComponentType;
	using VizEngine::Material;

	static std::shared_ptr<Material>& GetMaterial(entt::registry& registry, entt::entity entity, const ComponentType& owner, const ComponentField& link)
	{
		return *std::get<std::shared_ptr<Material>*>(link.Get(owner.Find(registry, entity)));
	}

	MaterialInfo DescribeMaterials(VizEngine::Scene& scene, const Entities& entities, const ComponentType& owner, const ComponentField& link)
	{
		entt::registry& registry = scene.GetRegistry();
		MaterialInfo info;
		std::set<std::shared_ptr<Material>> materials;
		std::set<std::string> files;
		for (entt::entity entity : entities)
		{
			const std::shared_ptr<Material>& material = GetMaterial(registry, entity, owner, link);
			if (!material)
			{
				info.Fault = "There is no material";
				return info;
			}
			if (materials.empty()) info.Name = material->Name;
			if (!materials.insert(material).second) continue;

			const std::string file = VizEngine::FindMaterialFile(scene, entity, material);
			if (file.empty()) continue;
			files.insert(file);
			if (file.find('#') != std::string::npos)
				info.Fault = "It is in a glTF file, and the engine does not write those";
			else if (VizEngine::Assets::GetBrokenFiles().contains(file))
				info.Fault = "Its file is missing or has an error";
		}
		info.Count = static_cast<int>(materials.size());
		info.Files = { files.begin(), files.end() };

		std::vector<std::pair<const ComponentType*, const ComponentField*>> links;
		for (const ComponentType& type : VizEngine::ComponentRegistry::GetAll())
			for (const ComponentField& field : type.Fields)
				if (field.IsMaterial) links.emplace_back(&type, &field);
		for (entt::entity entity : registry.view<entt::entity>())
		{
			bool isUser = false;
			for (const auto& [type, field] : links)
			{
				if (!type->Has(registry, entity)) continue;
				VizEngine::ForEachValue<std::shared_ptr<Material>>(field->Get(type->Find(registry, entity)),  // Also in a list (Chapter 70d)
					[&](const std::shared_ptr<Material>& material, int) { isUser |= materials.contains(material); });
			}
			if (isUser) info.Users.push_back(entity);
		}
		return info;
	}

	void MakeUnique(entt::registry& registry, const Entities& entities, const ComponentType& owner, const ComponentField& link)
	{
		std::map<std::shared_ptr<Material>, std::shared_ptr<Material>> copies;
		for (entt::entity entity : entities)
		{
			std::shared_ptr<Material>& material = GetMaterial(registry, entity, owner, link);
			std::shared_ptr<Material>& copy = copies[material];
			if (!copy && material) copy = std::make_shared<Material>(*material);
			material = copy;
		}
	}
}

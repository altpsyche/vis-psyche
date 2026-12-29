// Editor/src/Core/MaterialEditing.cpp

#include "MaterialEditing.h"

#include "AssetList.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>

#include <algorithm>
#include <filesystem>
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

	static Entities FindUsers(VizEngine::Scene& scene, const std::set<std::shared_ptr<Material>>& materials)
	{
		entt::registry& registry = scene.GetRegistry();
		Entities users;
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
			if (isUser) users.push_back(entity);
		}
		return users;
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
		info.Users = FindUsers(scene, materials);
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

	// =========================================================================
	// Materials without an entity (Chapter 72g)
	// =========================================================================

	Entities FindMaterialUsers(VizEngine::Scene& scene, const std::vector<std::string>& ids)
	{
		std::set<std::shared_ptr<Material>> materials;
		for (const std::string& id : ids) materials.insert(VizEngine::Assets::GetMaterial(id));
		return FindUsers(scene, materials);
	}

	bool SaveNewMaterial(const std::shared_ptr<Material>& material, const std::string& path)
	{
		if (!VizEngine::Assets::SaveMaterial(material, path)) return false;
		const std::string file = path.substr(path.rfind('/') + 1);
		material->Name = file.substr(0, file.rfind('.'));
		return true;
	}

	bool SaveMaterialAs(VizEngine::Scene& scene, const Entities& entities, const ComponentType& owner, const ComponentField& link, const std::string& path)
	{
		entt::registry& registry = scene.GetRegistry();
		const std::shared_ptr<Material> old = GetMaterial(registry, entities.front(), owner, link);
		if (!old) return false;
		const bool isInScene = VizEngine::FindMaterialFile(scene, entities.front(), old).empty();
		const auto saved = isInScene ? old : std::make_shared<Material>(*old);
		if (!SaveNewMaterial(saved, path)) return false;
		for (entt::entity entity : entities)
		{
			std::shared_ptr<Material>& material = GetMaterial(registry, entity, owner, link);
			if (material == old) material = saved;
		}
		return true;
	}

	const ComponentType& ChosenMaterials::GetOwner() { return *VizEngine::ComponentRegistry::Find("MeshRenderer"); }

	const ComponentField& ChosenMaterials::GetLink()
	{
		const std::vector<ComponentField>& fields = GetOwner().Fields;
		return *std::find_if(fields.begin(), fields.end(), [](const ComponentField& field) { return field.IsMaterial; });
	}

	void ChosenMaterials::Set(const std::vector<std::string>& ids)
	{
		if (ids == m_IDs) return;
		m_IDs = ids;
		m_Scene.Clear();
		m_Entities.clear();
		for (const std::string& id : m_IDs)
		{
			m_Entities.push_back(m_Scene.Create(id));
			m_Scene.GetRegistry().emplace<VizEngine::MeshRenderer>(m_Entities.back()).Surface = VizEngine::Assets::GetMaterial(id);
		}
	}

	void ChosenMaterials::Update()
	{
		std::vector<std::string> ids = m_IDs;
		std::error_code error;
		std::erase_if(ids, [&](const std::string& id) { return !std::filesystem::exists(VizEngine::Paths::Resolve(GetFile(id)), error); });
		Set(ids);
		for (size_t i = 0; i < m_IDs.size(); i++)
			m_Scene.GetRegistry().get<VizEngine::MeshRenderer>(m_Entities[i]).Surface = VizEngine::Assets::GetMaterial(m_IDs[i]);
	}

	void ChosenMaterials::Rename(const NewNames& names)
	{
		std::vector<std::string> ids = m_IDs;
		for (std::string& id : ids) id = GetNewName(id, names);
		Set(ids);
	}
}

// Editor/src/Core/HierarchyLines.cpp

#include "HierarchyLines.h"

#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>

#include <algorithm>
#include <cctype>
#include <sstream>

namespace Editor
{
	using VizEngine::ComponentRegistry;
	using VizEngine::ComponentType;
	using VizEngine::Scene;

	// Name and Transform are in nearly all entities, so they say nothing
	static bool IsSpecial(const ComponentType& type)
	{
		return type.InInspector && type.Saved && type.Name != "Name" && type.Name != "Transform";
	}

	static const ComponentType* FindSpecial(const entt::registry& registry, entt::entity entity)
	{
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (IsSpecial(type) && type.Has(registry, entity)) return &type;
		}
		return nullptr;
	}

	EntityKind GetKind(const Scene& scene, entt::entity entity)
	{
		const entt::registry& registry = scene.GetRegistry();
		if (registry.all_of<VizEngine::PrefabCopy>(entity)) return EntityKind::Prefab;
		if (registry.all_of<VizEngine::CameraLens>(entity)) return EntityKind::Camera;
		if (registry.all_of<VizEngine::DirectionalLight>(entity)) return EntityKind::Sun;
		if (registry.all_of<VizEngine::PointLight>(entity)) return EntityKind::Light;
		if (registry.all_of<VizEngine::Environment>(entity)) return EntityKind::Sky;
		if (registry.all_of<VizEngine::MeshRenderer>(entity)) return EntityKind::Mesh;
		return FindSpecial(registry, entity) ? EntityKind::Other : EntityKind::Empty;
	}

	std::string GetKindName(const Scene& scene, entt::entity entity)
	{
		switch (GetKind(scene, entity))
		{
			case EntityKind::Prefab: return "Prefab";
			case EntityKind::Camera: return entity == scene.GetActiveCamera() ? "Active Camera" : "Camera";
			case EntityKind::Sun: return "Sun";
			case EntityKind::Light: return "Light";
			case EntityKind::Sky: return "Sky";
			case EntityKind::Mesh: return "Mesh";
			case EntityKind::Other: return FindSpecial(scene.GetRegistry(), entity)->Name;
			case EntityKind::Empty: break;
		}
		return "Empty";
	}

	const char* FindGameIcon(const Scene& scene, entt::entity entity)
	{
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (!type.Icon.empty() && type.Has(scene.GetRegistry(), entity)) return type.Icon.c_str();
		}
		return nullptr;
	}

	std::string GetName(const Scene& scene, entt::entity entity)
	{
		const auto* name = scene.GetRegistry().try_get<VizEngine::Name>(entity);
		return name && !name->Value.empty() ? name->Value : "(no name)";
	}

	int CountBelow(const Scene& scene, entt::entity entity)
	{
		int count = 0;
		for (entt::entity child : scene.GetChildren(entity))
			count += 1 + CountBelow(scene, child);
		return count;
	}

	// Only the letters A to Z. Other alphabets have to be written as they are
	static std::string ToLower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return text;
	}

	// =========================================================================
	// The List
	// =========================================================================

	namespace
	{
		// What all calls for one list have in common
		struct Lister
		{
			Scene& TheScene;
			const LineOptions& Options;
			const std::set<VizEngine::UUID>& Open;
			std::vector<std::string> Words;
			std::vector<HierarchyLine> Lines;

			// Without what the options hide. What is below a hidden part of a copy moves up to its place,
			// because it belongs to the scene
			void AddListed(const std::vector<entt::entity>& entities, std::vector<entt::entity>& listed) const
			{
				const entt::registry& registry = TheScene.GetRegistry();
				for (entt::entity entity : entities)
				{
					if (!Options.ShowDisabled && registry.all_of<VizEngine::Disabled>(entity)) continue;
					if (!Options.ShowTransient && registry.all_of<VizEngine::Transient>(entity)) continue;
					if (!Options.ShowParts && registry.all_of<VizEngine::PrefabPart>(entity))
						AddListed(TheScene.GetChildren(entity), listed);
					else
						listed.push_back(entity);
				}
			}

			std::vector<entt::entity> GetListed(const std::vector<entt::entity>& entities) const
			{
				std::vector<entt::entity> listed;
				AddListed(entities, listed);
				if (Options.Order == static_cast<int>(LineOrder::Scene)) return listed;

				// Each key only once, and equal ones stay in the order of the scene
				std::vector<std::pair<std::string, entt::entity>> sorted;
				for (entt::entity entity : listed)
				{
					std::string key = ToLower(GetName(TheScene, entity));
					if (Options.Order == static_cast<int>(LineOrder::Kind))
						key = GetKindName(TheScene, entity) + '\n' + key;
					sorted.push_back({ std::move(key), entity });
				}
				std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
				for (size_t i = 0; i < sorted.size(); i++)
					listed[i] = sorted[i].second;
				return listed;
			}

			bool IsMatch(entt::entity entity) const
			{
				if (Words.empty()) return true;
				std::string text = GetName(TheScene, entity) + '\n' + GetKindName(TheScene, entity);
				for (const ComponentType& type : ComponentRegistry::GetAll())
				{
					if (IsSpecial(type) && type.Has(TheScene.GetRegistry(), entity))
						text += '\n' + type.Name;
				}
				text = ToLower(text);
				return std::all_of(Words.begin(), Words.end(), [&](const std::string& word) { return text.find(word) != std::string::npos; });
			}

			void Add(const std::vector<entt::entity>& entities, int depth)
			{
				for (entt::entity entity : entities)
				{
					const std::vector<entt::entity> children = GetListed(TheScene.GetChildren(entity));
					const VizEngine::UUID id = TheScene.GetID(entity);
					const size_t index = Lines.size();
					const bool isMatch = IsMatch(entity);
					Lines.push_back({ entity, id, depth, !children.empty(), Open.contains(id), isMatch });
					if (Words.empty())
					{
						if (Lines[index].IsOpen)
							Add(children, depth + 1);
						continue;
					}

					// The search decides afterwards: this line is only needed if there is something in it or below
					Add(children, depth + 1);
					Lines[index].HasChildren = Lines[index].IsOpen = Lines.size() > index + 1;
					if (!isMatch && !Lines[index].HasChildren)
						Lines.pop_back();
				}
			}
		};
	}

	std::vector<HierarchyLine> ListLines(Scene& scene, const LineOptions& options, const std::set<VizEngine::UUID>& open, const std::string& search)
	{
		Lister lister{ scene, options, open, {}, {} };
		std::istringstream stream(ToLower(search));
		for (std::string word; stream >> word;)
			lister.Words.push_back(word);
		lister.Add(lister.GetListed(scene.GetRoots()), 0);
		return std::move(lister.Lines);
	}

	void OpenTo(Scene& scene, entt::entity entity, std::set<VizEngine::UUID>& open)
	{
		if (!scene.GetRegistry().valid(entity)) return;
		for (entt::entity parent = scene.GetParent(entity); parent != entt::null; parent = scene.GetParent(parent))
			open.insert(scene.GetID(parent));
	}

	void OpenBranch(Scene& scene, entt::entity entity, std::set<VizEngine::UUID>& open, bool isOpen)
	{
		if (isOpen)
			open.insert(scene.GetID(entity));
		else
			open.erase(scene.GetID(entity));
		for (entt::entity child : scene.GetChildren(entity))
			OpenBranch(scene, child, open, isOpen);
	}
}

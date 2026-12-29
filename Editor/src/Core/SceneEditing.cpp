// Editor/src/Core/SceneEditing.cpp

#include "SceneEditing.h"
#include "AssetList.h"
#include "HierarchyLines.h"
#include "SceneDocument.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/ComponentRegistry.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>

#include <algorithm>
#include <cctype>
#include <iterator>
#include <map>
#include <set>
#include <utility>

namespace Editor
{
	using VizEngine::Scene;

	std::string CheckMove(const Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before)
	{
		const entt::registry& registry = scene.GetRegistry();
		if (parent != entt::null && !registry.all_of<VizEngine::Transform>(parent))
			return "\"" + GetName(scene, parent) + "\" has no Transform, so nothing can be below it.";

		// Otherwise something would disappear with the next saving
		for (entt::entity above = parent; above != entt::null; above = scene.GetParent(above))
		{
			if (registry.all_of<VizEngine::Transient>(above))
				return "\"" + GetName(scene, above) + "\" is made by code and not saved, and neither is anything below it.";
		}
		if (before != entt::null && registry.all_of<VizEngine::PrefabPart>(before))
			return "The parts of a prefab always come first.";

		for (entt::entity entity : entities)
		{
			if (registry.all_of<VizEngine::PrefabPart>(entity))
				return "\"" + GetName(scene, entity) + "\" belongs to a prefab, so it stays below its parent. You can switch it off or delete it.";
			if (parent == entity || (parent != entt::null && scene.IsBelow(parent, entity)))
				return "\"" + GetName(scene, entity) + "\" cannot be below itself.";
			if (parent != entt::null && !registry.all_of<VizEngine::Transform>(entity))
				return "\"" + GetName(scene, entity) + "\" has no Transform, so it cannot be below something.";
		}
		return "";
	}

	std::string MoveEntities(Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before, bool keepWorld)
	{
		const std::string fault = CheckMove(scene, entities, parent, before);
		if (!fault.empty()) return fault;

		// The next one can be on its way too. Then it is the first one after it that stays
		const std::vector<entt::entity> siblings = parent != entt::null ? scene.GetChildren(parent) : scene.GetRoots();
		auto next = std::find(siblings.begin(), siblings.end(), before);
		while (next != siblings.end() && std::find(entities.begin(), entities.end(), *next) != entities.end())
			++next;
		before = next != siblings.end() ? *next : entt::null;

		for (entt::entity entity : entities)
			scene.Place(entity, parent, before, keepWorld);
		return "";
	}

	// =========================================================================
	// Places and names (Chapter 69b)
	// =========================================================================

	static std::vector<entt::entity> GetSiblings(const Scene& scene, entt::entity parent)
	{
		return parent != entt::null ? scene.GetChildren(parent) : scene.GetRoots();
	}

	entt::entity GetNextSibling(const Scene& scene, entt::entity entity)
	{
		const std::vector<entt::entity> siblings = GetSiblings(scene, scene.GetParent(entity));
		const auto place = std::find(siblings.begin(), siblings.end(), entity);
		return place != siblings.end() && place + 1 != siblings.end() ? *(place + 1) : entt::null;
	}

	entt::entity GetPlaceAfter(const Scene& scene, entt::entity entity)
	{
		entt::entity next = GetNextSibling(scene, entity);
		while (next != entt::null && scene.GetRegistry().all_of<VizEngine::PrefabPart>(next))
			next = GetNextSibling(scene, next);
		return next;
	}

	std::string GetFreeName(const Scene& scene, const std::string& name, entt::entity parent)
	{
		std::set<std::string> names;
		for (entt::entity sibling : GetSiblings(scene, parent))
			names.insert(GetName(scene, sibling));
		if (!names.contains(name)) return name;

		// "Light 1" goes on with "Light 2", and "Duck" too
		const size_t space = name.rfind(' ');
		const std::string end = space != std::string::npos ? name.substr(space + 1) : "";
		const bool hasNumber = space > 0 && !end.empty() && end.size() < 7
			&& std::all_of(end.begin(), end.end(), [](unsigned char c) { return std::isdigit(c); });
		const std::string base = hasNumber ? name.substr(0, space) : name;
		int number = hasNumber ? std::stoi(end) : 1;
		std::string free;
		do free = base + " " + std::to_string(++number);
		while (names.contains(free));
		return free;
	}

	static void GiveFreeName(Scene& scene, entt::entity entity, entt::entity parent, const EditingOptions& options)
	{
		auto* name = scene.GetRegistry().try_get<VizEngine::Name>(entity);
		if (!options.NumberCopies || !name) return;

		// It must not see itself
		const std::string old = std::exchange(name->Value, "");
		name->Value = GetFreeName(scene, old, parent);
	}

	// =========================================================================
	// New entities (Chapter 69b)
	// =========================================================================

	glm::vec3 GetNewPlace(const CameraPlace& camera, const EditingOptions& options)
	{
		if (!options.CreateInView) return glm::vec3(0.0f);

		EditorCamera view;
		view.Place = camera;
		const glm::vec3 place = camera.Position + view.GetCamera(1.0f).GetForward() * options.Distance;
		return options.Step > 0.0f ? glm::round(place / options.Step) * options.Step : place;
	}

	// The new entity is a root. Give it its name and its parent
	static EditResult Finish(Scene& scene, entt::entity entity, entt::entity parent, const glm::vec3& place, const EditingOptions& options)
	{
		auto* transform = scene.GetRegistry().try_get<VizEngine::Transform>(entity);
		if (!transform)
			parent = entt::null;
		else if (parent == entt::null)
			transform->Position = place;
		GiveFreeName(scene, entity, parent, options);
		if (parent != entt::null)
			scene.SetParent(entity, parent, false);
		return { "", { entity } };
	}

	EditResult CreateEntity(Scene& scene, NewEntity kind, entt::entity parent, const glm::vec3& place, const EditingOptions& options)
	{
		if (const std::string fault = CheckMove(scene, {}, parent, entt::null); !fault.empty()) return { fault, {} };

		static const char* const names[] = { "Empty", "Cube", "Sphere", "Plane", "Light", "Sun", "Camera", "Sky" };
		entt::registry& registry = scene.GetRegistry();
		const entt::entity entity = scene.Create(names[static_cast<int>(kind)]);
		if (kind != NewEntity::Sun && kind != NewEntity::Sky)
			registry.emplace<VizEngine::Transform>(entity);

		const auto addMesh = [&](const char* id) { registry.emplace<VizEngine::MeshRenderer>(entity, VizEngine::Assets::GetMesh(id)); };
		switch (kind)
		{
			case NewEntity::Empty: break;
			case NewEntity::Cube: addMesh("builtin/cube"); break;
			case NewEntity::Sphere: addMesh("builtin/sphere/0.5/32"); break;
			case NewEntity::Plane: addMesh("builtin/plane/10/1"); break;
			case NewEntity::Light: registry.emplace<VizEngine::PointLight>(entity); break;
			case NewEntity::Sun: AddSun(registry, entity); break;
			case NewEntity::Sky: AddSky(registry, entity); break;
			case NewEntity::Camera:
				registry.emplace<VizEngine::CameraLens>(entity);
				if (scene.GetActiveCamera() == entt::null)
					scene.SetActiveCamera(entity);
				break;
		}
		return Finish(scene, entity, parent, place, options);
	}

	EditResult CreateFromPrefab(Scene& scene, const std::string& path, entt::entity parent, const glm::vec3& place, const EditingOptions& options)
	{
		if (const std::string fault = CheckMove(scene, {}, parent, entt::null); !fault.empty()) return { fault, {} };

		const entt::entity copy = VizEngine::AddPrefab(scene, path);
		if (copy == entt::null) return { path + " cannot be loaded. The console says why.", {} };
		return Finish(scene, copy, parent, place, options);
	}

	// Chapter 72
	bool CanCreateFrom(const std::string& id)
	{
		const AssetKind kind = GetAssetKind(id);
		return kind == AssetKind::Model || kind == AssetKind::Prefab || kind == AssetKind::Mesh;
	}

	EditResult CreateFromAsset(Scene& scene, const std::string& id, entt::entity parent, const glm::vec3& place, const EditingOptions& options)
	{
		if (GetAssetKind(id) == AssetKind::Prefab) return CreateFromPrefab(scene, id, parent, place, options);
		if (const std::string fault = CheckMove(scene, {}, parent, entt::null); !fault.empty()) return { fault, {} };

		const std::string file = GetFile(id);
		std::string name = file.substr(file.rfind('/') + 1);
		name = name.substr(0, name.rfind('.'));
		if (id.starts_with("builtin/"))
			return Finish(scene, scene.Add(VizEngine::Assets::GetMesh(id), "Mesh"), parent, place, options);
		const auto model = VizEngine::Assets::GetModel(file);
		if (!model) return { file + " cannot be loaded. The console says why.", {} };
		if (file == id)
			return Finish(scene, scene.Add(*model, name), parent, place, options);

		for (size_t i = 0; i < model->GetMeshCount(); i++)
		{
			if (id != file + "#" + model->GetMeshPart(i)) continue;
			const entt::entity entity = scene.Add(model->GetMeshes()[i], name);
			scene.GetRegistry().get<VizEngine::MeshRenderer>(entity).Surface = model->GetMaterialForMesh(i);
			return Finish(scene, entity, parent, place, options);
		}
		return { "There is no mesh " + id + ".", {} };
	}

	EditResult GroupEntities(Scene& scene, const std::vector<entt::entity>& entities, const EditingOptions& options)
	{
		entt::registry& registry = scene.GetRegistry();
		if (entities.empty()) return {};

		// Below the parent that all of them have, if there is one
		entt::entity parent = scene.GetParent(entities.front());
		glm::vec3 middle(0.0f);
		for (entt::entity entity : entities)
		{
			if (!registry.all_of<VizEngine::Transform>(entity)) return { "\"" + GetName(scene, entity) + "\" has no Transform, so it cannot be below something.", {} };
			if (scene.GetParent(entity) != parent)
				parent = entt::null;
			middle += glm::vec3(scene.ComputeWorldMatrix(entity)[3]) / static_cast<float>(entities.size());
		}
		if (const std::string fault = CheckMove(scene, entities, parent, entt::null); !fault.empty()) return { fault, {} };

		const entt::entity group = scene.Create("Group");
		registry.emplace<VizEngine::Transform>(group).Position = middle;
		GiveFreeName(scene, group, parent, options);
		scene.Place(group, parent, scene.GetParent(entities.front()) == parent ? entities.front() : entt::null);
		return { MoveEntities(scene, entities, group, entt::null, true), { group } };
	}

	// =========================================================================
	// Copies (Chapter 69b)
	// =========================================================================

	// Also below it, because no text can bring such a copy back (Chapter 69d)
	static entt::entity FindMissingCopy(const Scene& scene, entt::entity entity)
	{
		if (VizEngine::IsPrefabMissing(scene, entity)) return entity;
		for (entt::entity child : scene.GetChildren(entity))
			if (const entt::entity missing = FindMissingCopy(scene, child); missing != entt::null) return missing;
		return entt::null;
	}

	std::string CheckCopy(const Scene& scene, const std::vector<entt::entity>& entities)
	{
		for (entt::entity entity : entities)
		{
			for (entt::entity above = entity; above != entt::null; above = scene.GetParent(above))
			{
				if (scene.GetRegistry().all_of<VizEngine::Transient>(above))
					return "\"" + GetName(scene, entity) + "\" is made by code, so it is in no file and in no text.";
			}
			if (const entt::entity missing = FindMissingCopy(scene, entity); missing != entt::null)
				return "The prefab of \"" + GetName(scene, missing) + "\" is missing.";
		}
		return "";
	}

	EditResult PasteEntities(Scene& scene, const std::string& text, entt::entity parent, entt::entity before, bool keepWorld, const EditingOptions& options)
	{
		if (const std::string fault = CheckMove(scene, {}, parent, before); !fault.empty()) return { fault, {} };

		EditResult result;
		result.Entities = VizEngine::ReadBranches(text, "The clipboard", scene);
		if (result.Entities.empty()) return { "The clipboard contains no entities that fit into this project. The console says why.", {} };

		// They are at the old parent now, if this scene has it. From there, they move like entities that somebody drags
		result.Fault = CheckMove(scene, result.Entities, parent, before);
		if (!result.Fault.empty())
		{
			for (entt::entity entity : result.Entities)
				scene.Remove(entity);
			return { result.Fault, {} };
		}
		for (entt::entity entity : result.Entities)
		{
			GiveFreeName(scene, entity, parent, options);
			scene.Place(entity, parent, before, keepWorld);
		}
		return result;
	}

	EditResult DuplicateEntities(Scene& scene, const std::vector<entt::entity>& entities, const EditingOptions& options)
	{
		if (entities.empty()) return {};
		if (const std::string fault = CheckCopy(scene, entities); !fault.empty()) return { fault, {} };

		// Each copy stays with the parent of its original, after the last selected entity there
		std::map<entt::entity, entt::entity> before;
		for (entt::entity entity : entities)
			before[scene.GetParent(entity)] = GetPlaceAfter(scene, entity);

		// Not Scene::Duplicate(), which knows only one branch. References between two of them would stay with the originals
		EditResult result;
		result.Entities = VizEngine::ReadBranches(VizEngine::WriteBranches(scene, entities), "The copy", scene);
		for (entt::entity copy : result.Entities)
		{
			const entt::entity parent = scene.GetParent(copy);
			GiveFreeName(scene, copy, parent, options);
			scene.Place(copy, parent, before[parent]);
		}
		return result;
	}

	// =========================================================================
	// Changing and deleting (Chapter 69b)
	// =========================================================================

	std::string RenameEntity(Scene& scene, entt::entity entity, const std::string& name)
	{
		if (name.find_first_not_of(' ') == std::string::npos) return "An entity needs a name.";
		scene.GetRegistry().emplace_or_replace<VizEngine::Name>(entity, name);
		return "";
	}

	Loss CountLoss(Scene& scene, const std::vector<entt::entity>& entities)
	{
		entt::registry& registry = scene.GetRegistry();
		Loss loss;
		std::set<entt::entity> gone;
		std::set<std::string> ids;
		const auto visit = [&](const auto& self, entt::entity entity) -> void
		{
			gone.insert(entity);
			ids.insert(scene.GetID(entity).ToText());
			for (entt::entity child : scene.GetChildren(entity))
				self(self, child);
		};
		for (entt::entity entity : entities)
			visit(visit, entity);
		loss.Entities = static_cast<int>(gone.size());
		loss.HasActiveCamera = gone.contains(scene.GetActiveCamera());

		for (entt::entity entity : registry.view<entt::entity>())
		{
			if (gone.contains(entity)) continue;
			for (const VizEngine::ComponentType& type : VizEngine::ComponentRegistry::GetAll())
			{
				void* component = type.Find(registry, entity);
				if (!component) continue;
				for (const VizEngine::ComponentField& field : type.Fields)
				{
					VizEngine::ForEachValue<entt::entity>(field.Get(component), [&](entt::entity target, int) { loss.References += gone.contains(target); });
				}
			}

			// Components that nobody has registered are only texts. An ID in quotes is a reference there too
			const auto* unknown = registry.try_get<VizEngine::UnknownComponents>(entity);
			if (!unknown) continue;
			for (const auto& [name, text] : unknown->Texts)
			{
				for (size_t quote = text.find('"'); quote != std::string::npos; quote = text.find('"', quote + 1))
					loss.References += ids.contains(text.substr(quote + 1, 36));
			}
		}
		return loss;
	}

	entt::entity DeleteEntities(Scene& scene, const std::vector<entt::entity>& entities)
	{
		if (entities.empty()) return entt::null;

		// The nearest one that stays, first downwards, then upwards
		const entt::entity parent = scene.GetParent(entities.back());
		const std::vector<entt::entity> siblings = GetSiblings(scene, parent);
		const auto stays = [&](entt::entity entity) { return std::find(entities.begin(), entities.end(), entity) == entities.end(); };
		const auto last = std::find(siblings.begin(), siblings.end(), entities.back());
		entt::entity next = parent;
		if (const auto after = std::find_if(last, siblings.end(), stays); after != siblings.end())
			next = *after;
		else if (const auto above = std::find_if(std::make_reverse_iterator(last), siblings.rend(), stays); above != siblings.rend())
			next = *above;

		for (entt::entity entity : entities)
			scene.Remove(entity);
		return scene.GetRegistry().valid(next) ? next : entt::null;
	}
}

#include "SceneChanges.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Components.h"
#include "JsonFiles.h"
#include "MaterialFile.h"
#include "Scene.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

namespace VizEngine
{
	static std::string GetStem(const std::string& path)
	{
		const std::string name = path.substr(path.rfind('/') + 1);
		return name.substr(0, name.rfind('.'));
	}

	// ----- Materials -----

	// "baseColor" in the file is the field BaseColor
	static std::string FindFieldName(const std::string& key)
	{
		const auto isSame = [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); };
		for (const ComponentField& field : GetMaterialType().Fields)
			if (std::equal(key.begin(), key.end(), field.Name.begin(), field.Name.end(), isSame)) return field.Name;
		std::string name = key;
		name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
		return name;
	}

	static void CompareMaterial(const json& before, const json& after, const std::string& name, std::vector<SceneChange>& changes)
	{
		std::set<std::string> keys;
		for (const json* material : { &before, &after })
			for (const auto& [key, value] : material->items()) keys.insert(key);
		for (const std::string& key : keys)
		{
			if (before.value(key, json()) == after.value(key, json())) continue;
			const std::string value = "Material." + FindFieldName(key);

			// Many entities can share it
			if (std::none_of(changes.begin(), changes.end(), [&](const auto& each) { return each.Name == name && each.Value == value; }))
				changes.push_back({ ChangeKind::Value, {}, name, value });
		}
	}

	std::vector<SceneChange> CompareMaterials(const std::string& before, const std::string& after)
	{
		std::vector<SceneChange> changes;
		const json old = json::parse(before, nullptr, false), now = json::parse(after, nullptr, false);
		if (!old.is_object() || !now.is_object()) return changes;
		for (const auto& [path, list] : now.items())
		{
			const json& known = old.contains(path) ? old[path] : list;
			for (size_t i = 0; i < list.size() && i < known.size(); i++)
			{
				std::string name = GetStem(path);
				if (path.ends_with(".prefab"))
				{
					const auto& materials = Assets::GetPrefab(path)->Materials;
					if (i < materials.size() && !materials[i]->Name.empty()) name = materials[i]->Name;
				}
				CompareMaterial(known[i], list[i], name, changes);
			}
		}
		return changes;
	}

	// ----- One entity -----

	// Everything that an entry says, by its name: "PointLight" for a whole component, "PointLight.Range" for a value,
	// and "-PointLight" for a component of the prefab that the copy does not have
	static std::map<std::string, json> ListValues(const json& entry, bool isCopy, const json& materials)
	{
		std::map<std::string, json> values;
		for (const char* group : { "Components", "Added" })
		{
			for (const auto& [name, object] : FindObject(entry, group).items())
			{
				if (!isCopy || group == std::string("Added")) values[name] = object.is_object() ? json() : object;
				if (!object.is_object()) continue;
				const ComponentType* type = ComponentRegistry::Find(name);
				for (const auto& [key, value] : object.items())
				{
					// The number of a material changes when another one comes or goes. What counts is what it stands for
					const bool isMaterial = type && value.is_number_unsigned() && std::any_of(type->Fields.begin(), type->Fields.end(),
						[&](const ComponentField& field) { return field.IsMaterial && field.Name == key; });
					values[name + "." + key] = isMaterial && value.get<size_t>() < materials.size() ? materials[value.get<size_t>()] : value;
				}
			}
		}
		for (const json& name : entry.value("Removed", json::array()))
			values["-" + name.get<std::string>()] = json();
		return values;
	}

	static void CompareValues(const std::map<std::string, json>& before, const std::map<std::string, json>& after,
		const UUID& id, const std::string& name, std::vector<SceneChange>& changes)
	{
		std::set<std::string> whole;  // Components that come or go. Their values are no changes of their own
		const auto findWhole = [&](const auto& from, const auto& other, ChangeKind kind, ChangeKind opposite)
		{
			for (const auto& [value, content] : from)
			{
				if (value.find('.') != std::string::npos || other.contains(value)) continue;
				const bool isGone = value[0] == '-';
				const std::string component = isGone ? value.substr(1) : value;
				if (whole.insert(component).second) changes.push_back({ isGone ? opposite : kind, id, name, component });
			}
		};
		findWhole(after, before, ChangeKind::NewComponent, ChangeKind::LostComponent);
		findWhole(before, after, ChangeKind::LostComponent, ChangeKind::NewComponent);

		std::set<std::string> values;
		for (const auto* list : { &before, &after })
			for (const auto& [value, content] : *list) values.insert(value);
		for (const std::string& value : values)
		{
			if (whole.contains(value.substr(0, value.find('.'))) || value[0] == '-') continue;
			const auto old = before.find(value), now = after.find(value);
			if (old != before.end() && now != after.end())
			{
				if (old->second == now->second) continue;
				if (old->second.is_object() && now->second.is_object() && old->second.value("name", "") == now->second.value("name", ""))
				{
					CompareMaterial(old->second, now->second, now->second.value("name", ""), changes);
					continue;
				}
			}
			changes.push_back({ ChangeKind::Value, id, name, value });
		}
	}

	// ----- The whole scene -----

	static std::map<std::string, const json*> ListEntries(const json& root)
	{
		std::map<std::string, const json*> entries;
		for (const json& entry : root["Entities"]) entries[entry.value("ID", "")] = &entry;
		return entries;
	}

	// Those that are only in the first list, and whose parent is not
	static void FindNew(const std::map<std::string, const json*>& entries, const std::map<std::string, const json*>& others,
		ChangeKind kind, std::vector<SceneChange>& changes)
	{
		for (const auto& [id, entry] : entries)
		{
			const std::string parent = entry->value("Parent", "");
			if (others.contains(id) || (entries.contains(parent) && !others.contains(parent))) continue;
			const std::string name = FindObject(FindObject(*entry, "Components"), "Name").value("Value", GetStem(entry->value("Prefab", "")));
			changes.push_back({ kind, UUID::FromText(id).value_or(UUID()), name });
		}
	}

	// The first one that is at another place in the list. One is enough for a name
	static void FindMoved(const json& before, const json& after, const Scene& scene, std::vector<SceneChange>& changes)
	{
		const json& old = before["Entities"];
		const json& now = after["Entities"];
		if (old.size() != now.size()) return;
		for (size_t i = 0; i < now.size(); i++)
		{
			const std::string id = now[i].value("ID", "");
			if (old[i].value("ID", "") == id) continue;
			// If this was the next one with the same parent, the one before it has gone down
			size_t next = i + 1;
			while (next < old.size() && old[next].value("Parent", "") != old[i].value("Parent", "")) next++;
			const bool isDown = next < old.size() && old[next].value("ID", "") == id;
			const UUID moved = UUID::FromText(isDown ? old[i].value("ID", "") : id).value_or(UUID());
			const auto* name = scene.GetRegistry().try_get<Name>(scene.Find(moved));
			changes.push_back({ ChangeKind::Moved, moved, name ? name->Value : "" });
			return;
		}
	}

	static void CompareParts(const json& before, const json& after, const UUID& copy, const Prefab& prefab, const json& oldMaterials,
		const json& materials, const Scene& scene, std::vector<SceneChange>& changes)
	{
		const json& old = FindObject(before, "Parts");
		const json& now = FindObject(after, "Parts");
		const auto isGone = [](const json& parts, const UUID& id) { const auto part = parts.find(id.ToText()); return part != parts.end() && part->is_null(); };

		std::set<std::string> ids;
		for (const json* parts : { &old, &now })
			for (const auto& [id, own] : parts->items()) ids.insert(id);
		for (const std::string& text : ids)
		{
			const UUID inFile = UUID::FromText(text).value_or(UUID());
			const UUID id = UUID::Combine(copy, inFile);
			const auto part = prefab.Parts.find(inFile);
			const auto* own = scene.GetRegistry().try_get<Name>(scene.Find(id));
			const std::string name = own ? own->Value : part != prefab.Parts.end() ? FindObject(part->second, "Name").value("Value", "") : "";
			const bool wasGone = isGone(old, inFile);
			if (wasGone != isGone(now, inFile))
			{
				const auto parent = prefab.Parents.find(inFile);
				const json& gone = wasGone ? old : now;
				const json& other = wasGone ? now : old;
				if (parent == prefab.Parents.end() || !isGone(gone, parent->second) || isGone(other, parent->second))
					changes.push_back({ wasGone ? ChangeKind::Added : ChangeKind::Removed, id, name });
			}
			else
				CompareValues(ListValues(FindObject(old, text.c_str()), true, oldMaterials), ListValues(FindObject(now, text.c_str()), true, materials),
					id, name, changes);
		}
	}

	std::vector<SceneChange> CompareScenes(const std::string& before, const std::string& after, const Scene& scene)
	{
		std::vector<SceneChange> changes;
		const json old = json::parse(before, nullptr, false), now = json::parse(after, nullptr, false);
		for (const json* root : { &old, &now })
			if (!root->is_object() || !root->contains("Entities")) return changes;

		const auto oldEntries = ListEntries(old), entries = ListEntries(now);
		const json oldMaterials = old.value("Materials", json::array()), materials = now.value("Materials", json::array());
		FindNew(entries, oldEntries, ChangeKind::Added, changes);
		FindNew(oldEntries, entries, ChangeKind::Removed, changes);

		for (const auto& [text, entry] : entries)
		{
			const auto known = oldEntries.find(text);
			if (known == oldEntries.end() || (*known->second == *entry && oldMaterials == materials)) continue;
			const UUID id = UUID::FromText(text).value_or(UUID());
			const auto* own = scene.GetRegistry().try_get<Name>(scene.Find(id));
			const std::string name = own ? own->Value : "";
			const std::string oldPath = known->second->value("Prefab", ""), path = entry->value("Prefab", "");
			if (known->second->value("Parent", "") != entry->value("Parent", ""))
				changes.push_back({ ChangeKind::Moved, id, name });
			if (oldPath != path)
			{
				// Its values are at other places of the text now, but they are the same
				changes.push_back({ path.empty() ? ChangeKind::Unpacked : ChangeKind::Value, id, name, "Prefab" });
				continue;
			}
			CompareValues(ListValues(*known->second, !path.empty(), oldMaterials), ListValues(*entry, !path.empty(), materials), id, name, changes);
			if (!path.empty())
				CompareParts(*known->second, *entry, id, *Assets::GetPrefab(path), oldMaterials, materials, scene, changes);
		}
		if (changes.empty())
			FindMoved(old, now, scene, changes);
		if (old.value("Camera", "") != now.value("Camera", "") && changes.empty())
			changes.push_back({ ChangeKind::Value, {}, "", "Camera" });
		return changes;
	}
}

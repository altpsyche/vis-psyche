#include "ComponentFile.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Components.h"
#include "Files.h"
#include "JsonFiles.h"
#include "Paths.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <set>

namespace VizEngine
{
	// One function for each type in FieldValue. std::visit() calls the right one,
	// and the program does not compile if one is missing
	struct FieldWriter
	{
		const ComponentField& Field;
		json& Object;
		const entt::registry& Registry;
		FileContext& Context;

		void operator()(const float* value) const { Object[Field.Name] = *value; }
		void operator()(const int* value) const
		{
			// A name says more than a number, and stays right when the list gets a new order (Chapter 58b)
			if (*value >= 0 && *value < static_cast<int>(Field.Choices.size()))
				Object[Field.Name] = Field.Choices[*value];
			else
				Object[Field.Name] = *value;
		}

		void operator()(const bool* value) const { Object[Field.Name] = *value; }
		void operator()(const std::string* value) const { Object[Field.Name] = *value; }
		void operator()(const MessageName* value) const { Object[Field.Name] = value->Value; }  // Chapter 66b
		void operator()(const SceneLink* value) const { Object[Field.Name] = value->Path; }     // Chapter 70d

		void operator()(const glm::vec3* value) const
		{
			const glm::vec3 numbers = Field.Degrees ? glm::degrees(*value) : *value;
			Object[Field.Name] = { numbers.x, numbers.y, numbers.z };
		}

		// Chapter 70c
		void operator()(const glm::vec4* value) const { Object[Field.Name] = { value->r, value->g, value->b, value->a }; }
		void operator()(const Material::AlphaMode* value) const { Object[Field.Name] = Field.Choices[static_cast<int>(*value)]; }

		// The ID of the other entity (Chapter 59). No entry if there is none, or if it was deleted
		void operator()(const entt::entity* value) const
		{
			if (!Registry.valid(*value)) return;

			const auto id = Context.IDs.find(*value);
			if (id != Context.IDs.end())
				Object[Field.Name] = id->second.ToText();
			else if (!Context.IsQuiet)
				VP_CORE_WARN("\"{}\" points to an entity that is not saved", Field.Name);
		}

		// Each element as if it were a field of its own (Chapter 70d)
		template <typename Element>
		void operator()(const std::vector<Element>* list) const
		{
			json all = json::array();
			for (const Element& element : *list)
			{
				json object = json::object();
				FieldWriter{ Field, object, Registry, Context }(&element);
				all.push_back(object.value(Field.Name, json()));  // null keeps the place of an empty element
			}
			Object[Field.Name] = std::move(all);
		}

		template <typename Asset>  // Mesh, Material, Sky, Texture or Prefab
		void operator()(const std::shared_ptr<Asset>* value) const
		{
			if (!*value) return;

			const std::string id = Assets::FindID(*value);
			if (!id.empty())
			{
				Object[Field.Name] = id;
				return;
			}
			if constexpr (std::is_same_v<Asset, Material>)
			{
				if (Context.HasMaterials)
				{
					Object[Field.Name] = AddMaterial(*value);
					return;
				}
			}
			if (!Context.IsQuiet) VP_CORE_WARN("\"{}\" does not come from Assets, so it cannot be saved", Field.Name);
		}

		// The number of a material in the scene file. Entities that share it get the same one (Chapter 59)
		size_t AddMaterial(const std::shared_ptr<Material>& material) const
		{
			auto& list = Context.Materials;
			const auto known = std::find(list.begin(), list.end(), material);
			if (known != list.end()) return known - list.begin();
			list.push_back(material);
			return list.size() - 1;
		}
	};

	struct FieldReader
	{
		const ComponentField& Field;
		const json& Entry;
		const FileContext& Context;

		void Warn(const char* expected) const
		{
			VP_CORE_WARN("\"{}\" must be {}, not {}", Field.Name, expected, Entry.dump());
		}

		void operator()(float* value) const
		{
			if (Entry.is_number()) *value = Entry.get<float>();
			else Warn("a number");
		}

		void operator()(int* value) const
		{
			// The number of a name. Without a name for it, the number itself (Chapter 58b)
			const auto& choices = Field.Choices;
			const auto choice = Entry.is_string() ? std::find(choices.begin(), choices.end(), Entry.get<std::string>()) : choices.end();

			if (choice != choices.end()) *value = static_cast<int>(choice - choices.begin());
			else if (Entry.is_number_integer()) *value = Entry.get<int>();
			else Warn(choices.empty() ? "a whole number" : "one of the names in the list");
		}

		void operator()(bool* value) const
		{
			if (Entry.is_boolean()) *value = Entry.get<bool>();
			else Warn("true or false");
		}

		void operator()(std::string* value) const
		{
			if (Entry.is_string()) *value = Entry.get<std::string>();
			else Warn("a text");
		}

		void operator()(MessageName* value) const
		{
			(*this)(&value->Value);
			if (!value->Value.empty()) Messages::Find(value->Value);  // The log says so if there is none (Chapter 66b)
		}

		void operator()(glm::vec3* value) const
		{
			if (!Entry.is_array() || Entry.size() != 3 ||
				!std::all_of(Entry.begin(), Entry.end(), [](const json& number) { return number.is_number(); }))
			{
				Warn("a list of 3 numbers");
				return;
			}
			const glm::vec3 numbers(Entry[0].get<float>(), Entry[1].get<float>(), Entry[2].get<float>());
			*value = Field.Degrees ? glm::radians(numbers) : numbers;
		}

		void operator()(std::shared_ptr<Mesh>* value) const
		{
			if (Entry.is_string()) *value = Assets::GetMesh(Entry.get<std::string>());
			else if (Entry.is_null()) *value = nullptr;  // None, although the prefab has one (Chapter 60)
			else Warn("the ID of a mesh");
		}

		void operator()(std::shared_ptr<Material>* value) const
		{
			// A number stands for a material in the same file (Chapter 59)
			if (Entry.is_string()) *value = Assets::GetMaterial(Entry.get<std::string>());
			else if (Entry.is_number_unsigned() && Entry.get<size_t>() < Context.Materials.size())
				*value = Context.Materials[Entry.get<size_t>()];
			else Warn("the ID of a material");
		}

		void operator()(std::shared_ptr<Sky>* value) const
		{
			if (Entry.is_string()) *value = Assets::GetSky(Entry.get<std::string>());
			else if (Entry.is_null()) *value = nullptr;
			else Warn("the ID of a sky");
		}

		// Chapter 70c
		void operator()(std::shared_ptr<Texture>* value) const
		{
			if (Entry.is_string()) *value = Assets::GetTexture(Entry.get<std::string>(), Field.Use);
			else if (Entry.is_null()) *value = nullptr;
			else Warn("the ID of a texture");
		}

		void operator()(glm::vec4* value) const
		{
			if (!Entry.is_array() || Entry.size() != 4 ||
				!std::all_of(Entry.begin(), Entry.end(), [](const json& number) { return number.is_number(); }))
			{
				Warn("a list of 4 numbers");
				return;
			}
			*value = glm::vec4(Entry[0].get<float>(), Entry[1].get<float>(), Entry[2].get<float>(), Entry[3].get<float>());
		}

		void operator()(Material::AlphaMode* value) const
		{
			const auto& choices = Field.Choices;
			const auto choice = Entry.is_string() ? std::find(choices.begin(), choices.end(), Entry.get<std::string>()) : choices.end();
			if (choice != choices.end()) *value = static_cast<Material::AlphaMode>(choice - choices.begin());
			else Warn("one of the names in the list");
		}

		void operator()(entt::entity* value) const
		{
			const auto id = Entry.is_string() ? UUID::FromText(Entry.get<std::string>()) : std::nullopt;
			const auto target = id ? Context.Entities.find(*id) : Context.Entities.end();
			if (target != Context.Entities.end()) *value = target->second;
			else if (Entry.is_null()) *value = entt::null;
			else Warn("the ID of an entity in this scene");
		}

		// Chapter 70d
		void operator()(std::shared_ptr<const Prefab>* value) const
		{
			if (Entry.is_string()) *value = Assets::GetPrefab(Entry.get<std::string>());  // The log says so if it is missing
			else if (Entry.is_null()) *value = nullptr;
			else Warn("the path of a prefab");
		}

		void operator()(SceneLink* value) const
		{
			(*this)(&value->Path);
			if (!value->Path.empty() && !Files::Exists(Paths::Resolve(value->Path)))
				VP_CORE_WARN("\"{}\" points to a scene that does not exist: {}", Field.Name, value->Path);
		}

		// The whole list is replaced. What cannot be read keeps its place, but is empty
		template <typename Element>
		void operator()(std::vector<Element>* list) const
		{
			if (!Entry.is_array())
			{
				Warn("a list");
				return;
			}
			std::vector<Element> elements(Entry.size(), MakeElement<Element>());
			for (size_t i = 0; i < elements.size(); i++)
				if (!Entry[i].is_null()) FieldReader{ Field, Entry[i], Context }(&elements[i]);
			*list = std::move(elements);
		}
	};

	// The IDs that a scene file has for this field, if it points to parts whose prefab is missing (Chapter 69d)
	static bool WriteKept(json& object, const entt::registry& registry, entt::entity entity, const std::string& type,
		const ComponentField& field, const FieldValue& value, FileContext& context)
	{
		const auto* kept = registry.try_get<KeptReferences>(entity);
		if (!kept) return false;
		std::map<int, UUID> missing;  // By the number in a list (Chapter 70d)
		ForEachValue<entt::entity>(value, [&](entt::entity target, int element)
		{
			const auto id = kept->IDs.find(KeptReferences::GetKey(type, field.Name, element));
			if (!registry.valid(target) && id != kept->IDs.end()) missing[element] = id->second;
		});
		if (missing.empty()) return false;
		if (!context.KeepsMissing)
		{
			if (!context.IsQuiet) VP_CORE_WARN("\"{}\" points to a part of a missing prefab, so it is empty in this file", field.Name);
			return false;
		}

		std::visit(FieldWriter{ field, object, registry, context }, value);  // The other elements
		for (const auto& [element, id] : missing)
			(element < 0 ? object[field.Name] : object[field.Name][element]) = id.ToText();
		return true;
	}

	// Remembers IDs that nobody has, and takes them out of the entry
	static void ReadKept(json& entry, entt::registry& registry, entt::entity entity, const std::string& type,
		const ComponentField& field, const FieldValue& value, const FileContext& context)
	{
		const bool isList = std::holds_alternative<std::vector<entt::entity>*>(value);
		if (!isList && !std::holds_alternative<entt::entity*>(value)) return;

		if (auto* kept = registry.try_get<KeptReferences>(entity)) kept->Forget(type, field.Name);
		if (!context.KeepsMissing) return;
		const auto keep = [&](json& each, int element)
		{
			const auto id = each.is_string() ? UUID::FromText(each.get<std::string>()) : std::nullopt;
			if (!id || context.Entities.contains(*id)) return;
			registry.get_or_emplace<KeptReferences>(entity).IDs[KeptReferences::GetKey(type, field.Name, element)] = *id;
			each = nullptr;
		};
		if (!isList)
			keep(entry, -1);
		else if (entry.is_array())  // Chapter 70d
		{
			for (size_t i = 0; i < entry.size(); i++)
				keep(entry[i], static_cast<int>(i));
		}
	}

	json WriteFields(const ComponentType& type, entt::registry& registry, entt::entity entity, FileContext& context)
	{
		json object = json::object();  // Stays empty for a type without data
		void* component = type.Find(registry, entity);
		for (const ComponentField& field : type.Fields)
		{
			const FieldValue value = field.Get(component);
			if (!WriteKept(object, registry, entity, type.Name, field, value, context))
				std::visit(FieldWriter{ field, object, registry, context }, value);
		}
		return object;
	}

	json WriteComponents(entt::registry& registry, entt::entity entity, FileContext& context)
	{
		ComponentRegistry::WarnAboutUnknown(registry, entity);

		json root = json::object();
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (type.Saved && type.Has(registry, entity))
				root[type.Name] = WriteFields(type, registry, entity, context);
		}

		// What we could not read goes back as it was
		if (const auto* unknown = registry.try_get<UnknownComponents>(entity))
		{
			for (const auto& [name, text] : unknown->Texts)
				root[name] = json::parse(text);
		}
		return root;
	}

	void ReadComponents(const json& components, entt::registry& registry, entt::entity entity, const FileContext& context)
	{
		for (const auto& [name, object] : components.items())
		{
			const ComponentType* type = ComponentRegistry::Find(name);
			if (!type)
			{
				static std::set<std::string> s_Warned;  // Once per name, a scene can have thousands
				if (s_Warned.insert(name).second)
					VP_CORE_WARN("Nobody has registered the component \"{}\". It has no effect, but it is kept", name);

				// Like every component: what is not in the text keeps its value (Chapter 60)
				std::string& text = registry.get_or_emplace<UnknownComponents>(entity).Texts[name];
				json merged = text.empty() ? json() : json::parse(text);
				if (merged.is_object() && object.is_object())
					merged.update(object);
				else
					merged = object;
				text = merged.dump();
				continue;
			}
			if (!type->Saved || !object.is_object())
			{
				VP_CORE_WARN("\"{}\" is not a component that can be loaded", name);
				continue;
			}

			if (!type->Has(registry, entity))
				type->Add(registry, entity);

			void* component = type->Find(registry, entity);
			for (const ComponentField& field : type->Fields)
			{
				const auto found = object.find(field.Name);
				if (found == object.end()) continue;
				json entry = *found;
				const FieldValue value = field.Get(component);
				ReadKept(entry, registry, entity, name, field, value, context);
				std::visit(FieldReader{ field, entry, context }, value);
			}
		}
	}

	// =========================================================================
	// One field of an object that is no component (Chapter 67c). It cannot point to an entity
	// =========================================================================

	void WriteField(json& object, const ComponentField& field, const FieldValue& value)
	{
		const entt::registry noEntities;
		FileContext context;
		std::visit(FieldWriter{ field, object, noEntities, context }, value);
	}

	void ReadField(const json& object, const ComponentField& field, const FieldValue& value)
	{
		const auto entry = object.find(field.Name);
		if (entry != object.end())
			std::visit(FieldReader{ field, *entry, FileContext() }, value);
	}

	// =========================================================================
	// The root of a copy (Chapter 60), or one of its parts (Chapter 69c)
	// =========================================================================

	void WriteDifferences(json& entry, entt::registry& registry, entt::entity entity, entt::entity root, const Prefab& prefab, FileContext& context)
	{
		if (!context.IsQuiet) ComponentRegistry::WarnAboutUnknown(registry, entity);
		const bool isRoot = entity == root;
		const json& original = isRoot ? prefab.Root : prefab.Parts.at(GetPartID(registry, registry.get<PrefabPart>(entity), root));
		json components = json::object(), added = json::object(), removed = json::array();

		// While we compare, a material of the prefab has the number that it has there
		std::vector<std::shared_ptr<Material>> prefabMaterials = prefab.AllMaterials;

		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (!type.Saved) continue;
			const auto inFile = original.find(type.Name);
			if (!type.Has(registry, entity))
			{
				if (inFile != original.end()) removed.push_back(type.Name);
				continue;
			}

			json object = json::object();
			void* component = type.Find(registry, entity);
			for (const ComponentField& field : type.Fields)
			{
				const FieldValue value = field.Get(component);
				if (WriteKept(object, registry, entity, type.Name, field, value, context)) continue;  // Chapter 69d
				if (inFile != original.end() && !(field.Hidden && isRoot))  // Hidden fields of the root always belong to the copy
				{
					json mine = json::object();
					std::swap(context.Materials, prefabMaterials);
					std::visit(FieldWriter{ field, mine, registry, context }, value);
					std::swap(context.Materials, prefabMaterials);

					// An entity of the prefab has another ID in each copy, so compare the one from the prefab file
					ForEachValue<entt::entity>(value, [&](entt::entity target, int element)
					{
						if (!registry.valid(target)) return;
						json& id = element < 0 ? mine[field.Name] : mine[field.Name][element];  // Chapter 70d
						if (target == root)
							id = prefab.RootID.ToText();
						else if (const auto* part = registry.try_get<PrefabPart>(target))
							id = GetPartID(registry, *part, root).ToText();
					});
					if (mine.value(field.Name, json()) == inFile->value(field.Name, json())) continue;
					object[field.Name] = nullptr;  // Stays if there is nothing to write, such as no sky
				}
				std::visit(FieldWriter{ field, object, registry, context }, value);
			}

			if (inFile == original.end())
				added[type.Name] = object;
			else if (!object.empty())
				components[type.Name] = object;
		}

		// Nobody can change these, so they differ only if the scene file said so
		if (const auto* unknown = registry.try_get<UnknownComponents>(entity))
		{
			for (const auto& [name, text] : unknown->Texts)
			{
				const json object = json::parse(text);
				const auto inFile = original.find(name);
				if (inFile == original.end())
					added[name] = object;
				else if (object != *inFile)
					components[name] = object;
			}
		}
		for (const auto& [name, object] : original.items())
		{
			const auto* unknown = registry.try_get<UnknownComponents>(entity);
			if (!ComponentRegistry::Find(name) && !(unknown && unknown->Texts.contains(name)))
				removed.push_back(name);
		}

		if (isRoot || !components.empty()) entry["Components"] = std::move(components);
		if (!added.empty()) entry["Added"] = std::move(added);
		if (!removed.empty()) entry["Removed"] = std::move(removed);
	}

	void ReadDifferences(const json& entry, entt::registry& registry, entt::entity entity, const FileContext& context)
	{
		auto has = [&](const std::string& name)
		{
			if (const ComponentType* type = ComponentRegistry::Find(name)) return type->Has(registry, entity);
			const auto* unknown = registry.try_get<UnknownComponents>(entity);
			return unknown && unknown->Texts.contains(name);
		};

		if (const auto removed = entry.find("Removed"); removed != entry.end() && removed->is_array())
		{
			for (const json& name : *removed)
			{
				// Without a Transform, the parts would have no parent
				if (!name.is_string() || name == "Transform" || !has(name.get<std::string>())) continue;

				if (const ComponentType* type = ComponentRegistry::Find(name.get<std::string>()))
					type->Remove(registry, entity);
				else
					registry.get<UnknownComponents>(entity).Texts.erase(name.get<std::string>());
			}
		}

		// If somebody has taken a component out of the prefab file, a different value must not bring it back
		if (const auto components = entry.find("Components"); components != entry.end() && components->is_object())
		{
			json existing = json::object();
			for (const auto& [name, object] : components->items())
			{
				if (has(name)) existing[name] = object;
			}
			ReadComponents(existing, registry, entity, context);
		}
		if (const auto added = entry.find("Added"); added != entry.end() && added->is_object())
			ReadComponents(*added, registry, entity, context);
	}

	// =========================================================================
	// One entity (Chapter 58)
	// =========================================================================

	// A single entity can point to all others in its registry (Chapter 59)
	FileContext MakeContext(entt::registry& registry)
	{
		FileContext context;
		for (auto [entity, identity] : registry.view<Identity>().each())
		{
			context.Entities[identity.ID] = entity;
			context.IDs[entity] = identity.ID;
		}
		return context;
	}

	std::string ToJson(entt::registry& registry, entt::entity entity)
	{
		FileContext context = MakeContext(registry);
		return WriteComponents(registry, entity, context).dump(2);
	}

	bool FromJson(const std::string& text, entt::registry& registry, entt::entity entity)
	{
		const json root = json::parse(text, nullptr, false);  // false: no exception (Chapter 55)
		if (!root.is_object())
		{
			VP_CORE_ERROR("The components of an entity must be a JSON object");
			return false;
		}

		ReadComponents(root, registry, entity, MakeContext(registry));
		return true;
	}
}

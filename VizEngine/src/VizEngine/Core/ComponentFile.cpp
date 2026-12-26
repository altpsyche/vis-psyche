#include "ComponentFile.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Components.h"
#include "JsonFiles.h"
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

		void operator()(const glm::vec3* value) const
		{
			const glm::vec3 numbers = Field.Degrees ? glm::degrees(*value) : *value;
			Object[Field.Name] = { numbers.x, numbers.y, numbers.z };
		}

		// The ID of the other entity (Chapter 59). No entry if there is none, or if it was deleted
		void operator()(const entt::entity* value) const
		{
			if (!Registry.valid(*value)) return;

			const auto* identity = Registry.try_get<Identity>(*value);
			if (identity && Context.Entities.contains(identity->ID))
				Object[Field.Name] = identity->ID.ToText();
			else
				VP_CORE_WARN("\"{}\" points to an entity that is not saved", Field.Name);
		}

		template <typename Asset>  // Mesh, Material or Sky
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
			VP_CORE_WARN("\"{}\" does not come from Assets, so it cannot be saved", Field.Name);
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
			else Warn("the ID of a sky");
		}

		void operator()(entt::entity* value) const
		{
			const auto id = Entry.is_string() ? UUID::FromText(Entry.get<std::string>()) : std::nullopt;
			const auto target = id ? Context.Entities.find(*id) : Context.Entities.end();
			if (target != Context.Entities.end()) *value = target->second;
			else Warn("the ID of an entity in this scene");
		}
	};

	json WriteComponents(entt::registry& registry, entt::entity entity, FileContext& context)
	{
		ComponentRegistry::WarnAboutUnknown(registry, entity);

		json root = json::object();
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (!type.Saved || !type.Has(registry, entity)) continue;

			json object = json::object();  // Stays empty for a type without data
			void* component = type.Find(registry, entity);
			for (const ComponentField& field : type.Fields)
				std::visit(FieldWriter{ field, object, registry, context }, field.Get(component));
			root[type.Name] = object;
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
				registry.get_or_emplace<UnknownComponents>(entity).Texts[name] = object.dump();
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
				const auto entry = object.find(field.Name);
				if (entry != object.end())
					std::visit(FieldReader{ field, *entry, context }, field.Get(component));
			}
		}
	}

	// =========================================================================
	// One entity (Chapter 58)
	// =========================================================================

	// A single entity can point to all others in its registry (Chapter 59)
	static FileContext MakeContext(entt::registry& registry)
	{
		FileContext context;
		for (auto [entity, identity] : registry.view<Identity>().each())
			context.Entities[identity.ID] = entity;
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

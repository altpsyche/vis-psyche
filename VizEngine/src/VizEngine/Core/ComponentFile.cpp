#include "ComponentFile.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "VizEngine/Log.h"

#include "json.hpp"  // Comes with tinygltf

#include <algorithm>

namespace VizEngine
{
	// The same as for materials: keeps the order, and writes 0.3 as 0.3 (Chapter 56b)
	using json = nlohmann::basic_json<nlohmann::ordered_map, std::vector, std::string, bool, int64_t, uint64_t, float>;

	// One function for each type in FieldValue. std::visit() calls the right one,
	// and the program does not compile if one is missing
	struct FieldWriter
	{
		const ComponentField& Field;
		json& Object;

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

		template <typename Asset>  // Mesh, Material or Sky
		void operator()(const std::shared_ptr<Asset>* value) const
		{
			if (!*value) return;

			const std::string id = Assets::FindID(*value);
			if (!id.empty())
				Object[Field.Name] = id;
			else
				VP_CORE_WARN("\"{}\" does not come from Assets, so it cannot be saved", Field.Name);
		}
	};

	struct FieldReader
	{
		const ComponentField& Field;
		const json& Entry;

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
			if (Entry.is_string()) *value = Assets::GetMaterial(Entry.get<std::string>());
			else Warn("the ID of a material");
		}

		void operator()(std::shared_ptr<Sky>* value) const
		{
			if (Entry.is_string()) *value = Assets::GetSky(Entry.get<std::string>());
			else Warn("the ID of a sky");
		}
	};

	std::string ToJson(entt::registry& registry, entt::entity entity)
	{
		ComponentRegistry::WarnAboutUnknown(registry, entity);

		json root = json::object();
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (!type.Saved || !type.Has(registry, entity)) continue;

			json object = json::object();  // Stays empty for a type without data
			void* component = type.Find(registry, entity);
			for (const ComponentField& field : type.Fields)
				std::visit(FieldWriter{ field, object }, field.Get(component));
			root[type.Name] = object;
		}
		return root.dump(2);
	}

	bool FromJson(const std::string& text, entt::registry& registry, entt::entity entity)
	{
		const json root = json::parse(text, nullptr, false);  // false: no exception (Chapter 55)
		if (!root.is_object())
		{
			VP_CORE_ERROR("The components of an entity must be a JSON object");
			return false;
		}

		for (const auto& [name, object] : root.items())
		{
			const ComponentType* type = ComponentRegistry::Find(name);
			if (!type || !type->Saved || !object.is_object())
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
					std::visit(FieldReader{ field, *entry }, field.Get(component));
			}
		}
		return true;
	}
}

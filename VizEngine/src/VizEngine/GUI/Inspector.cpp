#include "Inspector.h"
#include "UIManager.h"
#include "VizEngine/Core/Assets.h"
#include "VizEngine/Core/Components.h"

namespace VizEngine
{
	// One function for each type in FieldValue
	struct FieldDrawer
	{
		UIManager& UI;
		entt::registry& Registry;
		const ComponentField& Field;
		std::map<std::string, UUID>* Kept = nullptr;  // IDs of missing entities (Chapter 69d)
		std::string Name = "";                       // Of this field in the list

		void operator()(float* value) const
		{
			const FieldRange& range = Field.Range;
			if (range.Min < range.Max)
				UI.SliderFloat(Field.Name.c_str(), value, range.Min, range.Max);
			else
				UI.DragFloat(Field.Name.c_str(), value, range.Speed);
		}

		void operator()(int* value) const
		{
			// A list, if the numbers have names (Chapter 58b)
			if (!Field.Choices.empty())
			{
				std::vector<const char*> names;
				for (const std::string& choice : Field.Choices)
					names.push_back(choice.c_str());
				UI.Combo(Field.Name.c_str(), value, names.data(), static_cast<int>(names.size()));
				return;
			}
			UI.DragInt(Field.Name.c_str(), value, static_cast<int>(Field.Range.Min), static_cast<int>(Field.Range.Max));
		}

		void operator()(bool* value) const { UI.Checkbox(Field.Name.c_str(), value); }
		void operator()(std::string* value) const { UI.InputText(Field.Name.c_str(), *value); }

		void operator()(glm::vec3* value) const
		{
			if (Field.Color)
			{
				UI.ColorEdit3(Field.Name.c_str(), &value->x);
				return;
			}

			const FieldRange& range = Field.Range;
			glm::vec3 numbers = Field.Degrees ? glm::degrees(*value) : *value;
			// Write only after a change: degrees and back is not always the same number
			if (UI.DragFloat3(Field.Name.c_str(), &numbers.x, range.Speed, range.Min, range.Max))
				*value = Field.Degrees ? glm::radians(numbers) : numbers;
		}

		void operator()(std::shared_ptr<Mesh>* value) const
		{
			std::string id = Assets::FindID(*value);
			if (!UI.InputID(Field.Name.c_str(), id)) return;
			auto mesh = Assets::GetMesh(id);  // The log says so if there is none
			if (!mesh->IsMissing())           // After a typing error, the old mesh stays
				*value = mesh;
		}

		void operator()(std::shared_ptr<Material>* value) const
		{
			std::string id = Assets::FindID(*value);
			if (UI.InputID(Field.Name.c_str(), id))
				*value = Assets::GetMaterial(id);
		}

		void operator()(std::shared_ptr<Sky>* value) const
		{
			std::string id = Assets::FindID(*value);
			if (UI.InputID(Field.Name.c_str(), id))
				*value = Assets::GetSky(id);  // No sky for an empty text (Chapter 58b)
		}

		// Chapter 70c
		void operator()(glm::vec4* value) const { UI.ColorEdit4(Field.Name.c_str(), &value->x); }

		void operator()(std::shared_ptr<Texture>* value) const
		{
			std::string id = Assets::FindID(*value);
			if (UI.InputID(Field.Name.c_str(), id))
				*value = id.empty() ? nullptr : Assets::GetTexture(id, Field.Use);
		}

		void operator()(Material::AlphaMode* value) const
		{
			std::vector<const char*> names;
			for (const std::string& choice : Field.Choices)
				names.push_back(choice.c_str());
			int current = static_cast<int>(*value);
			if (UI.Combo(Field.Name.c_str(), &current, names.data(), static_cast<int>(names.size())))
				*value = static_cast<Material::AlphaMode>(current);
		}

		// All entities that have a name (Chapter 59)
		void operator()(entt::entity* value) const
		{
			std::vector<entt::entity> targets = { entt::null };
			std::vector<const char*> names = { "None" };
			int current = 0;
			const bool isMissing = Kept && Kept->contains(Name) && !Registry.valid(*value);
			if (isMissing)
			{
				current = 1;
				targets.push_back(entt::null);
				names.push_back("Missing");
			}
			for (auto [target, name] : Registry.view<VizEngine::Name>().each())
			{
				if (target == *value) current = static_cast<int>(targets.size());
				targets.push_back(target);
				names.push_back(name.Value.c_str());
			}
			if (UI.Combo(Field.Name.c_str(), &current, names.data(), static_cast<int>(names.size())) && !(isMissing && current == 1))
			{
				*value = targets[current];
				if (Kept) Kept->erase(Name);
			}
		}

		// Chapter 70d
		void operator()(std::shared_ptr<const Prefab>* value) const
		{
			std::string id = Assets::FindID(*value);
			if (UI.InputID(Field.Name.c_str(), id))
				*value = id.empty() ? nullptr : Assets::GetPrefab(id);
		}

		void operator()(SceneLink* value) const
		{
			std::string path = value->Path;
			if (UI.InputID(Field.Name.c_str(), path))
				value->Path = path;
		}

		// A line for each element. "Cars 2" is the name of its widget
		template <typename Element>
		void operator()(std::vector<Element>* list) const
		{
			UI.Text("%s: %d", Field.Name.c_str(), static_cast<int>(list->size()));
			ComponentField field = Field;
			for (size_t i = 0; i < list->size(); i++)
			{
				field.Name = Field.Name + " " + std::to_string(i + 1);
				FieldDrawer{ UI, Registry, field, Kept, Name + "." + std::to_string(i) }(&(*list)[i]);
			}
			if (UI.Button(("Add##" + Field.Name).c_str()))
				list->push_back(MakeElement<Element>());
			UI.SameLine();
			if (UI.Button(("Remove Last##" + Field.Name).c_str()) && !list->empty())
			{
				list->pop_back();
				if (Kept) Kept->erase(Name + "." + std::to_string(list->size()));
			}
		}

		// All messages that have a name (Chapter 66b)
		void operator()(MessageName* value) const
		{
			const std::vector<MessageType>& types = Messages::GetAll();
			std::vector<const char*> names = { "None" };
			int current = 0;
			for (const MessageType& type : types)
			{
				if (type.Name == value->Value) current = static_cast<int>(names.size());
				names.push_back(type.Name.c_str());
			}

			// From a file. It stays until somebody chooses another one
			const std::string unknown = value->Value + " (unknown)";
			if (current == 0 && !value->Value.empty())
			{
				current = static_cast<int>(names.size());
				names.push_back(unknown.c_str());
			}
			if (UI.Combo(Field.Name.c_str(), &current, names.data(), static_cast<int>(names.size())) && current <= static_cast<int>(types.size()))
				value->Value = current == 0 ? "" : types[current - 1].Name;
		}
	};

	void DrawField(UIManager& uiManager, entt::registry& registry, const ComponentField& field, const FieldValue& value)
	{
		std::visit(FieldDrawer{ uiManager, registry, field }, value);
		if (!field.Help.empty())
			uiManager.Tooltip(field.Help);  // Chapter 67c
	}

	void DrawField(UIManager& uiManager, const ComponentField& field, const FieldValue& value)
	{
		entt::registry noEntities;
		DrawField(uiManager, noEntities, field, value);
	}

	void DrawInspector(UIManager& uiManager, entt::registry& registry, entt::entity entity)
	{
		std::vector<const ComponentType*> missing;
		std::vector<const char*> names = { "Choose..." };
		for (const ComponentType& type : ComponentRegistry::GetAll())
		{
			if (!type.InInspector) continue;
			if (!type.Has(registry, entity))
			{
				missing.push_back(&type);
				names.push_back(type.Name.c_str());
				continue;
			}
			if (!uiManager.StartSection(type.Name.c_str(), true)) continue;

			void* component = type.Find(registry, entity);
			for (const ComponentField& field : type.Fields)
			{
				if (field.Hidden) continue;
				auto* kept = registry.try_get<KeptReferences>(entity);
				std::visit(FieldDrawer{ uiManager, registry, field, kept ? &kept->IDs : nullptr, type.Name + "." + field.Name }, field.Get(component));
				if (!field.Help.empty())
					uiManager.Tooltip(field.Help);
			}

			// After the fields, because component points to nothing from here on
			// A copy of a prefab needs its hierarchy, and that needs each Transform (Chapter 60)
			const bool isNeeded = type.Name == "Transform" && registry.any_of<PrefabCopy, PrefabPart>(entity);
			if (type.Removable && !isNeeded && uiManager.Button("Remove"))
				type.Remove(registry, entity);
			uiManager.EndSection();
		}

		int choice = 0;
		if (uiManager.Combo("Add Component", &choice, names.data(), static_cast<int>(names.size())) && choice > 0)
			missing[choice - 1]->Add(registry, entity);
	}
}

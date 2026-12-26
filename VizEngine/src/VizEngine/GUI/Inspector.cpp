#include "Inspector.h"
#include "UIManager.h"
#include "VizEngine/Core/Assets.h"

namespace VizEngine
{
	// One function for each type in FieldValue
	struct FieldDrawer
	{
		UIManager& UI;
		const ComponentField& Field;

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
			if (auto mesh = Assets::GetMesh(id))  // The log says so if there is none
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
	};

	void DrawField(UIManager& uiManager, const ComponentField& field, const FieldValue& value)
	{
		std::visit(FieldDrawer{ uiManager, field }, value);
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
				if (!field.Hidden)
					DrawField(uiManager, field, field.Get(component));
			}

			// After the fields, because component points to nothing from here on
			if (type.Removable && uiManager.Button("Remove"))
				type.Remove(registry, entity);
			uiManager.EndSection();
		}

		int choice = 0;
		if (uiManager.Combo("Add Component", &choice, names.data(), static_cast<int>(names.size())) && choice > 0)
			missing[choice - 1]->Add(registry, entity);
	}
}

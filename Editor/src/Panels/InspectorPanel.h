// Editor/src/Panels/InspectorPanel.h
// Chapter 70: Inspector — the components of what is selected.
// Chapter 70b: Values of Copies — marks at values that are different from the prefab, and a list of all changes.
// Chapter 70c: Values of Materials — a section for the material of a component.
// Chapter 70d: Lists and Prefab References — a line for each element of a list.
// Chapter 72: Asset Browser — shows the file of a field in the browser.

#pragma once

#include "Core/ComponentEditing.h"
#include "Core/CopyChanges.h"
#include "Core/MaterialEditing.h"
#include "Core/SceneEditing.h"
#include "Core/Selection.h"
#include "Core/Theme.h"
#include "FieldWidgets.h"

#include <VizEngine/Core/FieldFile.h>

#include <functional>
#include <map>
#include <string>

namespace Editor
{
	struct InspectorOptions : FieldOptions
	{
		std::string Closed;  // Names of components and lists, with a comma after each one
		bool CountFromZero = false;  // As in the code (Chapter 70d)
	};

	class InspectorPanel
	{
	public:
		InspectorOptions Options;

		static constexpr const char* Name = "Inspector";

		/**
		 * @param show Selects an entity that a field points to
		 * @param apply Writes a change into the file of a copy (Chapter 70b)
		 */
		InspectorPanel(std::function<void(entt::entity)> show, std::function<void(const ChangeLine&, entt::entity)> apply)
			: m_Apply(std::move(apply)) { m_Widgets.Show = std::move(show); }

		void Draw(bool& isOpen, VizEngine::Scene& scene, const Selection& selection, const Theme& theme, const PartChangeMap& changes, const std::vector<std::string>& changedMaterials, EditingOptions& editing);
		void DescribeOptions(VizEngine::FieldFile& file);

		/** Shows an asset in the browser (Chapter 72). */
		std::function<void(const std::string& id)> ShowAsset;

		/** The entities are new. */
		void OnSceneLoaded() { m_Widgets.Forget(); }

	private:
		void DrawTop(const Selection& selection);
		void DrawHeader(VizEngine::Scene& scene, const Theme& theme);
		void DrawComponents(VizEngine::Scene& scene, const Theme& theme);
		bool DrawSection(VizEngine::Scene& scene, const VizEngine::ComponentType& type, const Theme& theme, bool isSearch);
		void DrawSectionMenu(VizEngine::Scene& scene, const VizEngine::ComponentType& type);
		void DrawField(VizEngine::Scene& scene, const FieldPlace& place, const Theme& theme);
		void DrawElements(VizEngine::Scene& scene, const FieldPlace& list, const Theme& theme);  // Chapter 70d
		void DrawElement(VizEngine::Scene& scene, const FieldPlace& place, int count, unsigned int list, const Theme& theme);
		void DrawShowAsset(VizEngine::Scene& scene, const FieldPlace& place);  // Chapter 72
		void ArrangeLater(VizEngine::Scene& scene, const FieldPlace& list, const std::vector<int>& order);
		bool IsClosed(const std::string& name) const { return ("," + Options.Closed).find("," + name + ",") != std::string::npos; }
		void Toggle(const std::string& name);
		void DrawAddList(VizEngine::Scene& scene, const ComponentList& components);
		void DrawRemoveQuestion(VizEngine::Scene& scene, EditingOptions& editing);
		bool PassesSearch(const VizEngine::ComponentType& type, const VizEngine::ComponentField* field) const;

		// Chapter 70b
		bool IsChanged(const std::string& value) const { return m_Changed.contains(value); }
		bool HasChange(const std::string& value) const;  // Also "PointLight" for a change of any value in it
		void Revert(VizEngine::Scene& scene, const std::string& value);
		void DrawChangeMenu(VizEngine::Scene& scene, const std::string& value);
		void DrawApplyMenu(VizEngine::Scene& scene, const ChangeLine& change);
		void DrawRemoved(VizEngine::Scene& scene, const Theme& theme);
		void DrawChangeList(VizEngine::Scene& scene, const PartChangeMap& changes);
		std::function<void(const ChangeLine&, entt::entity)> m_Apply;
		std::map<std::string, Entities> m_Changed;  // Of the shown entities, by the name of the value. New in each frame

		// Chapter 70c
		std::vector<std::string> m_ChangedMaterials;  // Files with materials that are not saved
		bool DrawMaterial(VizEngine::Scene& scene, const VizEngine::ComponentType& owner, const VizEngine::ComponentField& link, const Theme& theme, bool isSearch);
		void DrawMaterialPlace(VizEngine::Scene& scene, const MaterialInfo& info, bool isChanged, const VizEngine::ComponentType& owner, const VizEngine::ComponentField& link, const Theme& theme);
		bool DrawSectionHeader(const std::string& name, const std::string& title, bool isSearch);

		FieldWidgets m_Widgets;
		Entities m_Shown;             // New in each frame. The first one is the main one
		std::function<void()> m_Next;  // Adds or removes components, when no widget needs them any more
		char m_Search[128] = "";
		std::string m_NewName;
		bool m_IsNaming = false;

		bool m_IsLocked = false;
		Selection m_Locked;

		std::string m_Removed;  // The component that the question is about
		bool m_IsQuestionNew = false;
		Picker m_AddList;
	};
}

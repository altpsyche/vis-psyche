// Editor/src/Panels/InspectorPanel.h
// Chapter 70: Inspector — the components of what is selected.

#pragma once

#include "Core/ComponentEditing.h"
#include "Core/SceneEditing.h"
#include "Core/Selection.h"
#include "Core/Theme.h"
#include "FieldWidgets.h"

#include <VizEngine/Core/FieldFile.h>

#include <functional>
#include <string>

namespace Editor
{
	struct InspectorOptions : FieldOptions
	{
		std::string Closed;  // Names of components, with a comma after each one
	};

	class InspectorPanel
	{
	public:
		InspectorOptions Options;

		static constexpr const char* Name = "Inspector";

		/** @param show Selects an entity that a field points to */
		explicit InspectorPanel(std::function<void(entt::entity)> show) { m_Widgets.Show = std::move(show); }

		void Draw(bool& isOpen, VizEngine::Scene& scene, const Selection& selection, const Theme& theme, EditingOptions& editing);
		void DescribeOptions(VizEngine::FieldFile& file);

		/** The entities are new. */
		void OnSceneLoaded() { m_Widgets.Forget(); }

	private:
		void DrawTop(const Selection& selection);
		void DrawHeader(VizEngine::Scene& scene, const Theme& theme);
		void DrawComponents(VizEngine::Scene& scene, const Theme& theme);
		bool DrawSection(VizEngine::Scene& scene, const VizEngine::ComponentType& type, bool isSearch);
		void DrawSectionMenu(VizEngine::Scene& scene, const VizEngine::ComponentType& type);
		void DrawField(VizEngine::Scene& scene, const FieldPlace& place);
		void DrawAddList(VizEngine::Scene& scene, const ComponentList& components);
		void DrawRemoveQuestion(VizEngine::Scene& scene, EditingOptions& editing);
		bool PassesSearch(const VizEngine::ComponentType& type, const VizEngine::ComponentField* field) const;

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

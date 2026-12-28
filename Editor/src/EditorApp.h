// Editor/src/EditorApp.h
// Chapter 67b: The Editor Program — an application like the Sandbox, but it only shows scenes that others have made.
// Chapter 67c: Preferences — keeps the options of all panels in one file, and slows down while nothing happens.
// Chapter 67d: Themes and Layouts — themes, sizes and named layouts.
// Chapter 67e: Scene Documents — scenes can be made, opened, changed and saved.
// Chapter 67f: Never Losing Work — keeps the scene when the game is built again.
// Chapter 69: Scene Hierarchy — the tree of the scene, and what is selected in it.
// Chapter 69b: Editing Entities — commands that change what is selected.
// Chapter 70: Inspector — the components of what is selected.

#pragma once

#include "Appearance.h"
#include "Commands.h"
#include "Core/IdleTimer.h"
#include "Core/Layout.h"
#include "Core/LogHistory.h"
#include "Core/RenderingOptions.h"
#include "Core/Selection.h"
#include "EntityCommands.h"
#include "Layouts.h"
#include "Panels/ConsolePanel.h"
#include "Panels/HierarchyPanel.h"
#include "Panels/InspectorPanel.h"
#include "Panels/PreferencesPanel.h"
#include "Panels/ViewportPanel.h"
#include "SceneFiles.h"

#include <VizEngine/Application.h>
#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>

#include <memory>
#include <vector>

namespace Editor
{
	class EditorApp : public VizEngine::Application
	{
	public:
		explicit EditorApp(std::shared_ptr<LogHistory> history) : m_Console(std::move(history)) {}

		void OnCreate() override;
		void OnSceneLoaded(VizEngine::Scene& scene) override;
		void OnUpdate(float deltaTime) override;
		void OnEvent(VizEngine::Event& event) override;
		void OnImGuiRender() override;
		bool CanQuit() override { return m_SceneFiles.CanQuit(); }
		std::string KeepScene() override;
		void OnDestroy() override;

	private:
		void AddCommands();
		void LoadPreferences();
		void ApplyRendering();
		void UpdateIdle();
		void PlacePanels();
		void DrawSceneFiles(bool isWidgetActive);

		std::vector<Command> m_Commands;
		ViewportPanel m_Viewport;
		ConsolePanel m_Console;

		// Each part has its options, the file only points to them (Chapter 67c)
		VizEngine::FieldFile m_File{ VizEngine::Paths::GetUserFile(".preferences.json") };
		PreferencesPanel m_Preferences;
		RenderingOptions m_Rendering;
		IdleTimer m_Idle;
		bool m_HasFocus = true;  // The window gets the keys
		bool m_WasWidgetActive = false;

		// Chapter 67d
		void BetweenFrames();
		Appearance m_Appearance;
		Layouts m_Layouts;
		unsigned int m_Hook = 0;

		SceneFiles m_SceneFiles;  // Chapter 67e
		bool m_IsSameScene = false;  // It comes again after a new build of the game (Chapter 67f)

		// Chapter 69. All panels share the selection
		Selection m_Selection;
		HierarchyPanel m_Hierarchy;
		EntityCommands m_Entities{ m_Selection, m_Hierarchy, m_Viewport, [this](const std::string& fault) { m_SceneFiles.ShowMessage(fault); } };  // Chapter 69b
		InspectorPanel m_Inspector{ [this](entt::entity entity) { SelectEntity(entity); },  // Chapter 70
			[this](const ChangeLine& change, entt::entity copy) { m_Entities.Apply(change, copy); } };  // Chapter 70b
		void SelectEntity(entt::entity entity);

		OpenPanels m_Open;
		bool m_ShowPreferences = false;
		bool m_ResetLayout = false;
	};
}

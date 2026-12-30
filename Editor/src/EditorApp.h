// Editor/src/EditorApp.h
// Chapter 67b: The Editor Program — an application like the Sandbox, but it only shows scenes that others have made.
// Chapter 67c: Preferences — keeps the options of all panels in one file, and slows down while nothing happens.
// Chapter 67d: Themes and Layouts — themes, sizes and named layouts.
// Chapter 67e: Scene Documents — scenes can be made, opened, changed and saved.
// Chapter 67f: Never Losing Work — keeps the scene when the game is built again.
// Chapter 69: Scene Hierarchy — the tree of the scene, and what is selected in it.
// Chapter 69b: Editing Entities — commands that change what is selected.
// Chapter 70: Inspector — the components of what is selected.
// Chapter 70e: Undo System — the history of the scene, and its panel.
// Chapter 71c: Hiding and Locking — what the viewport leaves out, and the statistics.
// Chapter 71d: Gizmos — the tools of the viewport.
// Chapter 71e: Placing — the command that drops what is selected.
// Chapter 71f: Play Mode — the menu Game, its buttons, and what happens after an exception.
// Chapter 71g: Game View — who has keys, mouse and cursor, and a panel that fills the window.
// Chapter 72: Asset Browser — another panel, and what it can do to the scene.
// Chapter 72d: Changing Files — commands for files.
// Chapter 72e: Importing Files — files that are dropped on the window.
// Chapter 72f: File Dialog — connects the commands for files with the import.
// Chapter 72i: Creating and Opening Projects — the way back to the list of projects, and the picture for it.
// Chapter 72j: Building the Code — connects the build with console, menu bar and engine.
// Chapter 73: Project Settings — another window with options.
// Chapter 73b: Editing Actions — that window can take all keys.
// Chapter 73c: Export — one more window.
// Chapter 73d: Pack Files — and another one.
// Chapter 73e: Versions and Tools — the menu Help.

#pragma once

#include "AboutWindow.h"
#include "Appearance.h"
#include "CodeCommands.h"
#include "Commands.h"
#include "Core/IdleTimer.h"
#include "Core/Layout.h"
#include "Core/LogHistory.h"
#include "Core/PlayMode.h"
#include "Core/RenderingOptions.h"
#include "Core/Selection.h"
#include "Core/Visibility.h"
#include "EntityCommands.h"
#include "ExportWindow.h"
#include "FileCommands.h"
#include "ImportWindow.h"
#include "Layouts.h"
#include "PackWindow.h"
#include "Panels/AssetPanel.h"
#include "Panels/ConsolePanel.h"
#include "Panels/GamePanel.h"
#include "Panels/HierarchyPanel.h"
#include "Panels/HistoryPanel.h"
#include "Panels/InspectorPanel.h"
#include "Panels/PreferencesPanel.h"
#include "Panels/StatisticsPanel.h"
#include "Panels/ViewportPanel.h"
#include "ProjectSettingsWindow.h"
#include "SceneFiles.h"

#include <VizEngine/Application.h>
#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Editor
{
	class EditorApp : public VizEngine::Application
	{
	public:
		/** @param next What the program opens after this one, if the user wants something else (Chapter 72i) */
		EditorApp(std::shared_ptr<LogHistory> history, std::optional<std::string>& next) : m_Next(next), m_Console(std::move(history)) {}

		void OnCreate() override;
		void OnSceneLoaded(VizEngine::Scene& scene) override;
		void OnUpdate(float deltaTime) override;
		void OnEvent(VizEngine::Event& event) override;
		void OnImGuiRender() override;
		bool CanQuit() override;
		std::string KeepScene() override;
		bool OnGameFault(const std::string& fault) override;  // Chapter 71f
		bool CanReloadGame() override { return m_Play.CanReloadGame(); }
		void OnDestroy() override;

	private:
		void AddCommands();
		void AddTools();  // Chapter 71d
		void DropSelection();  // Chapter 71e

		// Chapter 71f
		void AddPlayCommands();
		void Play(const std::string& scene = "");
		void OnPlayEnd(VizEngine::Scene& scene);
		void DrawPlayBar();
		glm::vec3 GetPlayColor() const;

		// Chapter 71g
		void ShowPanelsForGame();
		void ReturnFromGame();
		void UpdateInput();
		void ToggleWhole();
		std::string GetKeys(const std::string& command) const;

		void LoadPreferences();
		void ApplyRendering();
		void UpdateIdle();
		void PlacePanels();
		void DrawSceneFiles(bool isWidgetActive);

		// Chapter 72i
		void Quit(std::optional<std::string> next);
		void TakeProjectPicture();
		std::optional<std::string>& m_Next;
		double m_PictureTime = 1.0;  // When to take the first one. 0: there is one

		std::vector<Command> m_Commands;
		ViewportPanel m_Viewport;
		ConsolePanel m_Console;

		// Each part has its options, the file only points to them (Chapter 67c)
		VizEngine::FieldFile m_File{ VizEngine::Paths::GetUserFile(".preferences.json") };
		PreferencesPanel m_Preferences{ "Preferences" };
		RenderingOptions m_Rendering;
		IdleTimer m_Idle;
		bool m_HasFocus = true;  // The window gets the keys
		bool m_WasWidgetActive = false;
		bool m_HasPicked = false;  // In the viewport, in this frame (Chapter 71)

		// Chapter 67d
		void BetweenFrames();
		Appearance m_Appearance;
		Layouts m_Layouts;
		unsigned int m_Hook = 0;

		Selection m_Selection;  // All panels share it (Chapter 69)
		Visibility m_Visibility{ VizEngine::Paths::GetUserFile(".visibility.json") };  // Chapter 71c
		SceneFiles m_SceneFiles{ m_Selection };  // Chapter 67e
		bool m_IsSameScene = false;  // It comes again after a new build of the game (Chapter 67f)

		// Chapter 71f
		PlayMode m_Play{ VizEngine::Engine::Get().GetSceneRuntime(), VizEngine::Engine::Get().GetClock(), [] { VizEngine::Engine::Get().ReloadGame(); } };
		float m_PlayBarWidth = 0.0f;
		bool m_IsDrawing = false;    // In OnImGuiRender()
		bool m_WantsQuit = false;    // The user, and not the game

		// Chapter 71g
		GamePanel m_Game;
		std::string m_Whole;         // Name of the panel that fills the window. Empty: none
		struct PanelsBefore
		{
			bool HasGame = false;
			bool ShowsViewport = false;
			std::string Whole;
		};
		std::optional<PanelsBefore> m_PanelsBefore;  // While the game plays
		bool m_IsPlayOver = false;                   // The panels go back in the next frame

		HierarchyPanel m_Hierarchy;  // Chapter 69
		EntityCommands m_Entities{ m_Selection, m_Visibility, m_Hierarchy, m_Viewport, m_SceneFiles.GetHistory(), [this](const std::string& fault) { m_SceneFiles.ShowMessage(fault); } };  // Chapter 69b
		InspectorPanel m_Inspector{ [this](entt::entity entity) { SelectEntity(entity); },  // Chapter 70
			[this](const ChangeLine& change, entt::entity copy) { m_Entities.Apply(change, copy); } };  // Chapter 70b
		void SelectEntity(entt::entity entity);
		HistoryPanel m_History;  // Chapter 70e
		StatisticsPanel m_Statistics;  // Chapter 71c
		unsigned int m_TypedField = 0;

		// Chapter 72
		void ConnectAssets();
		void ShowAsset(const std::string& id);
		AssetPanel m_Assets;
		FileCommands m_FileCommands{ m_SceneFiles, m_Assets, m_Visibility };  // Chapter 72d
		ImportWindow m_Import{ m_SceneFiles, m_Assets, m_Viewport };  // Chapter 72e

		CodeCommands m_Code{ m_SceneFiles, m_Console };  // Chapter 72j
		ProjectSettingsWindow m_Project;  // Chapter 73
		ExportWindow m_Export;  // Chapter 73c
		PackWindow m_Pack;  // Chapter 73d
		AboutWindow m_About;  // Chapter 73e

		OpenPanels m_Open;
		bool m_ShowPreferences = false;
		bool m_ResetLayout = false;
	};
}

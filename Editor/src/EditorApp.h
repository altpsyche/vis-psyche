// Editor/src/EditorApp.h
// Chapter 67b: The Editor Program — an application like the Sandbox, but it only shows scenes that others have made.
// Chapter 67c: Preferences — keeps the options of all panels in one file, and slows down while nothing happens.
// Chapter 67d: Themes and Layouts — themes, sizes and named layouts.

#pragma once

#include "Appearance.h"
#include "Commands.h"
#include "Core/IdleTimer.h"
#include "Core/Layout.h"
#include "Core/LogHistory.h"
#include "Core/RenderingOptions.h"
#include "Layouts.h"
#include "Panels/ConsolePanel.h"
#include "Panels/PreferencesPanel.h"
#include "Panels/ViewportPanel.h"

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
		void OnDestroy() override;

	private:
		void AddCommands();
		void LoadPreferences();
		void ApplyRendering();
		void UpdateIdle();
		void PlacePanels();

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

		OpenPanels m_Open;
		bool m_ShowPreferences = false;
		bool m_ResetLayout = false;
	};
}

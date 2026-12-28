// Editor/src/EditorApp.h
// Chapter 67b: The Editor Program — an application like the Sandbox, but it only shows scenes that others have made.

#pragma once

#include "Commands.h"
#include "Core/LogHistory.h"
#include "Panels/ConsolePanel.h"
#include "Panels/ViewportPanel.h"

#include <VizEngine/Application.h>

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
		void OnImGuiRender() override;

	private:
		void AddCommands();
		void PlacePanels();

		std::vector<Command> m_Commands;
		ViewportPanel m_Viewport;
		ConsolePanel m_Console;

		bool m_ShowViewport = true;
		bool m_ShowConsole = true;
		bool m_ShowShapes = true;
		bool m_ResetLayout = false;
	};
}

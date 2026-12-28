// Editor/src/EditorApp.cpp

#include "EditorApp.h"

#include <VizEngine/Core/SceneRuntime.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Renderer/EntityShapes.h>

#include <imgui.h>
#include <imgui_internal.h>  // DockBuilder

namespace Editor
{
	using VizEngine::Engine;

	void EditorApp::OnCreate()
	{
		// Do both sides have the same ImGui?
		IMGUI_CHECKVERSION();

		// Only here. The Sandbox and the games keep their panels as they are
		ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;

		// The scene stays as it is in the file: no behaviour starts, no system of the game runs (Chapter 65)
		auto& runtime = Engine::Get().GetSceneRuntime();
		runtime.SetRunning(false);

		// Lights and cameras have no mesh (Chapter 61). The long name, because the game may have a system "Shapes"
		runtime.AddSystem("Editor: Shapes", VizEngine::Phase::LateUpdate, [this](VizEngine::Scene& scene, float)
		{
			if (m_ShowShapes)
				VizEngine::DrawEntityShapes(scene, entt::null, true, 16.0f / 9.0f, &Engine::Get().GetSceneRenderer(), true);
		}, VizEngine::RunWhenStopped);

		m_Viewport.Create();
		AddCommands();
	}

	void EditorApp::AddCommands()
	{
		// A command that switches something on and off
		const auto addSwitch = [this](const char* menu, const char* name, ImGuiKeyChord keys, bool& value)
		{
			m_Commands.push_back({ menu, name, keys, [&value] { value = !value; }, [&value] { return value; } });
		};
		m_Commands.push_back({ "File", "Quit", ImGuiMod_Ctrl | ImGuiKey_Q, [] { Engine::Get().Quit(); } });
		addSwitch("View", "Lights and Cameras", ImGuiMod_Ctrl | ImGuiKey_L, m_ShowShapes);
		addSwitch("Window", ViewportPanel::Name, 0, m_ShowViewport);
		addSwitch("Window", ConsolePanel::Name, 0, m_ShowConsole);
		m_Commands.push_back({ "Window", "Reset Layout", 0, [this] { m_ResetLayout = true; } });
	}

	void EditorApp::OnSceneLoaded(VizEngine::Scene& scene)
	{
		m_Viewport.OnSceneLoaded(scene, Engine::Get().GetSceneRuntime().GetScenePath());
	}

	void EditorApp::OnUpdate(float)
	{
		m_Viewport.Update();
	}

	void EditorApp::OnImGuiRender()
	{
		DrawMenuBar(m_Commands);
		RunShortcuts(m_Commands);
		PlacePanels();
		m_Viewport.Draw(m_ShowViewport);
		m_Console.Draw(m_ShowConsole);
	}

	// The whole window below the menu bar is a place for panels. ImGui keeps the user's own layout in a file
	void EditorApp::PlacePanels()
	{
		const ImGuiID space = ImHashStr("Editor");
		if (m_ResetLayout || !ImGui::DockBuilderGetNode(space))
		{
			m_ResetLayout = false;
			m_ShowViewport = m_ShowConsole = true;

			ImGui::DockBuilderRemoveNode(space);
			ImGui::DockBuilderAddNode(space, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(space, ImGui::GetMainViewport()->WorkSize);
			ImGuiID bottom = 0, rest = 0;
			ImGui::DockBuilderSplitNode(space, ImGuiDir_Down, 0.25f, &bottom, &rest);
			ImGui::DockBuilderDockWindow(ViewportPanel::Name, rest);
			ImGui::DockBuilderDockWindow(ConsolePanel::Name, bottom);
			ImGui::DockBuilderFinish(space);
		}
		ImGui::DockSpaceOverViewport(space);
	}
}

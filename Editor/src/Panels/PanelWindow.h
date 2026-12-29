// Editor/src/Panels/PanelWindow.h
// Chapter 71g: Game View — a panel that can fill the whole window.

#pragma once

#include <imgui.h>

#include <string>

namespace Editor
{
	/** A panel that fills the window is another window for ImGui, so the one in the layout keeps its place. */
	inline std::string GetWindowName(const char* name, bool isWhole)
	{
		return isWhole ? std::string(name) + "###Whole " + name : name;
	}

	/** As ImGui::Begin(). */
	inline bool BeginPanel(const char* name, bool& isOpen, bool isWhole, ImGuiWindowFlags flags)
	{
		if (!isWhole) return ImGui::Begin(name, &isOpen, flags);
		const ImGuiViewport* window = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(window->WorkPos);
		ImGui::SetNextWindowSize(window->WorkSize);
		return ImGui::Begin(GetWindowName(name, true).c_str(), nullptr, flags | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoBringToFrontOnFocus);
	}
}

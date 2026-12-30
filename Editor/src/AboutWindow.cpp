// Editor/src/AboutWindow.cpp

#define IMGUI_DEFINE_MATH_OPERATORS  // For * with ImVec2
#include "AboutWindow.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>

#include <imgui.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

namespace Editor
{
	using VizEngine::Engine;
	using VizEngine::Paths;

	static constexpr const char* s_Title = "About VizPsyche";
	static constexpr const char* s_Book = "https://github.com/altpsyche/vis-psyche-docs/blob/main/chapters/INDEX.md";
	static constexpr const char* s_Problems = "https://github.com/altpsyche/vis-psyche/issues";

	static void OpenAddress(const char* address) { ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), address); }

	void AboutWindow::AddCommands(std::vector<Command>& commands)
	{
		commands.push_back({ "Help", "The Book", "F1", [] { OpenAddress(s_Book); } });
		commands.push_back({ "Help", "Report a Problem", "", [] { OpenAddress(s_Problems); } });
		commands.push_back({ "Help", "About VizPsyche", "", [this] { Open(); } });
	}

	void AboutWindow::Open()
	{
		m_WantsOpen = true;
		m_Report = GetSystemReport(Engine::Get().GetGraphicsCard(), Engine::Get().GetGraphicsDriver());
		std::ifstream stream(Paths::Resolve("resources/licenses.txt"), std::ios::binary);
		m_Licenses = SplitLicenses(std::string(std::istreambuf_iterator<char>(stream), {}));
		m_License = 0;

		// The fonts are only in the editor, so games do not need their licenses
		std::error_code error;
		for (const auto& entry : std::filesystem::directory_iterator(Paths::Resolve("resources/editor/fonts"), error))
		{
			const std::string name = Paths::ToUtf8(entry.path().stem());
			if (entry.path().extension() != ".txt") continue;
			std::ifstream font(entry.path(), std::ios::binary);
			m_Licenses.push_back({ "Font " + name.substr(0, name.find('-')), std::string(std::istreambuf_iterator<char>(font), {}) });
		}
	}

	void AboutWindow::Draw()
	{
		if (std::exchange(m_WantsOpen, false)) ImGui::OpenPopup(s_Title);
		const float letter = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(60.0f, 40.0f) * letter, ImGuiCond_Appearing);
		bool isOpen = true;
		if (!ImGui::BeginPopupModal(s_Title, &isOpen, ImGuiWindowFlags_NoSavedSettings)) return;

		ImGui::PushFont(nullptr, 1.8f * ImGui::GetStyle().FontSizeBase);
		ImGui::TextUnformatted("VizPsyche " VP_ENGINE_VERSION);
		ImGui::PopFont();
		ImGui::TextDisabled("An engine that you can build yourself, and a book that explains it");
		ImGui::Spacing();
		if (ImGui::Button("The Book")) OpenAddress(s_Book);
		ImGui::SameLine();
		if (ImGui::Button("Report a Problem")) OpenAddress(s_Problems);
		ImGui::SetItemTooltip("%s", s_Problems);

		ImGui::SeparatorText("This Computer");
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextUnformatted(m_Report.c_str());
		ImGui::PopTextWrapPos();
		if (ImGui::Button("Copy")) ImGui::SetClipboardText(m_Report.c_str());
		ImGui::SetItemTooltip("For a report of a problem. It names no person and no folder");

		ImGui::SeparatorText("Licenses");
		if (ImGui::BeginChild("Names", ImVec2(18.0f * letter, 0.0f), ImGuiChildFlags_Borders))
			for (size_t i = 0; i < m_Licenses.size(); i++)
				if (ImGui::Selectable(m_Licenses[i].Name.c_str(), i == m_License)) m_License = i;
		ImGui::EndChild();
		ImGui::SameLine();
		ImGui::PushID(static_cast<int>(m_License));  // Each text begins at its top
		if (ImGui::BeginChild("Text", ImVec2(), ImGuiChildFlags_Borders) && m_License < m_Licenses.size())
		{
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextUnformatted(m_Licenses[m_License].Text.c_str());
			ImGui::PopTextWrapPos();
		}
		ImGui::EndChild();
		ImGui::PopID();

		if (!ImGui::IsWindowAppearing() && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) isOpen = false;
		if (!isOpen) ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}

// Editor/src/SceneFiles.cpp

#include "SceneFiles.h"

#include "Core/NamedFiles.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/UIManager.h>

#include <algorithm>
#include <utility>

namespace Editor
{
	using VizEngine::Engine;

	static VizEngine::SceneRuntime& GetRuntime() { return Engine::Get().GetSceneRuntime(); }

	SceneFiles::SceneFiles() : m_Document(GetRuntime()) {}

	void SceneFiles::AddCommands(std::vector<Command>& commands)
	{
		commands.push_back({ "File", "New Scene", "Ctrl+N", [this] { WhenSaved([this] { New(); }); } });
		commands.push_back({ "File", "Open Scene...", "Ctrl+O", [this] { Show(Popup::Open); } });
		commands.push_back({ "File", "Save Scene", "Ctrl+S", [this] { m_Next = {}; Save(); } });
		commands.push_back({ "File", "Save Scene As...", "Ctrl+Shift+S", [this] { m_Next = {}; Show(Popup::SaveAs); } });
	}

	void SceneFiles::OnSceneLoaded()
	{
		m_Opening.clear();
		m_Document.MarkSaved();
	}

	// ----- What the commands do -----

	void SceneFiles::New()
	{
		// Through a text, like every scene that has no file. The runtime loads it before the next frame
		VizEngine::Scene scene;
		MakeNewScene(scene);
		GetRuntime().RestoreScene(VizEngine::WriteSceneText(scene), "");
	}

	void SceneFiles::Open(const std::string& path)
	{
		m_Opening = path;
		GetRuntime().SwitchScene(path);
	}

	void SceneFiles::Save()
	{
		const std::string path = GetRuntime().GetScenePath();
		if (path.empty())
			Show(Popup::SaveAs);
		else
			SaveTo(path);
	}

	void SceneFiles::SaveTo(const std::string& path)
	{
		if (m_Document.Save(path))
		{
			RunNext();
			return;
		}
		m_Document.Compare();
		ShowMessage(m_Document.GetFault().empty() ? path + " cannot be written. The console says why."
			: "The scene cannot be saved: " + m_Document.GetFault() + ".");
	}

	void SceneFiles::WhenSaved(std::function<void()> next)
	{
		m_Next = std::move(next);
		m_Document.Compare();  // The mark can be half a second old, and that would be too late here
		if (m_Document.IsChanged())
			Show(Popup::Question);
		else
			RunNext();
	}

	void SceneFiles::RunNext()
	{
		// First out of the member, because it can ask for the next popup
		if (const auto next = std::exchange(m_Next, {})) next();
	}

	bool SceneFiles::CanQuit()
	{
		if (!m_CanQuit)
			WhenSaved([this] { m_CanQuit = true; Engine::Get().Quit(); });
		return m_CanQuit;
	}

	// ----- The popups -----

	void SceneFiles::Show(Popup popup)
	{
		m_Popup = popup;
		m_IsNew = true;
		m_Search.Clear();
		if (popup == Popup::Open)
			m_Paths = ListScenes();
		if (popup == Popup::SaveAs)
		{
			const std::string path = GetRuntime().GetScenePath();
			m_Paths = ListFolders();
			m_Folder = path.empty() ? "assets/scenes" : path.substr(0, path.rfind('/'));
			m_Name = path.empty() ? "" : m_Document.GetName();
		}
	}

	void SceneFiles::ShowMessage(const std::string& text)
	{
		m_Next = {};
		m_Message = text;
		Show(Popup::Message);
	}

	void SceneFiles::Draw(const Theme& theme, bool hasInput, bool isBusy)
	{
		// The runtime has tried it before this frame, and OnSceneLoaded() did not come
		if (!m_Opening.empty())
			ShowMessage(std::exchange(m_Opening, "") + " cannot be loaded. The console says why.");

		static const char* const titles[] = { "", "Open Scene", "Save Scene As", "Save the changes?", "Scene" };
		const Popup popup = m_Popup;
		const char* title = titles[static_cast<int>(popup)];

		// Not where a command asks for it: its menu closes at once, and the popup would go with it (Chapter 67d)
		if (std::exchange(m_IsNew, false))
			ImGui::OpenPopup(title);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (popup != Popup::None && ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
		{
			if (popup == Popup::Open) DrawOpen();
			if (popup == Popup::SaveAs) DrawSaveAs();
			if (popup == Popup::Question) DrawQuestion();
			if (popup == Popup::Message) DrawMessage();
			if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !m_IsNew)
			{
				m_Popup = Popup::None;
				m_Next = {};
			}

			// Done, or another one is next. That one opens in the next frame
			if (m_Popup == Popup::None || m_IsNew)
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}

		m_MayHaveChanged |= hasInput;
		if (m_MayHaveChanged && !isBusy && ImGui::GetTime() >= m_NextCompare)
		{
			m_Document.Compare();
			m_MayHaveChanged = false;
			m_NextCompare = ImGui::GetTime() + 0.5;
		}
		DrawName(theme);
	}

	void SceneFiles::DrawOpen()
	{
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		const float width = 30.0f * ImGui::GetFontSize();
		ImGui::SetNextItemWidth(width);
		const bool isEntered = ImGui::InputTextWithHint("##Search", "Search", m_Search.InputBuf, IM_ARRAYSIZE(m_Search.InputBuf), ImGuiInputTextFlags_EnterReturnsTrue);
		m_Search.Build();

		std::string chosen;
		if (ImGui::BeginChild("Scenes", ImVec2(width, 15.0f * ImGui::GetTextLineHeightWithSpacing()), ImGuiChildFlags_Borders))
		{
			for (const std::string& path : m_Paths)
			{
				if (!m_Search.PassFilter(path.c_str())) continue;
				const bool isFirst = isEntered && chosen.empty();  // Enter takes the first one of the list
				if (ImGui::Selectable(path.c_str(), path == GetRuntime().GetScenePath()) || isFirst)
					chosen = path;
			}
		}
		ImGui::EndChild();
		if (!chosen.empty())
		{
			m_Popup = Popup::None;
			WhenSaved([this, chosen] { Open(chosen); });
		}
		if (ImGui::Button("Cancel"))
			m_Popup = Popup::None;
	}

	void SceneFiles::DrawSaveAs()
	{
		ImGui::SetNextItemWidth(24.0f * ImGui::GetFontSize());
		if (ImGui::BeginCombo("Folder", m_Folder.c_str()))
		{
			for (const std::string& folder : m_Paths)
			{
				if (ImGui::Selectable(folder.c_str(), folder == m_Folder))
					m_Folder = folder;
			}
			ImGui::EndCombo();
		}
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(24.0f * ImGui::GetFontSize());
		Engine::Get().GetUIManager().InputText("Name", m_Name);

		const std::string path = m_Folder + "/" + m_Name + ".scene";
		const std::string fault = NamedFiles::CheckName(m_Name);
		std::error_code error;
		const bool exists = fault.empty() && std::filesystem::exists(VizEngine::Paths::Resolve(path), error);
		ImGui::TextDisabled("%s", exists ? "This scene is there already" : fault.c_str());

		// Enter does not replace a file. That needs the mouse
		ImGui::BeginDisabled(!fault.empty());
		const bool isDone = ImGui::Button(exists ? "Replace" : "Save")
			|| (fault.empty() && !exists && ImGui::IsKeyPressed(ImGuiKey_Enter, false));
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel");
		if (isDone || isCancelled)
			m_Popup = Popup::None;
		if (isDone)
			SaveTo(path);
		else if (isCancelled)
			m_Next = {};
	}

	void SceneFiles::DrawQuestion()
	{
		const std::string& fault = m_Document.GetFault();
		ImGui::Text("\"%s\" has changes that are not saved.", m_Document.GetName().c_str());
		if (!fault.empty())
			ImGui::Text("It cannot be saved: %s.", fault.c_str());
		ImGui::Spacing();

		// Each answer closes the popup. What follows can open another one
		ImGui::BeginDisabled(!fault.empty());
		if (ImGui::Button("Save"))
		{
			m_Popup = Popup::None;
			Save();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Don't Save"))
		{
			m_Popup = Popup::None;
			RunNext();
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
		{
			m_Popup = Popup::None;
			m_Next = {};
		}
	}

	void SceneFiles::DrawMessage()
	{
		ImGui::PushTextWrapPos(30.0f * ImGui::GetFontSize());
		ImGui::TextUnformatted(m_Message.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		if (ImGui::Button("OK") || ImGui::IsKeyPressed(ImGuiKey_Enter, false))
			m_Popup = Popup::None;
	}

	// ----- The name of the scene -----

	void SceneFiles::DrawName(const Theme& theme)
	{
		const std::string name = m_Document.GetName() + (m_Document.IsChanged() ? "*" : "");
		const std::string title = name + " - " + VizEngine::Paths::GetProjectName() + " - VizPsyche Editor";
		if (title != m_Title)
			Engine::Get().SetTitle(title);
		m_Title = title;

		// Also in the menu bar, because a window without a frame has no title
		if (!ImGui::BeginMainMenuBar()) return;
		const std::string& fault = m_Document.GetFault();
		const std::string text = fault.empty() ? name : name + " (cannot be saved)";
		const float place = ImGui::GetWindowWidth() - ImGui::CalcTextSize(text.c_str()).x - ImGui::GetFontSize();
		ImGui::SetCursorPosX(std::max(place, ImGui::GetCursorPosX()));  // Not over the menus of a narrow window
		const glm::vec3& color = fault.empty() ? theme.DimText : theme.Warning;
		ImGui::TextColored(ImVec4(color.x, color.y, color.z, 1.0f), "%s", text.c_str());
		if (!fault.empty())
			ImGui::SetItemTooltip("%s", fault.c_str());
		ImGui::EndMainMenuBar();
	}
}

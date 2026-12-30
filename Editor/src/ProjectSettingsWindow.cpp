// Editor/src/ProjectSettingsWindow.cpp

#include "ProjectSettingsWindow.h"
#include "Core/ProjectList.h"
#include "StartScreen.h"
#include "Panels/AssetDrag.h"
#include "Panels/FieldWidgets.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Settings.h>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>  // std::string

#include <algorithm>
#include <utility>

namespace Editor
{
	using VizEngine::Paths;
	using VizEngine::ProjectSettings;
	using VizEngine::ProjectWindow;
	using VizEngine::WindowSettings;

	ProjectSettingsWindow::ProjectSettingsWindow()
		: m_Document(Paths::GetProjectFile(), m_History)
	{
		ProjectSettings& project = m_Document.Settings;
		m_File.AddGroup("General", project)
			.Field("Name", &ProjectSettings::Name).Help("In the list of projects, and in the title of the window if it has no other one")
			.Field("First Scene", &ProjectSettings::StartScene).Help("Where the game starts. The editor opens it too")
			.Field("Icon", &ProjectSettings::Icon).Help("A square picture for the window. On Wayland, the system does not show it")
			.Field("User Folder", &ProjectSettings::UserFolder).Help("For the settings and the log of the player. Empty: the name of the project. After a release, leave it as it is");
		const VizEngine::FieldRange sizes{ static_cast<float>(WindowSettings::MinSize), static_cast<float>(WindowSettings::MaxSize), 1.0f };
		m_File.AddGroup("Window", project.Window)
			.Field("Title", &ProjectWindow::Title).Help("Empty: the name of the project")
			.Field("Width", &ProjectWindow::Width, sizes).Help("Until the player changes the size of the window")
			.Field("Height", &ProjectWindow::Height, sizes)
			.Choice("Start As", &ProjectWindow::Mode, { "Window", "Maximized", "Fullscreen" }).Help("With Alt+Enter, the player goes to fullscreen and back")
			.Field("Can Be Resized", &ProjectWindow::Resizable).Help("By the player, with the mouse")
			.Field("VSync", &ProjectWindow::VSync).Help("Wait for the screen, so that no picture is torn");
		// Chapter 73b
		m_File.AddGroup("Actions", nullptr);
		m_Panel.AddPart("Actions", "Actions input keys mouse gamepad", [this]
		{
			m_ShowsActions = true;
			m_Actions.Draw(*m_Theme);
		});
		m_Panel.DrawOwn = [this](const VizEngine::ComponentField& field) { return DrawField(field); };
		m_Panel.AddPart("General", "User Folder settings log", [this] { DrawFolder(); });
		Take();
	}

	// The defaults are those of a new project. A name has no default, so it is its own
	void ProjectSettingsWindow::Take()
	{
		const ProjectSettings current = std::exchange(m_Document.Settings, {});
		m_Document.Settings.Name = current.Name;
		m_File.Load();
		m_Document.Settings = current;
	}

	void ProjectSettingsWindow::AddCommands(std::vector<Command>& commands)
	{
		commands.push_back({ "File", "Project Settings...", "Ctrl+Shift+Comma", [this] { m_IsOpen = true; } });
	}

	void ProjectSettingsWindow::ShareCommands(std::vector<Command>& commands)
	{
		const auto share = [&](const std::string& name, std::function<std::string()> run, std::function<bool()> isPossible)
		{
			const auto command = std::find_if(commands.begin(), commands.end(), [&](const Command& each) { return each.Menu == "Edit" && each.Name == name; });
			command->Run = [this, run, other = command->Run]
			{
				if (!m_HasFocus) return other();
				m_Fault = run();
				m_Document.Read();
				m_Actions.Read();  // Chapter 73b
				Take();
				FindShared();
			};
			command->IsPossible = [this, isPossible, other = command->IsPossible] { return m_HasFocus ? isPossible() : other(); };
			command->Label = [this, name, other = command->Label] { return m_HasFocus ? name + " in the Project Settings" : other(); };
		};
		share("Undo", [this] { return m_History.Undo(); }, [this] { return m_History.CanUndo(); });
		share("Redo", [this] { return m_History.Redo(); }, [this] { return m_History.CanRedo(); });
	}

	void ProjectSettingsWindow::SetStartScene(const std::string& path)
	{
		m_Document.Settings.StartScene = path;
		Save();
	}

	void ProjectSettingsWindow::TakeChange()
	{
		m_Document.TakeChange();
		Take();
	}

	void ProjectSettingsWindow::Save()
	{
		const std::string name = Paths::GetProjectName();
		m_Fault = m_Document.Save();
		Take();
		FindShared();
		if (Paths::GetProjectName() != name) OnRenamed();
	}

	void ProjectSettingsWindow::FindShared()
	{
		ProjectList projects{ GetProjectListFile() };
		projects.Load();
		std::vector<std::string> files;
		for (const KnownProject& project : projects.Get()) files.push_back(project.File);
		m_Shared = FindSharedFolders(Paths::ToUtf8(Paths::GetProjectFile().generic_u8string()), m_Document.Settings, files);
	}

	void ProjectSettingsWindow::Draw(const Theme& theme)
	{
		if (ImGui::GetTime() >= m_NextLook)
		{
			m_NextLook = ImGui::GetTime() + 0.5;
			// Not while somebody types, or the text would be gone
			if (!m_Document.IsChanged() && m_Document.Update()) Take();
		}
		if (m_IsOpen && !std::exchange(m_WasOpen, m_IsOpen)) FindShared();
		m_WasOpen = m_IsOpen;

		m_Theme = &theme;
		m_ShowsActions = false;
		m_Panel.Draw(m_IsOpen, m_File, theme);
		if (const std::string fault = m_Actions.Update(m_ShowsActions); !fault.empty()) m_Fault = fault;  // Chapter 73b
		m_HasFocus = m_Panel.HasFocus();
		if (m_Document.IsChanged() && !ImGui::IsAnyItemActive()) Save();
	}

	bool ProjectSettingsWindow::DrawField(const VizEngine::ComponentField& field)
	{
		if (field.Name == "First Scene") DrawAssetField(m_Document.Settings.StartScene, AssetKind::Scene);
		else if (field.Name == "Icon") DrawAssetField(m_Document.Settings.Icon, AssetKind::Texture);
		else if (field.Name == "User Folder") DrawText(m_Document.Settings.UserFolder);
		else if (field.Name == "Title") DrawText(m_Document.Settings.Window.Title);
		else return false;
		if (!field.Help.empty()) ImGui::SetItemTooltip("%s", field.Help.c_str());
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::TextUnformatted(field.Name.c_str());
		return true;
	}

	// Empty means the name, so it stands there
	void ProjectSettingsWindow::DrawText(std::string& text)
	{
		ImGui::InputTextWithHint("##Text", m_Document.Settings.Name.c_str(), &text);
	}

	void ProjectSettingsWindow::DrawAssetField(std::string& path, AssetKind kind)
	{
		const float width = ImGui::CalcItemWidth();
		std::string preview = path.empty() ? "None" : path.substr(path.rfind('/') + 1);
		std::error_code error;
		if (!path.empty() && !std::filesystem::exists(Paths::Resolve(path), error)) preview += " (missing)";
		preview = FitEnd(preview, width - ImGui::GetFrameHeight() - 2.0f * ImGui::GetStyle().FramePadding.x);
		ImGui::SetNextItemWidth(width);
		const bool isChosen = m_Picker.Draw(kind == AssetKind::Scene ? "##Scene" : "##Icon", preview, [kind]
		{
			std::vector<PickerItem> items = { { "None" } };
			for (const std::string& file : ListProject().Files)
			{
				if (GetAssetKind(file) != kind) continue;
				const size_t name = file.rfind('/') + 1;
				items.push_back({ file.substr(name), file.substr(0, name) });
				items.back().Asset = file;
			}
			return items;
		});
		if (const auto dropped = TakeAssets(kind); !dropped.empty()) path = dropped.front();
		if (isChosen) path = m_Picker.GetChosen().Asset;
	}

	// Below the fields of the page
	void ProjectSettingsWindow::DrawFolder()
	{
		const auto toColor = [](const glm::vec3& color) { return ImVec4(color.r, color.g, color.b, 1.0f); };
		if (!m_Fault.empty()) ImGui::TextColored(toColor(m_Theme->Error), "%s", m_Fault.c_str());

		// The one of the editor is next to it (Chapter 67b)
		ImGui::Spacing();
		const std::filesystem::path editor = Paths::GetUserFile("").parent_path();
		const std::string name = m_Document.Settings.GetUserFolder();
		const std::filesystem::path folder = editor.parent_path() / std::u8string(name.begin(), name.end());
		std::error_code error;
		const bool isThere = std::filesystem::is_directory(folder, error);
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextDisabled("Files of the player: %s%s", Paths::ToUtf8(folder).c_str(), isThere ? "" : " (not there yet)");
		for (const std::string& other : m_Shared)
			ImGui::TextColored(toColor(m_Theme->Warning), "The project %s has the same folder. Both games then share their settings. Choose another one.", other.c_str());
		ImGui::PopTextWrapPos();
		ImGui::BeginDisabled(!isThere);
		if (ImGui::Button("Show the Folder"))
			ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), Paths::ToUtf8(folder).c_str());
		ImGui::EndDisabled();
	}
}

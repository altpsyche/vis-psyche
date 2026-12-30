// Editor/src/FileCommands.cpp

#include "FileCommands.h"
#include "Core/MaterialEditing.h"
#include "Core/SceneDocument.h"
#include "Core/TextureSets.h"
#include "Panels/AssetDrag.h"

#include <VizEngine/Core/Material.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Log.h>

#include <imgui.h>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static std::string GetName(const std::string& path) { return path.substr(path.rfind('/') + 1); }

	FileCommands::FileCommands(SceneFiles& scenes, AssetPanel& assets, const Visibility& visibility)
		: m_Scenes(scenes), m_Assets(assets), m_Visibility(visibility)
	{
		m_Assets.RenameFile = [this](const std::string& path, const std::string& name) { Rename(path, name); };
		m_Assets.MoveFiles = [this](const std::vector<std::string>& paths, const std::string& folder) { Move(paths, folder); };
		m_Assets.UseAnotherFile = [this](const std::string& path) { Delete({ path }); };
		m_Assets.Uses = &m_Watch.Get();
		m_Assets.DrawFileMenu = [this](const std::vector<std::string>& paths, const std::string& folder) { DrawMenu(paths, folder); };
	}

	void FileCommands::ShareCommands(std::vector<Command>& commands)
	{
		m_Commands = &commands;
		const auto share = [&](const std::string& name, std::function<void(const std::vector<std::string>&)> run, bool isForOne)
		{
			const auto command = std::find_if(commands.begin(), commands.end(), [&](const Command& each) { return each.Menu == "Edit" && each.Name == name; });
			command->Run = [this, run, other = command->Run] { if (m_Assets.HasFocus()) run(m_Assets.GetSelectedFiles()); else other(); };
			command->IsPossible = [this, name, isForOne, other = command->IsPossible]
			{
				if (!m_Assets.HasFocus()) return !other || other();
				const size_t count = m_Assets.GetSelectedFiles().size();
				const bool isThere = !m_Assets.ShowsMissing() || name == "Delete";  // Then it asks for another file
				return m_CanChange && isThere && count > 0 && (count == 1 || !isForOne);
			};
			command->Label = [this, name]
			{
				if (!m_Assets.HasFocus()) return name;
				const std::vector<std::string> paths = m_Assets.GetSelectedFiles();
				return paths.empty() ? name : name + " " + (paths.size() == 1 ? GetName(paths.front()) : std::to_string(paths.size()) + " files");
			};
		};
		share("Rename", [this](const auto& paths) { m_Assets.StartRenaming(paths.front()); }, true);
		share("Duplicate", [this](const auto& paths) { Duplicate(paths); }, false);
		share("Delete", [this](const auto& paths) { Delete(paths); }, false);
	}

	// ----- What the user can do -----

	void FileCommands::NewFolder(const std::string& folder)
	{
		const std::string path = FindFreeName(folder + "/new folder");
		std::error_code error;
		if (!fs::create_directory(Paths::Resolve(path), error))
		{
			m_Scenes.ShowMessage(path + " cannot be created: " + error.message());
			return;
		}
		m_Assets.StartRenaming(path);
	}

	// ----- New files (Chapter 72h). They are made where the user looks, and get their names afterwards -----

	void FileCommands::NewMaterial(const std::string& folder, const std::vector<std::string>& pictures)
	{
		std::vector<std::string> leftOut, made;
		std::vector<TextureSet> sets = FindTextureSets(pictures, leftOut);
		if (pictures.empty())
			sets.emplace_back();
		for (const TextureSet& set : sets)
		{
			const std::string path = FindFreeName(folder + "/" + set.Name + ".material");
			if (SaveNewMaterial(MakeMaterial(set), path)) made.push_back(path);
		}

		if (made.size() < sets.size())
			m_Scenes.ShowMessage("Not every material could be written. The console says why.");
		else if (!leftOut.empty())
		{
			std::string text = "These pictures have no place in a material:";
			for (const std::string& id : leftOut) text += "\n" + GetName(id);
			m_Scenes.ShowMessage(text);
		}
		if (made.empty()) return;
		if (made.size() == 1 && leftOut.empty())
			m_Assets.StartRenaming(made.front());
		else
		{
			m_Assets.Refresh();
			m_Assets.Show(made.front());
		}
		m_Assets.ShowMaterials(made);  // In the inspector (Chapter 72g)
	}

	void FileCommands::NewScene(const std::string& folder)
	{
		const std::string path = FindFreeName(folder + "/new scene.scene");
		VizEngine::Scene scene;
		MakeNewScene(scene);
		if (VizEngine::SaveScene(Paths::Resolve(path), scene))
			m_Assets.StartRenaming(path);
		else
			m_Scenes.ShowMessage(path + " cannot be written. The console says why.");
	}

	void FileCommands::Duplicate(const std::vector<std::string>& paths)
	{
		std::string last;
		for (const std::string& path : paths)
		{
			const std::string other = FindFreeName(path);
			std::error_code error;
			fs::copy(Paths::Resolve(path), Paths::Resolve(other), fs::copy_options::recursive, error);
			if (error) m_Scenes.ShowMessage(path + " cannot be copied: " + error.message());
			else last = other;
		}
		if (last.empty()) return;
		m_Assets.Refresh();
		m_Assets.Show(last);
	}

	void FileCommands::Rename(const std::string& path, const std::string& name)
	{
		if (const std::string fault = CheckFileName(name); !fault.empty())
			m_Scenes.ShowMessage("\"" + name + "\" cannot be a name. " + fault + ".");
		else
			Ask({ { path, GetFolder(path) + "/" + name } });
	}

	void FileCommands::Move(const std::vector<std::string>& paths, const std::string& folder)
	{
		NewNames names;
		for (const std::string& path : paths)
			if (GetFolder(path) != folder) names[path] = folder + "/" + GetName(path);
		if (!names.empty()) Ask(names);
	}

	// Only if other files have to be written
	void FileCommands::Ask(const NewNames& names)
	{
		const FileChange change = PlanChange(names, true);
		if (!change.Fault.empty())
		{
			m_Scenes.ShowMessage(change.Fault + ".");
			return;
		}
		m_Names = names;
		m_Users.clear();
		for (const FileChange::Text& text : change.Texts) m_Users.insert(text.User);
		m_Code.clear();
		const ProjectUses uses = UserSearch().Look(ListProject(), {});
		for (const auto& [path, other] : names)
			for (const CodeLine& line : uses.GetCode(path)) m_Code.push_back(line);

		if (Options.Ask && (!m_Users.empty() || !m_Code.empty()))
		{
			m_Question = Question::Rename;
			m_IsNew = true;
			return;
		}
		for (const CodeLine& line : m_Code)
			VP_WARN("{}:{} still uses the old name", line.File, line.Line);
		Change(names, true);
	}

	void FileCommands::Delete(const std::vector<std::string>& paths)
	{
		std::error_code error;
		const bool isMissing = !fs::exists(fs::symlink_status(Paths::Resolve(paths.front()), error));
		m_Question = isMissing ? Question::Replace : Question::Delete;
		m_IsNew = true;
		m_Deleted = paths;
		m_Other.clear();
		m_Fault.clear();

		// The answer of the thread can be a second old
		const ProjectUses uses = UserSearch().Look(ListProject(), m_Scenes.GetUnsaved());
		m_Users.clear();
		m_Code.clear();
		const auto isDeleted = [&](const std::string& user) { return std::any_of(paths.begin(), paths.end(), [&](const std::string& path) { return user == path || user.starts_with(path + "/"); }); };
		for (const std::string& path : paths)
		{
			for (const std::string& user : uses.GetUsers(path))
				if (!isDeleted(user)) m_Users.insert(user);
			for (const CodeLine& line : uses.GetCode(path)) m_Code.push_back(line);
		}
	}

	// ----- After the question -----

	void FileCommands::Change(const NewNames& names, bool isMove)
	{
		const std::string fault = m_Scenes.ChangeFiles(names, isMove);
		if (!fault.empty()) m_Scenes.ShowMessage(fault);
		if (isMove) Follow(names);
		m_Assets.Refresh();
	}

	void FileCommands::DeleteNow()
	{
		const NewNames others = m_Other.empty() ? NewNames() : NewNames{ { m_Deleted.front(), m_Other } };
		if (const std::string fault = m_Scenes.DeleteFiles(m_Deleted, others); !fault.empty()) m_Scenes.ShowMessage(fault);
		m_Assets.Refresh();
	}

	// What the user has set for a file belongs to its new name
	void FileCommands::Follow(const NewNames& names)
	{
		std::error_code error;
		NewNames done;  // Without those that could not be moved
		for (const auto& [path, other] : names)
			if (fs::exists(Paths::Resolve(other), error)) done[path] = other;
		for (const std::string& path : m_Assets.GetFiles().Files)
		{
			const std::string other = GetNewName(path, done);
			if (other == path || GetAssetKind(path) != AssetKind::Scene) continue;
			ViewportPanel::RenameScene(path, other);
			m_Visibility.Rename(path, other);
		}
		m_Assets.Rename(done);
		OnRenamed(done);  // Chapter 72f
		m_Shown = GetNewName(m_Shown, done);
	}

	// ----- What the user sees -----

	// The user can change them
	std::string FileCommands::GetKeys(const std::string& name) const
	{
		const auto command = std::find_if(m_Commands->begin(), m_Commands->end(), [&](const Command& each) { return each.Menu == "Edit" && each.Name == name; });
		return command != m_Commands->end() ? command->Keys : "";
	}

	void FileCommands::DrawMenu(const std::vector<std::string>& paths, const std::string& folder)
	{
		ImGui::Separator();
		if (ImGui::MenuItem("New Folder", nullptr, false, m_CanChange)) NewFolder(folder);
		// Chapter 72h
		std::vector<std::string> pictures = paths;
		std::erase_if(pictures, [](const std::string& path) { return GetAssetKind(path) != AssetKind::Texture; });
		const std::string material = pictures.empty() ? "New Material" : pictures.size() == 1 ? "New Material from This Picture" : "New Material from " + std::to_string(pictures.size()) + " Pictures";
		if (ImGui::MenuItem(material.c_str(), nullptr, false, m_CanChange)) NewMaterial(folder, pictures);
		if (ImGui::MenuItem("New Scene", nullptr, false, m_CanChange)) NewScene(folder);
		if (ImGui::MenuItem("Import...", nullptr, false, m_CanChange)) Import(folder);  // Chapter 72f
		if (!paths.empty())
		{
			ImGui::Separator();  // Chapter 72h
			if (ImGui::MenuItem("Rename", GetKeys("Rename").c_str(), false, m_CanChange && paths.size() == 1)) m_Assets.StartRenaming(paths.front());
			if (ImGui::MenuItem("Duplicate", GetKeys("Duplicate").c_str(), false, m_CanChange)) Duplicate(paths);
			if (ImGui::MenuItem("Delete", GetKeys("Delete").c_str(), false, m_CanChange)) Delete(paths);
			// Chapter 72f
			const std::string source = GetSource(paths.front());
			const bool isKnown = std::any_of(paths.begin(), paths.end(), [this](const std::string& path) { return !GetSource(path).empty(); });
			if (ImGui::MenuItem("Import Again", nullptr, false, m_CanChange && isKnown)) ImportAgain(paths);
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
				ImGui::SetTooltip("%s", !isKnown ? "This file was not imported on this computer" : paths.size() == 1 ? source.c_str() : "All of them that were imported");
			ImGui::Separator();
			// Chapter 73
			if (paths.size() == 1 && GetAssetKind(paths.front()) == AssetKind::Scene)
			{
				const bool isFirst = Paths::GetStartScene() == paths.front();
				if (ImGui::MenuItem("First Scene of the Project", nullptr, isFirst, m_CanChange && !isFirst)) SetStartScene(paths.front());
			}
			if (ImGui::MenuItem("Who Uses This?", nullptr, false, paths.size() == 1)) m_Shown = paths.front();
		}
		if (ImGui::MenuItem("Show in the File Manager"))
		{
			const std::string path = paths.empty() ? folder : GetFolder(paths.front());
			ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), Paths::ToUtf8(Paths::Resolve(path)).c_str());
		}
	}

	void FileCommands::Draw(bool canChange, const Theme& theme)
	{
		m_CanChange = canChange;
		if (m_Assets.IsVisible() || !m_Shown.empty())
		{
			if (m_Watch.Update(ImGui::GetTime(), m_Assets.GetFiles(), [this] { return m_Scenes.GetUnsaved(); }))
				m_Assets.OnNewUses();
		}
		m_Assets.ShowsCode = Options.ShowCode;
		DrawQuestion(theme);
		DrawUsers(theme);
	}

	void FileCommands::DrawList(const std::set<std::string>& users, const std::vector<CodeLine>& code, const Theme& theme, bool canShow)
	{
		const size_t lines = std::clamp<size_t>(users.size() + code.size(), 1, 10);
		const float height = static_cast<float>(lines) * ImGui::GetTextLineHeightWithSpacing() + 2.0f * ImGui::GetStyle().WindowPadding.y;
		if (ImGui::BeginChild("Users", ImVec2(34.0f * ImGui::GetFontSize(), canShow ? 0.0f : height), canShow ? ImGuiChildFlags_None : ImGuiChildFlags_Borders))
		{
			for (const std::string& user : users)
			{
				ImGui::TextDisabled("%s", GetIcon(GetAssetKind(user)));
				ImGui::SameLine(2.0f * ImGui::GetFontSize());
				if (!canShow || !user.starts_with("assets/")) ImGui::TextUnformatted(user.c_str());
				else if (ImGui::Selectable(user.c_str())) m_Assets.Show(user);
			}
			for (const CodeLine& line : code)
				ImGui::TextColored(ImVec4(theme.Warning.r, theme.Warning.g, theme.Warning.b, 1.0f), "%s:%d", line.File.c_str(), line.Line);
		}
		ImGui::EndChild();
	}

	void FileCommands::DrawUsers(const Theme& theme)
	{
		if (m_Shown.empty()) return;
		bool isOpen = true;
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(34.0f * ImGui::GetFontSize(), 18.0f * ImGui::GetFontSize()), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Who Uses This?", &isOpen, ImGuiWindowFlags_NoDocking))
		{
			ImGui::TextUnformatted(m_Shown.c_str());
			const std::set<std::string> users = m_Watch.Get().GetUsers(m_Shown);
			const std::vector<CodeLine> code = Options.ShowCode ? m_Watch.Get().GetCode(m_Shown) : std::vector<CodeLine>();
			ImGui::TextDisabled(users.empty() && code.empty() ? "Nobody names this file. Code can still put its name together." : "Used by");
			ImGui::Separator();
			DrawList(users, code, theme, true);
		}
		ImGui::End();
		if (!isOpen) m_Shown.clear();
	}

	void FileCommands::DrawQuestion(const Theme& theme)
	{
		if (m_Question == Question::None) return;
		// The question about entities is called "Delete?", and popups with the same title are one popup
		const char* title = m_Question == Question::Rename ? "Change other files?" : m_Question == Question::Delete ? "Move into the trash?" : "Use another file?";
		if (std::exchange(m_IsNew, false)) ImGui::OpenPopup(title);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
		{
			m_Question = Question::None;
			return;
		}
		const ImVec4 warning(theme.Warning.r, theme.Warning.g, theme.Warning.b, 1.0f);
		const std::vector<CodeLine> code = Options.ShowCode ? m_Code : std::vector<CodeLine>();
		const bool isRename = m_Question == Question::Rename;
		if (isRename && m_Names.size() == 1)
			ImGui::Text("%s\nbecomes %s", m_Names.begin()->first.c_str(), m_Names.begin()->second.c_str());
		else if (isRename)
			ImGui::Text("%zu files and folders move to %s", m_Names.size(), GetFolder(m_Names.begin()->second).c_str());
		else if (m_Question == Question::Delete && m_Deleted.size() == 1)
			ImGui::Text("%s goes into the trash.", m_Deleted.front().c_str());
		else if (m_Question == Question::Delete)
			ImGui::Text("%zu files and folders go into the trash.", m_Deleted.size());
		else
			ImGui::Text("There is no file %s", m_Deleted.front().c_str());

		if (!m_Users.empty() || !code.empty())
		{
			ImGui::TextUnformatted(isRename ? "These files get the new name inside. Undo does not take that back." : "It is used by");
			DrawList(m_Users, code, theme, false);
		}
		if (!code.empty())
			ImGui::TextColored(warning, "The editor does not change code. You have to do that.");

		// Everybody can use another one of the same kind
		const AssetKind kind = isRename ? AssetKind::Folder : GetAssetKind(m_Deleted.front());
		if (!isRename && m_Deleted.size() == 1 && !m_Users.empty() && kind != AssetKind::Other)
		{
			ImGui::SetNextItemWidth(24.0f * ImGui::GetFontSize());
			const auto list = [&]
			{
				std::vector<PickerItem> items;
				for (const std::string& path : ListProject().Files)
					if (GetAssetKind(path) == kind && path != m_Deleted.front()) items.push_back({ GetName(path), GetFolder(path) + "/", GetIcon(kind) });
				return items;
			};
			if (m_Picker.Draw("Instead", m_Other.empty() ? "Nothing" : m_Other, list))
			{
				m_Other = m_Picker.GetChosen().Folder + m_Picker.GetChosen().Name;
				m_Fault = PlanChange({ { m_Deleted.front(), m_Other } }, false).Fault;
			}
			if (!m_Fault.empty()) ImGui::TextColored(warning, "%s", m_Fault.c_str());
			else if (m_Other.empty()) ImGui::TextDisabled("Without another file, they show that something is missing.");
			else if (kind == AssetKind::Model) ImGui::TextDisabled("A part that the other model does not have becomes a pink cube.");
		}
		ImGui::Spacing();

		if (isRename)
		{
			bool isQuiet = !Options.Ask;
			if (ImGui::Checkbox("Do not ask again", &isQuiet)) Options.Ask = !isQuiet;
		}
		const bool canDo = m_Fault.empty() && (m_Question != Question::Replace || !m_Other.empty());
		ImGui::BeginDisabled(!canDo);
		const bool isDone = ImGui::Button(isRename ? "Change All" : m_Question == Question::Delete ? "Delete" : "Use It")
			|| (canDo && ImGui::IsKeyPressed(ImGuiKey_Enter, false) && ImGui::IsWindowFocused()
				&& !ImGui::IsWindowAppearing() && !ImGui::IsAnyItemFocused());  // Not the Enter that ended the name, and not that of another button
		ImGui::EndDisabled();
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && ImGui::IsWindowFocused());
		if (isDone || isCancelled) ImGui::CloseCurrentPopup();
		ImGui::EndPopup();

		if (isDone && isRename) Change(m_Names, true);
		else if (isDone && m_Question == Question::Delete) DeleteNow();
		else if (isDone) Change({ { m_Deleted.front(), m_Other } }, false);
	}

	void FileCommands::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Changing Files", Options)
			.Field("Ask Before Changing Other Files", &FileOptions::Ask).Help("When you rename or move a file that others name")
			.Field("Look into the Code", &FileOptions::ShowCode).Help("Show lines of the game that name the file");
	}
}

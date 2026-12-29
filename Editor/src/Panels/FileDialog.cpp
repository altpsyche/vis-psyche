// Editor/src/Panels/FileDialog.cpp

#include "FileDialog.h"
#include "AssetDrag.h"
#include "Core/AssetList.h"
#include "Icons.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/UIManager.h>

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static std::string GetAbove(const std::string& folder)
	{
		return Paths::ToUtf8(fs::path(Paths::Resolve(folder)).parent_path().generic_u8string());
	}

	static std::string FormatTime(fs::file_time_type time)
	{
		// The clock of files has another beginning
		const auto now = std::chrono::system_clock::now() + std::chrono::duration_cast<std::chrono::system_clock::duration>(time - fs::file_time_type::clock::now());
		const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
		char text[32] = "";
		std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", std::localtime(&seconds));
		return text;
	}

	void FileDialog::Describe(VizEngine::FieldFile& file, Kept& kept)
	{
		file.AddGroup("File Dialog", kept)
			.Field("Folder", &Kept::Folder)
			.Field("Last Folders", &Kept::Last)
			.Field("Show Hidden Files", &Kept::ShowHidden);
	}

	void FileDialog::Open(const std::string& title, const std::string& button, std::vector<Kind> kinds)
	{
		m_Title = title;
		m_Button = button;
		m_Kinds = std::move(kinds);
		m_Kind = 0;
		m_WantsFolder = false;
		m_IsOpen = m_IsNew = true;
		m_Search.clear();
		m_Places = ListPlaces();

		m_Kept = {};
		VizEngine::FieldFile file(m_File);
		Describe(file, m_Kept);
		file.Read();
		std::error_code error;
		std::erase_if(m_Kept.Last, [&](const std::string& folder) { return !fs::is_directory(Paths::Resolve(folder), error); });
		const bool isThere = !m_Kept.Folder.empty() && fs::is_directory(Paths::Resolve(m_Kept.Folder), error);
		Go(isThere || m_Places.empty() ? m_Kept.Folder : m_Places.front().Path);
	}

	// Chapter 72i
	void FileDialog::OpenForFolder(const std::string& title, const std::string& button, const std::string& folder)
	{
		Open(title, button, { { "Folders", {} } });
		m_WantsFolder = true;
		std::error_code error;
		if (!folder.empty() && fs::is_directory(Paths::Resolve(folder), error)) Go(folder);
	}

	void FileDialog::Go(const std::string& folder)
	{
		m_Kept.Folder = m_Typed = folder;
		m_Search.clear();
		m_Selected.clear();
		m_Contents = {};
		m_Visible.clear();
		m_IsListOld = true;  // Read() begins as soon as the last folder is there
	}

	// In a thread. The drive of another computer may not answer at all
	void FileDialog::Read()
	{
		if (m_Reading.valid())
		{
			if (m_Reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
			FolderContents contents = m_Reading.get();
			if (contents.Folder == m_Kept.Folder)
			{
				m_Contents = std::move(contents);
				if (!m_Above.empty()) m_Selected = { std::exchange(m_Above, "") };
				Filter();
			}
		}
		if (std::exchange(m_IsListOld, false))
			m_Reading = std::async(std::launch::async, [folder = m_Kept.Folder] { return ReadFolder(folder); });
	}

	void FileDialog::Filter()
	{
		SortEntries(m_Contents.Entries, m_Order, m_IsBackwards);
		m_Visible.clear();
		const ImGuiTextFilter search(m_Search.c_str());
		for (const FolderEntry& entry : m_Contents.Entries)
		{
			const auto& isPossible = m_Kinds[m_Kind].IsPossible;
			if ((m_WantsFolder && !entry.IsFolder) || (!m_Kept.ShowHidden && entry.IsHidden) || !search.PassFilter(entry.Name.c_str())) continue;
			if (entry.IsFolder || !isPossible || isPossible(entry.Name)) m_Visible.push_back(entry);
		}
		std::set<std::string> visible;
		for (const FolderEntry& entry : m_Visible)
			if (m_Selected.contains(entry.Path)) visible.insert(entry.Path);
		m_Selected = std::move(visible);
	}

	bool FileDialog::Draw(const Theme& theme)
	{
		if (!m_IsOpen) return false;
		if (std::exchange(m_IsNew, false)) ImGui::OpenPopup(m_Title.c_str());
		const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;
		const float letter = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(56.0f * letter, 0.9f * screen.x), std::min(36.0f * letter, 0.9f * screen.y)), ImGuiCond_Appearing);
		if (!ImGui::BeginPopupModal(m_Title.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings))
		{
			m_IsOpen = false;
			return false;
		}
		Read();
		DrawWay();

		const float bottom = 2.0f * ImGui::GetFrameHeightWithSpacing();
		if (ImGui::BeginChild("Places", ImVec2(12.0f * letter, -bottom), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX)) DrawPlaces();
		ImGui::EndChild();
		ImGui::SameLine();
		if (ImGui::BeginChild("Files", ImVec2(0.0f, -bottom), ImGuiChildFlags_Borders)) DrawEntries(theme);
		ImGui::EndChild();

		ImGui::SetNextItemWidth(20.0f * letter);
		if (ImGui::BeginCombo("##Kind", m_Kinds[m_Kind].Name.c_str()))
		{
			for (size_t i = 0; i < m_Kinds.size(); i++)
				if (ImGui::Selectable(m_Kinds[i].Name.c_str(), i == m_Kind)) m_Kind = i, Filter();
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		if (ImGui::Checkbox("Hidden Files", &m_Kept.ShowHidden)) Filter();
		if (m_Selected.size() > 1)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%zu selected", m_Selected.size());
		}

		m_Paths.clear();
		// Without a selection, the folder that is open is meant (Chapter 72i)
		const std::vector<std::string> chosen = m_Selected.empty() && m_WantsFolder ? std::vector{ m_Kept.Folder } : std::vector(m_Selected.begin(), m_Selected.end());
		ImGui::BeginDisabled(chosen.empty() || (m_WantsFolder && chosen.size() > 1));
		if (ImGui::Button(m_Button.c_str())) m_Next = [this, chosen] { Finish(chosen); };
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows));

		if (const auto next = std::exchange(m_Next, {})) next();
		if (isCancelled || !m_Paths.empty())
		{
			VizEngine::FieldFile file(m_File);
			Describe(file, m_Kept);
			file.Save();
			m_IsOpen = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return !m_Paths.empty();
	}

	void FileDialog::Finish(std::vector<std::string> paths)
	{
		std::erase(m_Kept.Last, m_Kept.Folder);
		m_Kept.Last.insert(m_Kept.Last.begin(), m_Kept.Folder);
		if (m_Kept.Last.size() > 6) m_Kept.Last.resize(6);
		m_Paths = std::move(paths);
	}

	// ----- The row on top -----

	void FileDialog::DrawWay()
	{
		const std::string above = GetAbove(m_Kept.Folder);
		ImGui::BeginDisabled(above == m_Kept.Folder);
		if (ImGui::Button(Icons::Up)) m_Next = [this, above] { const std::string old = m_Kept.Folder; Go(above); m_Above = old; };
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("The folder above");
		ImGui::SameLine();

		auto& ui = VizEngine::Engine::Get().GetUIManager();
		ImGui::SetNextItemWidth(-14.0f * ImGui::GetFontSize());
		ui.InputText("##Path", m_Typed);
		if (ImGui::IsItemDeactivated() && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
		{
			std::error_code error;
			const std::string path = Paths::Clean(m_Typed);
			const fs::path file = path.empty() || path.starts_with("assets") || path.starts_with("resources") ? fs::path() : Paths::Resolve(path);
			if (fs::is_directory(file, error)) m_Next = [this, path] { Go(path); };
			else if (fs::is_regular_file(file, error)) m_Next = [this, path] { Finish({ path }); };
			else m_Typed = m_Kept.Folder;
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-1.0f);
		char search[128] = "";
		m_Search.copy(search, sizeof(search) - 1);
		if (ImGui::InputTextWithHint("##Search", "Search in this folder", search, sizeof(search), ImGuiInputTextFlags_EscapeClearsAll))
		{
			m_Search = search;
			Filter();
		}
	}

	void FileDialog::DrawPlaces()
	{
		const auto draw = [&](const std::string& name, const std::string& path)
		{
			ImGui::PushID(path.c_str());
			if (ImGui::Selectable((std::string(Icons::Folder) + "  " + name).c_str(), path == m_Kept.Folder)) m_Next = [this, path] { Go(path); };
			ImGui::SetItemTooltip("%s", path.c_str());
			ImGui::PopID();
		};
		for (const FolderPlace& place : m_Places) draw(place.Name, place.Path);
		if (m_Kept.Last.empty()) return;
		ImGui::SeparatorText("Last Folders");
		ImGui::PushID("Last");  // They can be the same ones
		for (const std::string& folder : m_Kept.Last) draw(folder.substr(folder.rfind('/') + 1), folder);
		ImGui::PopID();
	}

	void FileDialog::DrawEntries(const Theme& theme)
	{
		if (!m_Contents.Fault.empty())
		{
			ImGui::TextColored(ImVec4(theme.Warning.r, theme.Warning.g, theme.Warning.b, 1.0f), "This folder cannot be read: %s", m_Contents.Fault.c_str());
			return;
		}
		if (m_Visible.empty())
		{
			ImGui::TextDisabled(m_Contents.Folder != m_Kept.Folder ? "Reading..." : m_Contents.Entries.empty() ? "This folder is empty" : m_WantsFolder ? "No other folder in here" : "No file of this kind");
			return;
		}
		const float letter = ImGui::GetFontSize();
		if (!ImGui::BeginTable("Entries", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable)) return;
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_DefaultSort);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 5.0f * letter);
		ImGui::TableSetupColumn("Changed", ImGuiTableColumnFlags_WidthFixed, 9.0f * letter);
		ImGui::TableHeadersRow();
		if (ImGuiTableSortSpecs* sort = ImGui::TableGetSortSpecs(); sort && sort->SpecsDirty && sort->SpecsCount > 0)
		{
			m_Order = static_cast<FolderOrder>(sort->Specs[0].ColumnIndex);
			m_IsBackwards = sort->Specs[0].SortDirection == ImGuiSortDirection_Descending;
			sort->SpecsDirty = false;
			Filter();
		}

		ApplyRequests(*ImGui::BeginMultiSelect(ImGuiMultiSelectFlags_ClearOnClickVoid | ImGuiMultiSelectFlags_BoxSelect1d, static_cast<int>(m_Selected.size()), static_cast<int>(m_Visible.size())));
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_Visible.size()));
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				const FolderEntry& entry = m_Visible[i];
				ImGui::PushID(entry.Path.c_str());
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::SetNextItemSelectionUserData(i);
				ImGui::Selectable("##Entry", m_Selected.contains(entry.Path), ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick);
				const bool isDouble = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
				if (isDouble || (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
				{
					// A folder opens. All selected files are taken
					if (entry.IsFolder) m_Next = [this, path = entry.Path] { Go(path); };
					else m_Next = [this, path = entry.Path] { m_Selected.insert(path); Finish({ m_Selected.begin(), m_Selected.end() }); };
				}
				ImGui::SameLine(0.0f, 0.0f);
				ImGui::TextDisabled("%s", entry.IsFolder ? Icons::Folder : GetIcon(GetAssetKind(entry.Name)));
				ImGui::SameLine(1.8f * letter);
				ImGui::TextUnformatted(entry.Name.c_str());
				ImGui::TableNextColumn();
				if (!entry.IsFolder) ImGui::TextDisabled("%s", FormatSize(entry.Size).c_str());
				ImGui::TableNextColumn();
				ImGui::TextDisabled("%s", FormatTime(entry.Time).c_str());
				ImGui::PopID();
			}
		}
		ApplyRequests(*ImGui::EndMultiSelect());
		ImGui::EndTable();
	}

	void FileDialog::ApplyRequests(const ImGuiMultiSelectIO& io)
	{
		for (const ImGuiSelectionRequest& request : io.Requests)
		{
			const bool isAll = request.Type == ImGuiSelectionRequestType_SetAll;
			const size_t first = isAll ? 0 : static_cast<size_t>(request.RangeFirstItem);
			const size_t last = isAll ? m_Visible.size() : std::min(static_cast<size_t>(request.RangeLastItem) + 1, m_Visible.size());
			if (isAll) m_Selected.clear();
			for (size_t i = first; i < last; i++)
			{
				if (request.Selected) m_Selected.insert(m_Visible[i].Path);
				else m_Selected.erase(m_Visible[i].Path);
			}
		}
	}
}

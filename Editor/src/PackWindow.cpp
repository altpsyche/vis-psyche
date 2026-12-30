// Editor/src/PackWindow.cpp

#include "PackWindow.h"
#include "Core/AssetList.h"
#include "Core/FolderList.h"
#include "Core/PackTools.h"
#include "Icons.h"
#include "Panels/AssetDrag.h"

#include <VizEngine/Core/Paths.h>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>  // std::string
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <chrono>
#include <utility>

namespace Editor
{
	using VizEngine::PackEntry;
	using VizEngine::PackFile;
	using VizEngine::Paths;

	static ImVec4 ToColor(const glm::vec3& color) { return ImVec4(color.r, color.g, color.b, 1.0f); }
	static std::filesystem::path ToPath(const std::string& text) { return std::filesystem::path(std::u8string(text.begin(), text.end())); }

	PackWindow::PackWindow()
		: m_Files(Paths::GetUserFile(".files.json")), m_Folders(Paths::GetUserFile(".files.json"))
	{
	}

	void PackWindow::AddCommands(std::vector<Command>& commands)
	{
		commands.push_back({ "File", "Open Pack...", "", [this]
		{
			m_Files.Open("Choose a Pack", "Open", { { "Packs (*.pack)", [](const std::string& name) { return name.ends_with(".pack"); } } });
		} });
	}

	void PackWindow::Open(const std::filesystem::path& file)
	{
		m_IsStopped = true;
		if (m_Checking.valid()) m_Checking.wait();
		if (m_Taking.valid()) m_Taking.wait();
		m_IsStopped = false;
		m_Checking = {};
		m_Taking = {};

		m_Fault = m_Pack.Open(file);
		m_Message.clear();
		m_Damaged.clear();
		m_Selected.clear();
		m_Search.clear();
		m_IsOpen = m_IsNew = true;
		Filter();
		m_Checking = std::async(std::launch::async, [this, pack = m_Pack]
		{
			std::set<std::string> damaged;
			for (const PackEntry& entry : pack.GetEntries())
				if (m_IsStopped) break;
				else if (!pack.Read(entry)) damaged.insert(entry.Name);
			return damaged;
		});
	}

	void PackWindow::Update()
	{
		const auto isReady = [](const auto& future) { return future.valid() && future.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
		if (isReady(m_Checking)) m_Damaged = m_Checking.get();
		if (isReady(m_Taking))
		{
			m_Message = m_Taking.get();
			if (m_Message.empty()) m_Message = "The files are ready";
		}
	}

	void PackWindow::Filter()
	{
		const ImGuiTextFilter filter(m_Search.c_str());
		m_Visible.clear();
		for (const PackEntry& entry : m_Pack.GetEntries())
			if (filter.PassFilter(entry.Name.c_str())) m_Visible.push_back(&entry);
		std::stable_sort(m_Visible.begin(), m_Visible.end(), [this](const PackEntry* first, const PackEntry* second)
		{
			if (m_IsBackwards) std::swap(first, second);
			return m_Column == 1 ? first->Size < second->Size : first->Name < second->Name;
		});
		// What nobody sees is not taken out
		std::erase_if(m_Selected, [&](const std::string& name)
		{
			return std::none_of(m_Visible.begin(), m_Visible.end(), [&](const PackEntry* entry) { return entry->Name == name; });
		});
	}

	void PackWindow::Draw(const Theme& theme)
	{
		Update();
		if (m_Files.Draw(theme)) Open(ToPath(m_Files.GetPaths().front()));
		if (m_Folders.Draw(theme))
		{
			std::vector<PackEntry> entries;
			for (const PackEntry* entry : m_Visible)
				if (m_Selected.empty() || m_Selected.contains(entry->Name)) entries.push_back(*entry);
			m_Message.clear();
			m_Taking = std::async(std::launch::async, [pack = m_Pack, entries, folder = ToPath(m_Folders.GetPaths().front())] { return TakeOut(pack, entries, folder); });
		}
		if (!m_IsOpen) return;

		const float letter = ImGui::GetFontSize();
		if (std::exchange(m_IsNew, false)) ImGui::SetNextWindowFocus();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(44.0f * letter, 36.0f * letter), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Pack File", &m_IsOpen, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse))
		{
			ImGui::PushTextWrapPos(0.0f);
			if (m_Fault.empty()) ImGui::TextUnformatted(Paths::ToUtf8(m_Pack.GetFile()).c_str());
			else ImGui::TextColored(ToColor(theme.Error), "%s.", m_Fault.c_str());
			ImGui::PopTextWrapPos();
			if (m_Fault.empty())
			{
				ImGui::SetNextItemWidth(-1.0f);
				if (ImGui::InputTextWithHint("##Search", "Search", &m_Search)) Filter();
				DrawFiles(theme);
				DrawActions(theme);
			}
		}
		ImGui::End();
	}

	void PackWindow::DrawFiles(const Theme& theme)
	{
		const float letter = ImGui::GetFontSize();
		const float below = 2.0f * ImGui::GetFrameHeightWithSpacing();  // For DrawActions()
		if (!ImGui::BeginTable("Files", 2, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable,
			ImVec2(0.0f, std::max(ImGui::GetContentRegionAvail().y - below, 6.0f * letter)))) return;
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_DefaultSort);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_PreferSortDescending, 6.0f * letter);
		ImGui::TableHeadersRow();
		if (ImGuiTableSortSpecs* sort = ImGui::TableGetSortSpecs(); sort && sort->SpecsDirty && sort->SpecsCount > 0)
		{
			m_Column = sort->Specs[0].ColumnIndex;
			m_IsBackwards = sort->Specs[0].SortDirection == ImGuiSortDirection_Descending;
			sort->SpecsDirty = false;
			Filter();
		}

		ApplyRequests(*ImGui::BeginMultiSelect(ImGuiMultiSelectFlags_ClearOnEscape | ImGuiMultiSelectFlags_ClearOnClickVoid | ImGuiMultiSelectFlags_BoxSelect1d,
			static_cast<int>(m_Selected.size()), static_cast<int>(m_Visible.size())));
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_Visible.size()));
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				const PackEntry& entry = *m_Visible[i];
				const bool isDamaged = m_Damaged.contains(entry.Name);
				ImGui::PushID(entry.Name.c_str());
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::SetNextItemSelectionUserData(i);
				ImGui::Selectable("##Entry", m_Selected.contains(entry.Name), ImGuiSelectableFlags_SpanAllColumns);
				ImGui::SameLine(0.0f, 0.0f);
				ImGui::TextDisabled("%s", GetIcon(GetAssetKind(entry.Name)));
				ImGui::SameLine(1.8f * letter);
				if (isDamaged) ImGui::TextColored(ToColor(theme.Error), "%s", entry.Name.c_str());
				else ImGui::TextUnformatted(entry.Name.c_str());
				ImGui::TableNextColumn();
				if (isDamaged) ImGui::TextColored(ToColor(theme.Error), "damaged");
				else ImGui::TextDisabled("%s", FormatSize(entry.Size).c_str());
				ImGui::PopID();
			}
		}
		ApplyRequests(*ImGui::EndMultiSelect());
		ImGui::EndTable();
	}

	// The same as in the file dialog (Chapter 72f)
	void PackWindow::ApplyRequests(const ImGuiMultiSelectIO& io)
	{
		for (const ImGuiSelectionRequest& request : io.Requests)
		{
			const bool isAll = request.Type == ImGuiSelectionRequestType_SetAll;
			const size_t first = isAll ? 0 : static_cast<size_t>(request.RangeFirstItem);
			const size_t last = isAll ? m_Visible.size() : std::min(static_cast<size_t>(request.RangeLastItem) + 1, m_Visible.size());
			if (isAll) m_Selected.clear();
			for (size_t i = first; i < last; i++)
			{
				if (request.Selected) m_Selected.insert(m_Visible[i]->Name);
				else m_Selected.erase(m_Visible[i]->Name);
			}
		}
	}

	void PackWindow::DrawActions(const Theme& theme)
	{
		uint64_t size = 0;
		size_t count = 0;
		for (const PackEntry* entry : m_Visible)
			if (m_Selected.empty() || m_Selected.contains(entry->Name)) size += entry->Size, count++;
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(fmt::format("{} {}{}, {}", count, count == 1 ? "file" : "files", m_Selected.empty() ? "" : " selected", FormatSize(size)).c_str());
		ImGui::SameLine();
		if (m_Checking.valid()) ImGui::TextDisabled("Checking...");
		else if (m_Damaged.empty()) ImGui::TextDisabled("Nothing is damaged");
		else ImGui::TextColored(ToColor(theme.Error), "%s %zu damaged", Icons::Warning, m_Damaged.size());

		ImGui::BeginDisabled(count == 0 || m_Taking.valid());
		if (ImGui::Button(m_Selected.empty() ? "Take All Out..." : "Take Out..."))
			m_Folders.OpenForFolder("Where should the files be?", "Take This Folder", "");
		ImGui::SetItemTooltip("Copies the files into a folder. The pack stays as it is");
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::TextUnformatted(m_Taking.valid() ? "Copying..." : m_Message.c_str());
	}
}

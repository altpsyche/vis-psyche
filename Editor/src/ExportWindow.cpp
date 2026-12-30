// Editor/src/ExportWindow.cpp

#include "ExportWindow.h"
#include "Core/AssetList.h"
#include "Core/FolderList.h"
#include "Core/Programs.h"
#include "Icons.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Log.h>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>  // std::string
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <chrono>
#include <utility>

namespace Editor
{
	using VizEngine::Paths;

	static ImVec4 ToColor(const glm::vec3& color) { return ImVec4(color.r, color.g, color.b, 1.0f); }

	ExportWindow::ExportWindow()
		: m_Export(FindPackage(Paths::GetProgramFile())), m_Folders(Paths::GetUserFile(".files.json"))
	{
		m_Export.OnLine = [this](BuildLevel level, const std::string& line)
		{
			m_Log->log(level == BuildLevel::Error ? spdlog::level::err : level == BuildLevel::Warning ? spdlog::level::warn : spdlog::level::info, "{}", line);
		};
		LoadOptions();
	}

	// ----- What stays for the next time -----

	static void Describe(VizEngine::FieldFile& file, ExportOptions& options)
	{
		// Each project has a group of its own (Chapter 72)
		file.AddGroup(Paths::ToUtf8(Paths::GetProjectFile().generic_u8string()), options)
			.Choice("Kind", &ExportOptions::Kind, { "Release", "Test", "Debug" })
			.Field("Folder", &ExportOptions::Folder)
			.Field("Zip", &ExportOptions::Zip)
			.Field("Pack", &ExportOptions::Pack);  // Chapter 73d
	}

	void ExportWindow::LoadOptions()
	{
		VizEngine::FieldFile file(Paths::GetUserFile(".exports.json"));
		Describe(file, m_Options);
		file.Read();
	}

	void ExportWindow::SaveOptions()
	{
		VizEngine::FieldFile file(Paths::GetUserFile(".exports.json"));
		Describe(file, m_Options);
		file.Save();
	}

	void ExportWindow::WriteSettings()
	{
		WriteExportSettings(m_Settings);
		OnSettings();
		m_NextList = 0.0;
	}

	// ----- The export -----

	void ExportWindow::AddCommands(std::vector<Command>& commands)
	{
		commands.push_back({ "File", "Export...", "Ctrl+Shift+E", [this] { m_IsOpen = m_IsNew = true; } });
	}

	void ExportWindow::Start(bool runsAfterwards)
	{
		if (!m_Log)
		{
			const std::vector<spdlog::sink_ptr>& sinks = VizEngine::Log::GetClientLogger()->sinks();
			m_Log = std::make_shared<spdlog::logger>("Export", sinks.begin(), sinks.end());  // As in Chapter 72j
		}
		m_RunsAfterwards = runsAfterwards;
		m_Message.clear();
		m_Export.Start(m_Options, GetBuildOptions());
	}

	void ExportWindow::Update()
	{
		const bool wasWorking = m_Export.IsWorking();
		m_Export.Update();
		if (m_Listing.valid() && m_Listing.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
		{
			m_Files = m_Listing.get();
			m_NextList = ImGui::GetTime() + 1.0;
		}
		if (wasWorking && m_Export.GetState() == ExportState::Done && m_RunsAfterwards
			&& !StartProgram({ Paths::ToUtf8(m_Export.GetResult().Program) })) m_Message = "The game cannot be started.";
		if (!m_IsOpen || m_Listing.valid() || ImGui::GetTime() < m_NextList || m_Export.IsWorking() || ImGui::IsAnyItemActive()) return;

		// Somebody can also change them in another program, or take a change back
		m_Settings = ReadExportSettings();
		m_Fault = m_Export.CheckProject();
		m_Listing = std::async(std::launch::async, ListExport, m_Settings.Always);
	}

	// ----- What the user sees -----

	void ExportWindow::Draw(const Theme& theme)
	{
		Update();
		if (m_Folders.Draw(theme))
		{
			m_Options.Folder = m_Folders.GetPaths().front();
			SaveOptions();
		}
		if (!m_IsOpen) return;

		const float letter = ImGui::GetFontSize();
		if (std::exchange(m_IsNew, false)) ImGui::SetNextWindowFocus();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(48.0f * letter, 40.0f * letter), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Export", &m_IsOpen, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse))
		{
			ImGui::BeginDisabled(m_Export.IsWorking());
			DrawOptions(theme);
			ImGui::SeparatorText("Files of the Game");
			DrawAlways();
			DrawFiles(theme);
			ImGui::EndDisabled();
			DrawResult(theme);
		}
		ImGui::End();
	}

	void ExportWindow::DrawOptions(const Theme& theme)
	{
		ImGui::PushItemWidth(-10.0f * ImGui::GetFontSize());
		ImGui::InputTextWithHint("Program", ExportSettings().GetProgram().c_str(), &m_Settings.Program);
		ImGui::SetItemTooltip("Name of the program and of its folder. Empty: the name of the project without spaces");
		if (ImGui::IsItemDeactivatedAfterEdit()) WriteSettings();

		static constexpr const char* s_Help[] = { "For players: fast and small. On Windows, it opens no console",
			"For people who report mistakes: fast, but a debugger can say where it has crashed",
			"To find a mistake on another computer: slow, with the assertions of your code, and the log has the mistakes of OpenGL" };
		bool hasChanged = false;
		for (const int kind : { ExportOptions::Release, ExportOptions::Test, ExportOptions::Debug })
		{
			if (kind > 0) ImGui::SameLine();
			hasChanged |= ImGui::RadioButton(GetExportName(kind), &m_Options.Kind, kind);
			ImGui::SetItemTooltip("%s", s_Help[kind]);
		}

		const std::string usual = std::string("build/export/") + GetExportName(m_Options.Kind);
		ImGui::InputTextWithHint("##Folder", usual.c_str(), &m_Options.Folder);
		ImGui::SetItemTooltip("The folder %s is made in here. Without a complete path, it begins at the project", m_Settings.GetProgram().c_str());
		hasChanged |= ImGui::IsItemDeactivatedAfterEdit();
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		if (ImGui::Button(Icons::FolderOpen))
			m_Folders.OpenForFolder("Where should the game be?", "Take This Folder", Paths::ToUtf8(GetExportFolder(m_Options)));
		ImGui::SetItemTooltip("Choose a folder");
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::TextUnformatted("Folder");
		ImGui::PopItemWidth();

		hasChanged |= ImGui::Checkbox("One Pack File", &m_Options.Pack);  // Chapter 73d
		ImGui::SetItemTooltip("All assets and shaders in one file. Otherwise, they are in folders, and everybody can open them");
		ImGui::SameLine();
		hasChanged |= ImGui::Checkbox("Zip File", &m_Options.Zip);
		ImGui::SetItemTooltip("Next to the folder, ready to be sent");
		if (hasChanged) SaveOptions();

		ImGui::PushTextWrapPos(0.0f);
		if (!m_Fault.empty()) ImGui::TextColored(ToColor(theme.Error), "%s.", m_Fault.c_str());
		if (const std::string type = GetEngineType(); type != "Release")
			ImGui::TextColored(ToColor(theme.Warning), "This engine was built as %s, so every exported game is larger%s.", type.c_str(), type == "Debug" ? " and slower" : "");
		ImGui::PopTextWrapPos();
	}

	void ExportWindow::DrawAlways()
	{
		ImGui::SetNextItemWidth(18.0f * ImGui::GetFontSize());
		const bool isChosen = m_Picker.Draw("##Always", "Always take along...", []
		{
			std::vector<PickerItem> items;
			const ProjectFiles project = ListProject();
			for (const std::string& folder : project.Folders) items.push_back({ folder.substr(folder.rfind('/') + 1), folder, Icons::Folder });
			for (const std::string& file : project.Files)
			{
				const size_t name = file.rfind('/') + 1;
				items.push_back({ file.substr(name), file.substr(0, name) });
				items.back().Asset = file;
			}
			return items;
		});
		ImGui::SetItemTooltip("For files whose names your code puts together. All others are found");
		if (isChosen)
		{
			const PickerItem& item = m_Picker.GetChosen();
			const std::string path = item.Asset.empty() ? item.Folder : item.Asset;
			if (std::find(m_Settings.Always.begin(), m_Settings.Always.end(), path) == m_Settings.Always.end())
			{
				m_Settings.Always.push_back(path);
				WriteSettings();
			}
		}

		size_t removed = m_Settings.Always.size();
		for (size_t i = 0; i < m_Settings.Always.size(); i++)
		{
			ImGui::SameLine();
			const std::string& path = m_Settings.Always[i];
			if (ImGui::GetContentRegionAvail().x < ImGui::CalcTextSize(path.c_str()).x + 3.0f * ImGui::GetFontSize()) ImGui::NewLine();
			if (ImGui::Button((path + "  " + Icons::Remove + "##" + std::to_string(i)).c_str())) removed = i;
			ImGui::SetItemTooltip("Always goes along. Click: only if somebody names it");
		}
		if (removed < m_Settings.Always.size())
		{
			m_Settings.Always.erase(m_Settings.Always.begin() + static_cast<std::ptrdiff_t>(removed));
			WriteSettings();
		}
	}

	void ExportWindow::DrawFiles(const Theme& theme)
	{
		std::uintmax_t size = 0;
		size_t missing = 0;
		for (const ExportFile& file : m_Files) size += file.Size, missing += file.IsMissing;
		const size_t count = m_Files.size() - missing;
		ImGui::Text("%s", fmt::format("{} {}, {}", count, count == 1 ? "file" : "files", FormatSize(size)).c_str());
		if (missing > 0)
		{
			ImGui::SameLine();
			ImGui::TextColored(ToColor(theme.Warning), "%s %zu missing", Icons::Warning, missing);
		}

		const float letter = ImGui::GetFontSize();
		const float below = 5.5f * ImGui::GetFrameHeightWithSpacing();  // For DrawResult()
		if (!ImGui::BeginTable("Files", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable,
			ImVec2(0.0f, std::max(ImGui::GetContentRegionAvail().y - below, 6.0f * letter)))) return;
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthStretch, 3.0f);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_PreferSortDescending, 5.0f * letter);
		ImGui::TableSetupColumn("Because Of", ImGuiTableColumnFlags_WidthStretch, 2.0f);
		ImGui::TableHeadersRow();
		if (const ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs(); specs && specs->SpecsCount > 0)
		{
			const ImGuiTableColumnSortSpecs& order = specs->Specs[0];
			std::stable_sort(m_Files.begin(), m_Files.end(), [&](const ExportFile& first, const ExportFile& second)
			{
				const bool isUp = order.SortDirection == ImGuiSortDirection_Ascending;
				const ExportFile& a = isUp ? first : second;
				const ExportFile& b = isUp ? second : first;
				return order.ColumnIndex == 1 ? a.Size < b.Size : order.ColumnIndex == 2 ? a.Reason < b.Reason : a.Path < b.Path;
			});
		}

		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_Files.size()));
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				const ExportFile& file = m_Files[i];
				ImGui::PushID(i);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				if (file.IsMissing) ImGui::PushStyleColor(ImGuiCol_Text, ToColor(theme.Warning));
				if (ImGui::Selectable(file.Path.c_str(), false, ImGuiSelectableFlags_SpanAllColumns) && !file.IsMissing) ShowAsset(file.Path);
				ImGui::SetItemTooltip("%s", file.IsMissing ? "There is no such file" : "Click: show it in the asset browser");
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(file.IsMissing ? "missing" : FormatSize(file.Size).c_str());
				if (file.IsMissing) ImGui::PopStyleColor();
				ImGui::TableNextColumn();
				ImGui::TextDisabled("%s", file.Reason.c_str());
				ImGui::PopID();
			}
		}
		ImGui::EndTable();
	}

	void ExportWindow::DrawResult(const Theme& theme)
	{
		const ExportState state = m_Export.GetState();
		const ExportResult& result = m_Export.GetResult();
		if (m_Export.IsWorking())
		{
			const char* text = state == ExportState::Building ? "Building the code" : state == ExportState::Copying ? "Copying" : "Writing the zip file";
			const float progress = m_Export.GetProgress();
			ImGui::ProgressBar(progress > 0.0f ? progress : -static_cast<float>(ImGui::GetTime()), ImVec2(-1.0f, 0.0f), text);
			if (ImGui::Button("Cancel")) m_Export.Stop();
			return;
		}

		if (const size_t unsaved = CountUnsaved(); unsaved > 0)
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextColored(ToColor(theme.Warning), "%zu %s changes that are not saved. The game gets the files as they are on the disk.", unsaved, unsaved == 1 ? "file has" : "files have");
			ImGui::SameLine();
			if (ImGui::SmallButton("Save")) Save();
		}
		ImGui::BeginDisabled(!m_Fault.empty());
		if (ImGui::Button("Export")) Start(false);
		ImGui::SameLine();
		if (ImGui::Button("Export and Run")) Start(true);
		ImGui::SetItemTooltip("Starts the finished game from its new folder. It knows nothing about the project");
		ImGui::EndDisabled();
		if (state == ExportState::None) return;

		ImGui::PushTextWrapPos(0.0f);
		if (state == ExportState::Failed || !m_Message.empty())
			ImGui::TextColored(ToColor(theme.Error), "%s", (state == ExportState::Failed ? result.Fault + "." : m_Message).c_str());
		if (state == ExportState::Done)
		{
			ImGui::SameLine();
			if (ImGui::Button("Show the Folder"))
				ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), Paths::ToUtf8(result.Folder.parent_path()).c_str());
			if (!result.Pack.empty())
			{
				ImGui::SameLine();
				if (ImGui::Button("Show the Pack")) ShowPack(result.Pack);
				ImGui::SetItemTooltip("What is inside, and a way to take files out");
			}
			std::string text = fmt::format("Ready: {}, {}", Paths::ToUtf8(result.Folder), FormatSize(result.Size));
			std::error_code error;
			if (!result.Zip.empty()) text += ", as a zip file " + FormatSize(std::filesystem::file_size(result.Zip, error));
			ImGui::TextUnformatted(text.c_str());
			if (!result.Needs.empty()) ImGui::TextDisabled("Runs on a Linux with %s, or newer versions.", result.Needs.c_str());
			if (!result.Warnings.empty())
				ImGui::TextColored(ToColor(theme.Warning), "%zu %s in the console.", result.Warnings.size(), result.Warnings.size() == 1 ? "warning" : "warnings");
		}
		ImGui::PopTextWrapPos();
	}
}

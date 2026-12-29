// Editor/src/ImportWindow.cpp

#include "ImportWindow.h"
#include "Core/SceneEditing.h"
#include "Panels/AssetDrag.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Log.h>

#include <imgui.h>
#include <imgui_internal.h>  // GetTopMostPopupModal
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <chrono>
#include <utility>

namespace Editor
{
	using VizEngine::Paths;

	static std::string GetName(const std::string& path) { return path.substr(path.rfind('/') + 1); }

	static ImVec4 ToColor(const glm::vec3& color) { return ImVec4(color.r, color.g, color.b, 1.0f); }

	// ----- From the drop to the list -----

	void ImportWindow::OnDrop(const std::vector<std::string>& paths)
	{
		if (m_Phase != Phase::None)
		{
			VP_WARN("Another import is not finished yet. Drop the files again after it");
			return;
		}
		Begin(paths);
		m_Phase = Phase::Dropped;
		m_Since = ImGui::GetTime();
	}

	void ImportWindow::Begin(const std::vector<std::string>& paths)
	{
		m_Request = {};
		m_Request.Paths = paths;
		m_Choices.clear();
		m_Place.reset();
		m_IsAgain = false;
	}

	// ----- Without a drop (Chapter 72f) -----

	void ImportWindow::AddCommands(std::vector<Command>& commands)
	{
		commands.push_back({ "File", "Import...", "Ctrl+I", [this] { OpenDialog(m_Assets.GetOpenFolder()); } });
	}

	void ImportWindow::OpenDialog(const std::string& folder)
	{
		m_Folder = folder;
		const auto isAsset = [](const std::string& name) { return GetAssetKind(name) != AssetKind::Other; };
		const auto is = [](AssetKind kind) { return [kind](const std::string& name) { return GetAssetKind(name) == kind; }; };
		m_Dialog.Open("Choose Files", "Import", { { "Everything That the Engine Knows", isAsset }, { "Models", is(AssetKind::Model) },
			{ "Images", is(AssetKind::Texture) }, { "Skies", is(AssetKind::Sky) }, { "All Files", {} } });
	}

	void ImportWindow::ImportAgain(const std::vector<std::string>& paths)
	{
		if (m_Phase != Phase::None) return;
		Begin({});
		for (const auto& [path, source] : Sources.GetAll()) m_Request.Places[source] = path;
		for (const std::string& path : paths)
		{
			const std::string source = Sources.Get(path);
			if (source.empty()) continue;
			m_Request.Paths.push_back(source);
			// One source can have several files. Those next to the chosen one belong to it
			const std::string folder = path.substr(0, path.rfind('/') + 1);
			for (const auto& [other, from] : Sources.GetAll())
				if (other.starts_with(folder)) m_Request.Places[from] = other;
			m_Request.Places[source] = path;
		}
		m_IsAgain = true;
		Search();
	}

	// The folder below the mouse, or the open one
	void ImportWindow::FindPlace()
	{
		m_Request.Folder = m_Assets.GetDropFolder();
		if (Options.Place && m_Viewport.IsHovered()) m_Place = glm::vec2(ImGui::GetMousePos().x, ImGui::GetMousePos().y);
		SearchOthers();
	}

	void ImportWindow::SearchOthers()
	{
		// Files of this project have their place already
		std::string own;
		std::erase_if(m_Request.Paths, [&](const std::string& path)
		{
			const std::string id = GetProjectPath(path);
			if (!id.empty()) own = id;
			return !id.empty();
		});
		if (!m_Request.Paths.empty())
			Search();
		else
		{
			m_Phase = Phase::None;
			m_Assets.Show(own);
		}
	}

	void ImportWindow::Search()
	{
		m_Phase = Phase::Searching;
		m_Since = ImGui::GetTime();
		m_IsStopped = false;
		m_Request.OwnFolder = Options.OwnFolder;
		m_Request.Unsaved.clear();
		for (const auto& [path, text] : m_Scenes.GetUnsaved()) m_Request.Unsaved.insert(path);
		m_Search = std::async(std::launch::async, [this, request = m_Request] { return PlanImport(request, m_IsStopped); });
	}

	void ImportWindow::TakePlan()
	{
		m_Plan = m_Search.get();
		const std::string fault = m_IsStopped ? "" : !m_Plan.Fault.empty() ? m_Plan.Fault + "." : m_Plan.Files.empty() ? "There is no file in it." : "";
		if (m_IsStopped || !fault.empty())
		{
			m_Phase = Phase::None;
			if (!fault.empty()) m_Scenes.ShowMessage(fault);
			return;
		}
		const auto isKind = [](const ImportFile& file) { return GetAssetKind(file.To) != AssetKind::Other; };
		if (std::none_of(m_Plan.Files.begin(), m_Plan.Files.end(), isKind))
		{
			m_Phase = Phase::None;
			m_Scenes.ShowMessage("The engine cannot read " + (m_Plan.Files.size() == 1 ? GetName(m_Plan.Files.front().From) : "any of these files")
				+ ".\nIt knows models as .glb and .gltf, images as .png, .jpg, .tga and .bmp, and skies as .hdr.\nBlender and other programs can export models as glTF.");
			return;
		}
		for (ImportFile& file : m_Plan.Files)
			if (const auto choice = m_Choices.find(file.From); choice != m_Choices.end() && file.State != ImportState::Missing && file.State != ImportState::Same)
				file.Choice = choice->second;

		const bool isKnown = m_Plan.Count(ImportState::Same) + m_Plan.Count(ImportState::Missing) == m_Plan.Files.size();
		const bool hasDropped = std::any_of(m_Plan.Files.begin(), m_Plan.Files.end(), [](const ImportFile& file) { return file.IsDropped && file.State == ImportState::Same; });
		// Chapter 72f
		if (m_IsAgain && isKnown && hasDropped)
		{
			m_Phase = Phase::None;
			m_Scenes.ShowMessage("Nothing has changed since the last import.");
			return;
		}
		if (isKnown && hasDropped)
		{
			Copy();  // Nothing, but the scene still gets it
			return;
		}
		// Whoever imports again wants to replace the file
		const bool isEasy = m_Plan.Count(ImportState::Missing) == 0 && (m_IsAgain || m_Plan.Count(ImportState::Other) == 0)
			&& std::all_of(m_Plan.Files.begin(), m_Plan.Files.end(), [&](const ImportFile& file) { return (isKind(file) || file.IsNeeded) && !file.IsUnsaved; });
		if ((!Options.Ask || m_IsAgain) && isEasy && !m_WantsWindow)
			Copy();
		else
		{
			m_Phase = Phase::Asking;
			m_WantsWindow = true;
		}
	}

	// ----- After the question -----

	void ImportWindow::Copy()
	{
		m_Phase = Phase::Copying;
		m_Since = ImGui::GetTime();
		m_Targets = m_Plan.GetTargets();  // Later, a free name is taken
		m_Copy.Start(m_Plan);
	}

	void ImportWindow::End()
	{
		m_Phase = Phase::None;
		const std::string fault = m_Copy.Finish();
		if (!m_IsStopped) m_Scenes.TakeContents(m_Targets);
		m_Assets.Refresh();
		if (!fault.empty()) m_Scenes.ShowMessage(fault);

		// Chapter 72f
		std::map<std::string, std::string> sources;
		std::error_code error;
		for (size_t i = 0; i < m_Targets.size(); i++)
		{
			const ImportFile& file = m_Plan.Files[i];
			const bool isTaken = file.Choice != ImportChoice::Skip || file.State == ImportState::Same;
			if (isTaken && fault.empty() && !m_IsStopped && std::filesystem::exists(Paths::Resolve(m_Targets[i]), error)) sources[m_Targets[i]] = file.From;
		}
		if (!sources.empty()) Sources.Add(sources);

		if (m_IsStopped || m_Copy.GetDropped().empty()) return;
		m_Assets.Show(m_Copy.GetDropped().front());
		if (m_Place) m_Phase = Phase::Placing;
	}

	void ImportWindow::Place()
	{
		m_Phase = Phase::None;
		std::string name;
		for (const std::string& id : m_Copy.GetDropped())
		{
			if (!CanCreateFrom(id)) continue;
			m_Viewport.Place(VizEngine::Engine::Get().GetSceneRuntime().GetScene(), id, *m_Place);
			name = name.empty() ? GetName(id) : "several files";
		}
		if (!name.empty()) m_Scenes.AddStep("Import " + name);
	}

	// ----- What the user sees -----

	void ImportWindow::Draw(bool canChange, const Theme& theme)
	{
		if (m_Dialog.Draw(theme) && m_Phase == Phase::None)  // Chapter 72f
		{
			Begin(m_Dialog.GetPaths());
			m_Request.Folder = m_Folder;
			SearchOthers();
		}
		if (m_Phase == Phase::Dropped && !canChange)
		{
			m_Phase = Phase::None;
			m_Scenes.ShowMessage("Files cannot be imported while the game plays.");
		}
		// On Wayland, the window only hears after the drop where the mouse is. Another question comes first
		if (m_Phase == Phase::Dropped && ImGui::GetTime() - m_Since > 0.15 && !ImGui::GetTopMostPopupModal())
			FindPlace();
		if (m_Phase == Phase::Searching && m_Search.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
			TakePlan();
		if (m_Phase == Phase::Placing && !m_Scenes.GetHistory().IsRestoring())  // The scene may be loading with the new contents
			Place();
		if (m_Phase == Phase::Copying && m_Copy.IsReady())
			End();

		// What takes long gets a window too
		if ((m_Phase == Phase::Searching || m_Phase == Phase::Copying) && ImGui::GetTime() - m_Since > 0.3) m_WantsWindow = true;
		static constexpr const char* title = "Import Files";
		const bool isOver = m_Phase == Phase::None || m_Phase == Phase::Placing;
		if (isOver) m_WantsWindow = false;
		if (m_WantsWindow && !ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(52.0f * ImGui::GetFontSize(), 0.0f));
		if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) return;
		if (isOver)
			ImGui::CloseCurrentPopup();
		else if (m_Phase == Phase::Copying || (m_Phase == Phase::Searching && m_Plan.Files.empty()))
			DrawProgress();
		else
			DrawQuestion(theme);
		ImGui::EndPopup();
	}

	void ImportWindow::DrawProgress()
	{
		const bool isCopying = m_Phase == Phase::Copying;
		ImGui::TextUnformatted(isCopying ? "Copying..." : "Looking for the files...");
		ImGui::ProgressBar(isCopying ? m_Copy.GetProgress() : -static_cast<float>(ImGui::GetTime()), ImVec2(-1.0f, 0.0f), isCopying ? nullptr : "");
		if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
		{
			m_IsStopped = true;
			m_Copy.Stop();
		}
	}

	void ImportWindow::DrawQuestion(const Theme& theme)
	{
		const bool isSearching = m_Phase == Phase::Searching;  // The folder has changed. The old list stays until the new one is there
		ImGui::BeginDisabled(isSearching);

		bool isOther = false;
		if (!m_IsAgain) isOther = DrawTarget();  // Their places are known (Chapter 72f)
		DrawFiles(theme);

		// One choice for all
		if (const size_t others = m_Plan.Count(ImportState::Other); others > 1)
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted("All with the same name:");
			for (const auto& [name, choice] : { std::pair("Replace", ImportChoice::Import), std::pair("Keep Both", ImportChoice::KeepBoth), std::pair("Skip", ImportChoice::Skip) })
			{
				ImGui::SameLine();
				if (!ImGui::Button(name)) continue;
				for (ImportFile& file : m_Plan.Files)
					if (file.State == ImportState::Other) m_Choices[file.From] = file.Choice = choice;
			}
		}

		std::uintmax_t size = 0;
		size_t count = 0;
		for (const ImportFile& file : m_Plan.Files)
			if (file.Choice != ImportChoice::Skip) size += file.Size, count++;
		ImGui::Text("%s", count == 0 ? "Nothing to import" : fmt::format("{} {}, {}", count, count == 1 ? "file" : "files", FormatSize(size)).c_str());
		if (const size_t missing = m_Plan.Count(ImportState::Missing); missing > 0)
		{
			ImGui::SameLine();
			ImGui::TextColored(ToColor(theme.Warning), "%zu missing", missing);
		}
		bool isQuiet = !Options.Ask;
		if (ImGui::Checkbox("Only ask if something is missing or in the way", &isQuiet)) Options.Ask = !isQuiet;
		ImGui::Spacing();

		ImGui::BeginDisabled(count == 0);
		const bool isDone = ImGui::Button("Import") || (count > 0 && !isSearching && ImGui::IsKeyPressed(ImGuiKey_Enter, false) && ImGui::IsWindowFocused() && !ImGui::IsAnyItemFocused());
		ImGui::SetItemDefaultFocus();
		ImGui::EndDisabled();
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && ImGui::IsWindowFocused());

		if (isCancelled)
		{
			m_IsStopped = true;
			if (!isSearching) m_Phase = Phase::None;
			m_Plan = {};
		}
		else if (isDone)
			Copy();
		else if (isOther)
			Search();
	}

	// @return True if the files go somewhere else now
	bool ImportWindow::DrawTarget()
	{
		ImGui::SetNextItemWidth(30.0f * ImGui::GetFontSize());
		const auto list = [&]
		{
			std::vector<PickerItem> items;
			for (const std::string& folder : ListProject().Folders) items.push_back({ folder });
			return items;
		};
		bool isOther = false;
		if (m_Picker.Draw("Into the Folder", m_Request.Folder, list, true))
		{
			// A new one can be typed
			const std::string folder = Paths::Clean(m_Picker.GetChosen().Name);
			const bool isInside = folder == "assets" || folder.starts_with("assets/");
			m_Request.Folder = isInside ? folder : "assets/" + m_Picker.GetChosen().Name;
			if (!Paths::Clean(m_Request.Folder).starts_with("assets")) m_Request.Folder = "assets";
			while (m_Request.Folder.ends_with('/')) m_Request.Folder.pop_back();
			isOther = true;
		}
		const auto isModel = [](const ImportFile& file) { return file.IsDropped && GetAssetKind(file.To) == AssetKind::Model; };
		if (m_Plan.Files.size() > 1 && std::any_of(m_Plan.Files.begin(), m_Plan.Files.end(), isModel))
			isOther |= ImGui::Checkbox("A folder of its own for a model with several files", &Options.OwnFolder);
		return isOther;
	}

	void ImportWindow::DrawFiles(const Theme& theme)
	{
		const float letter = ImGui::GetFontSize();
		const float height = (static_cast<float>(std::clamp<size_t>(m_Plan.Files.size(), 1, 12)) + 1.0f) * ImGui::GetFrameHeightWithSpacing();
		if (!ImGui::BeginTable("Files", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter, ImVec2(0.0f, height))) return;
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 4.5f * letter);
		ImGui::TableSetupColumn("In the Project", ImGuiTableColumnFlags_WidthFixed, 9.0f * letter);
		ImGui::TableSetupColumn("Import", ImGuiTableColumnFlags_WidthFixed, 7.0f * letter);
		ImGui::TableHeadersRow();

		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_Plan.Files.size()), ImGui::GetFrameHeightWithSpacing());
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				ImportFile& file = m_Plan.Files[i];
				const bool isMissing = file.State == ImportState::Missing;
				ImGui::PushID(i);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::AlignTextToFramePadding();
				ImGui::TextDisabled("%s", GetIcon(GetAssetKind(file.To)));
				ImGui::SameLine(1.8f * letter);
				// Below the chosen folder, only the rest is interesting
				const std::string folder = m_Request.Folder + "/";
				const std::string name = file.To.starts_with(folder) ? file.To.substr(folder.size()) : file.To;
				if (isMissing) ImGui::TextColored(ToColor(theme.Warning), "%s", name.c_str());
				else if (file.Choice == ImportChoice::Skip) ImGui::TextDisabled("%s", name.c_str());
				else ImGui::TextUnformatted(name.c_str());
				ImGui::SetItemTooltip("%s\n%s%s", file.From.c_str(), file.To.c_str(), file.IsRenamed ? "\nIts own name is not possible there" : "");

				ImGui::TableNextColumn();
				if (!isMissing) ImGui::TextDisabled("%s", FormatSize(file.Size).c_str());

				ImGui::TableNextColumn();
				if (isMissing) ImGui::TextColored(ToColor(theme.Warning), "Not found");
				else if (file.State == ImportState::Same) ImGui::TextDisabled("Already there");
				else if (file.State == ImportState::New) ImGui::TextDisabled("New");
				else if (file.IsUnsaved) ImGui::TextColored(ToColor(theme.Warning), "Not saved");
				else ImGui::TextUnformatted("Another one");
				if (file.IsUnsaved) ImGui::SetItemTooltip("The file in the project has changes that you have not saved. They can get lost");

				ImGui::TableNextColumn();
				if (file.State == ImportState::New)
				{
					bool isChosen = file.Choice != ImportChoice::Skip;
					if (ImGui::Checkbox("##Import", &isChosen)) m_Choices[file.From] = file.Choice = isChosen ? ImportChoice::Import : ImportChoice::Skip;
				}
				else if (file.State == ImportState::Other)
				{
					int choice = static_cast<int>(file.Choice);
					ImGui::SetNextItemWidth(-1.0f);
					if (ImGui::Combo("##Choice", &choice, "Replace\0Keep Both\0Skip\0")) m_Choices[file.From] = file.Choice = static_cast<ImportChoice>(choice);
				}
				ImGui::PopID();
			}
		}
		ImGui::EndTable();
	}

	void ImportWindow::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Importing Files", Options)
			.Field("Always Ask", &ImportOptions::Ask).Help("Otherwise only if a file is missing, or another one has its name")
			.Field("Own Folder for Models", &ImportOptions::OwnFolder).Help("If a model consists of several files")
			.Field("Place in the Scene", &ImportOptions::Place).Help("Models and prefabs that are dropped on the viewport");
	}
}

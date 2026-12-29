// Editor/src/Panels/AssetPanel.cpp

#define IMGUI_DEFINE_MATH_OPERATORS  // For + with ImVec2
#include "AssetPanel.h"
#include "AssetDrag.h"
#include "AssetPicture.h"
#include "Core/SceneEditing.h"
#include "FieldWidgets.h"
#include "HierarchyPanel.h"
#include "Icons.h"

#include <VizEngine/Engine.h>
#include <VizEngine/GUI/Inspector.h>
#include <VizEngine/GUI/UIManager.h>
#include <VizEngine/OpenGL/Texture.h>

#include <imgui.h>
#include <imgui_internal.h>  // Rectangles
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <tuple>
#include <utility>

namespace Editor
{
	static constexpr AssetKind s_Kinds[] = { AssetKind::Scene, AssetKind::Prefab, AssetKind::Model, AssetKind::Material, AssetKind::Texture, AssetKind::Sky };

	// The same in all themes, so that one learns them
	static ImU32 GetColor(AssetKind kind, const Theme& theme)
	{
		switch (kind)
		{
			case AssetKind::Scene: return IM_COL32(222, 122, 98, 255);
			case AssetKind::Prefab: return IM_COL32(110, 160, 230, 255);
			case AssetKind::Model: return IM_COL32(90, 180, 170, 255);
			case AssetKind::Mesh: return IM_COL32(90, 180, 170, 255);
			case AssetKind::Material: return IM_COL32(205, 125, 190, 255);
			case AssetKind::Texture: return IM_COL32(130, 180, 90, 255);
			case AssetKind::Sky: return IM_COL32(215, 170, 80, 255);
			default: return ImGui::ColorConvertFloat4ToU32(ImVec4(theme.DimText.r, theme.DimText.g, theme.DimText.b, 1.0f));
		}
	}

	// =========================================================================
	// The Panel
	// =========================================================================

	void AssetPanel::Draw(bool& isOpen, bool canAdd, const Theme& theme)
	{
		m_IsVisible = isOpen && ImGui::Begin(Name, &isOpen);
		m_Pointed.clear();
		// A menu takes the focus, but its commands are still for this panel (Chapter 72d)
		const ImGuiWindow* focused = ImGui::GetCurrentContext()->NavWindow;
		if (m_IsVisible && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows))
			m_HasFocus = true;
		else if (!m_IsVisible || (focused && !(focused->RootWindow->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_MenuBar))))
			m_HasFocus = false;
		if (!isOpen && !m_IsVisible) return;
		if (!m_IsVisible)
		{
			ImGui::End();
			return;
		}
		m_CanAdd = canAdd;
		if (m_Watch.Update(ImGui::GetTime()))
		{
			m_Subfolders = GetSubfolders(m_Watch.Get());
			m_IsListOld = true;
		}
		if (!m_Watch.Get().Folders.empty())
			m_Places.Check(m_Watch.Get());

		// The two additional buttons of many mice, as in a web browser
		if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
		{
			if (ImGui::IsMouseClicked(3)) m_Next = [this] { m_Places.GoStep(-1); m_ShowsFolder = true; };
			if (ImGui::IsMouseClicked(4)) m_Next = [this] { m_Places.GoStep(1); m_ShowsFolder = true; };
		}

		DrawTop();
		const float bottom = ImGui::GetFrameHeightWithSpacing();
		if (Options.ShowFolders)
		{
			if (ImGui::BeginChild("Folders", ImVec2(13.0f * ImGui::GetFontSize(), -bottom), ImGuiChildFlags_ResizeX | ImGuiChildFlags_Borders))
				DrawFolders();
			ImGui::EndChild();
			ImGui::SameLine();
		}
		if (ImGui::BeginChild("Items", ImVec2(0.0f, -bottom), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoMove))
			DrawItems(theme);
		const bool wantsMenu = ImGui::IsWindowHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right);
		ImGui::EndChild();
		TakeEntities(m_Places.GetFolder());  // Chapter 72h. A folder below the mouse goes first, because it is smaller
		// Not inside the files, or a click in the menu would begin a new selection there, which closes it
		if (wantsMenu)
			ImGui::OpenPopup("Menu");
		DrawMenu();
		DrawBottom();
		ImGui::End();

		if (const auto next = std::exchange(m_Next, {})) next();
	}

	void AssetPanel::Go(const std::string& folder)
	{
		m_Places.Go(folder);
		m_Search[0] = '\0';
		m_ShowsFolder = true;
	}

	void AssetPanel::Open(const AssetItem& item)
	{
		if (item.IsMissing) return;  // Chapter 72d
		if (item.Kind == AssetKind::Folder)
			Go(item.ID);
		else if (item.Kind == AssetKind::Scene && m_CanAdd)
			OpenScene(item.ID);
		else if (CanCreateFrom(item.ID) && m_CanAdd)
			AddToScene({ item.ID });
	}

	void AssetPanel::Show(const std::string& id)
	{
		const std::string file = GetFile(id);
		Go(GetFolder(id));
		m_Query.Kinds.clear();
		m_Filter = Filter::All;  // Chapter 72d
		if (file != id)
			m_Query.Open.insert(file);
		if (GetAssetKind(id) == AssetKind::Other)
			Options.ShowOthers = true;
		m_IsListOld = true;
		m_Selected = { id };
		m_Main = m_ScrollTo = id;
		ImGui::SetWindowFocus(Name);
	}

	// ----- The row on top -----

	void AssetPanel::DrawTop()
	{
		for (const int step : { -1, 1 })
		{
			ImGui::BeginDisabled(!m_Places.CanGo(step));
			if (ImGui::Button(step < 0 ? Icons::Back : Icons::Forward))
				m_Next = [this, step] { m_Places.GoStep(step); m_ShowsFolder = true; };
			ImGui::EndDisabled();
			ImGui::SetItemTooltip(step < 0 ? "Back" : "Forward");
			ImGui::SameLine();
		}
		DrawWay();

		const ImGuiStyle& style = ImGui::GetStyle();
		const float search = 13.0f * ImGui::GetFontSize();
		const float button = ImGui::GetFrameHeight();
		const float right = ImGui::GetWindowWidth() - style.WindowPadding.x - search - 3.0f * (button + style.ItemSpacing.x);
		ImGui::SameLine(std::max(right, ImGui::GetCursorPosX()));
		ImGui::SetNextItemWidth(search);
		ImGui::InputTextWithHint("##Search", "Search in all folders", m_Search, sizeof(m_Search), ImGuiInputTextFlags_EscapeClearsAll);

		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(m_Query.Kinds.empty() && m_Filter == Filter::All ? ImGuiCol_Button : ImGuiCol_ButtonActive));
		if (ImGui::Button(Icons::Filter, ImVec2(button, 0.0f)))
			ImGui::OpenPopup("Filter");
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("Only some files");
		DrawFilter();

		ImGui::SameLine();
		if (ImGui::Button(Options.Tiles ? Icons::List : Icons::Tiles, ImVec2(button, 0.0f)))
			Options.Tiles = !Options.Tiles;
		ImGui::SetItemTooltip(Options.Tiles ? "Show a list" : "Show tiles");

		ImGui::SameLine();
		if (ImGui::Button(Icons::Options, ImVec2(button, 0.0f)))
			ImGui::OpenPopup("Options");
		ImGui::SetItemTooltip("Options, also in the preferences");
		if (ImGui::BeginPopup("Options"))
		{
			VizEngine::FieldFile fields{ std::filesystem::path() };  // Only for the names, as in the hierarchy
			DescribeOptions(fields);
			for (const VizEngine::FieldGroup& group : fields.GetGroups())
			{
				for (const VizEngine::ComponentField& field : group.Type.Fields)
				{
					ImGui::SetNextItemWidth(8.0f * ImGui::GetFontSize());
					VizEngine::DrawField(VizEngine::Engine::Get().GetUIManager(), field, field.Get(group.Object));
				}
			}
			// Chapter 72c
			if (ImGui::Button("Delete All Pictures"))
				Pictures.DeleteAll();
			ImGui::SetItemTooltip("Of all projects. The editor makes them again when you look at the files, and those of scenes when you save");
			ImGui::EndPopup();
		}
	}

	// assets > models > Duck. Each part is a button
	void AssetPanel::DrawWay()
	{
		const std::string folder = m_Places.GetFolder();
		const bool isFavorite = m_Places.IsFavorite(folder);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(isFavorite ? ImGuiCol_CheckMark : ImGuiCol_TextDisabled));
		if (ImGui::Button(Icons::Star))
			m_Places.SwitchFavorite(folder);
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip(isFavorite ? "Remove this folder from the favorites" : "Add this folder to the favorites");

		for (size_t end = folder.find('/');; end = folder.find('/', end + 1))
		{
			const std::string path = folder.substr(0, end);
			ImGui::SameLine(0.0f, 0.0f);
			if (ImGui::Button((path.substr(path.rfind('/') + 1) + "##" + path).c_str()))
				m_Next = [this, path] { Go(path); };
			TakeFiles(path);  // Chapter 72d
			if (end == std::string::npos) break;
			ImGui::SameLine(0.0f, 0.0f);
			ImGui::TextUnformatted(">");
		}
		ImGui::PopStyleColor();
	}

	void AssetPanel::DrawFilter()
	{
		if (!ImGui::BeginPopup("Filter")) return;
		ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);
		if (ImGui::MenuItem("All", nullptr, m_Query.Kinds.empty()))
		{
			m_Query.Kinds.clear();
			m_IsListOld = true;
		}
		ImGui::Separator();
		for (const AssetKind kind : s_Kinds)
		{
			const std::string label = std::string(GetIcon(kind)) + "  " + GetKindName(kind);
			if (!ImGui::MenuItem(label.c_str(), nullptr, m_Query.Kinds.contains(kind))) continue;
			if (m_Query.Kinds.erase(kind) == 0)
				m_Query.Kinds.insert(kind);
			m_IsListOld = true;
		}
		// Chapter 72d
		ImGui::Separator();
		for (const auto& [filter, name, help] : { std::tuple{ Filter::Unused, "Unused Files", "No scene, prefab, material or model names them, and no code. But code can put a name together" },
			std::tuple{ Filter::Missing, "Missing Files", "Somebody uses these names, but there are no such files" } })
		{
			if (ImGui::MenuItem(name, nullptr, m_Filter == filter))
			{
				m_Filter = m_Filter == filter ? Filter::All : filter;
				m_IsListOld = true;
			}
			ImGui::SetItemTooltip("%s", help);
		}
		ImGui::PopItemFlag();
		ImGui::EndPopup();
	}

	// ----- The tree on the left -----

	void AssetPanel::DrawFolders()
	{
		if (!m_Places.GetFavorites().empty())
		{
			ImGui::TextDisabled("%s  Favorites", Icons::Star);
			for (const std::string& folder : m_Places.GetFavorites())
			{
				if (ImGui::Selectable((std::string(Icons::Folder) + "  " + folder.substr(folder.rfind('/') + 1) + "##Favorite " + folder).c_str(), folder == m_Places.GetFolder()))
					m_Next = [this, folder] { Go(folder); };
				ImGui::SetItemTooltip("%s", folder.c_str());
			}
			ImGui::Separator();
		}
		DrawFolder("assets");
		m_ShowsFolder = false;
	}

	void AssetPanel::DrawFolder(const std::string& folder)
	{
		const std::string& current = m_Places.GetFolder();
		const auto below = m_Subfolders.find(folder);
		ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth;
		if (below == m_Subfolders.end()) flags |= ImGuiTreeNodeFlags_Leaf;
		if (folder == current) flags |= ImGuiTreeNodeFlags_Selected;
		if (folder == "assets") flags |= ImGuiTreeNodeFlags_DefaultOpen;
		if (m_ShowsFolder && current.starts_with(folder + "/"))
			ImGui::SetNextItemOpen(true);
		const bool isOpen = ImGui::TreeNodeEx(folder.c_str(), flags, "%s  %s", Icons::Folder, folder.substr(folder.rfind('/') + 1).c_str());
		if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
			m_Next = [this, folder] { Go(folder); };
		TakeFiles(folder);  // Chapter 72d
		if (m_ShowsFolder && folder == current)
			ImGui::SetScrollHereY();
		if (ImGui::BeginPopupContextItem())
		{
			if (ImGui::MenuItem(m_Places.IsFavorite(folder) ? "Remove from the Favorites" : "Add to the Favorites"))
				m_Next = [this, folder] { m_Places.SwitchFavorite(folder); };
			DrawFileMenu(folder == "assets" ? std::vector<std::string>() : std::vector{ folder }, folder);  // Chapter 72d
			ImGui::EndPopup();
		}
		if (!isOpen) return;
		if (below != m_Subfolders.end())
			for (const std::string& each : below->second) DrawFolder(each);
		ImGui::TreePop();
	}

	void AssetPanel::DrawBottom()
	{
		ImGui::AlignTextToFramePadding();
		const std::string count = std::to_string(m_Items.size()) + (m_Items.size() == 1 ? " item" : " items");
		if (m_Selected.size() > 1)
			ImGui::TextDisabled("%s, %zu selected", count.c_str(), m_Selected.size());
		else if (Pictures.IsWorking())
			ImGui::TextDisabled("%s   %zu pictures to make", count.c_str(), Pictures.CountWaiting());
		else
			ImGui::TextDisabled("%s%s%s", count.c_str(), m_Selected.empty() ? "" : "   ", m_Selected.empty() ? "" : m_Selected.begin()->c_str());
		if (!Options.Tiles) return;
		const float width = 8.0f * ImGui::GetFontSize();
		ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - width);
		ImGui::SetNextItemWidth(width);
		ImGui::SliderFloat("##Size", &Options.TileSize, 4.0f, 14.0f, "", ImGuiSliderFlags_AlwaysClamp);
		ImGui::SetItemTooltip("Size of the tiles");
	}

	// =========================================================================
	// The Files
	// =========================================================================

	void AssetPanel::DrawItems(const Theme& theme)
	{
		if (m_IsListOld || m_Query.Folder != m_Places.GetFolder() || m_Query.Search != m_Search || m_Query.ShowOthers != Options.ShowOthers)
		{
			const bool isOther = m_Query.Folder != m_Places.GetFolder() || m_Query.Search != m_Search;
			m_Query.Folder = m_Places.GetFolder();
			m_Query.Search = m_Search;
			m_Query.ShowOthers = Options.ShowOthers;
			ListItemsAgain();
			m_IsListOld = false;
			if (isOther)
				ImGui::SetScrollY(0.0f);
			// Nothing that nobody sees stays selected
			std::set<std::string> visible;
			for (const AssetItem& item : m_Items)
				if (m_Selected.contains(item.ID)) visible.insert(item.ID);
			m_Selected = std::move(visible);
			if (std::none_of(m_Items.begin(), m_Items.end(), [this](const AssetItem& item) { return item.ID == m_Renamed; }))
				m_Renamed.clear();
		}

		// A press on a file can be the begin of a drag, so the click counts when the button is up. The rectangle begins between the files
		ImGuiMultiSelectFlags flags = ImGuiMultiSelectFlags_ClearOnEscape | ImGuiMultiSelectFlags_ClearOnClickVoid | ImGuiMultiSelectFlags_SelectOnClickRelease;
		flags |= Options.Tiles ? ImGuiMultiSelectFlags_BoxSelect2d | ImGuiMultiSelectFlags_NavWrapX : ImGuiMultiSelectFlags_BoxSelect1d;
		if (ImGui::IsDragDropActive())
			flags &= ~ImGuiMultiSelectFlags_ClearOnEscape;  // It only ends the drag
		const ImGuiMultiSelectIO* io = ImGui::BeginMultiSelect(flags, static_cast<int>(m_Selected.size()), static_cast<int>(m_Items.size()));
		if (m_Renamed.empty())  // The text field gets the focus, and that is no click on another file
			ApplyRequests(*io);
		if (Options.Tiles)
			DrawTiles(theme, *io);
		else
			DrawList(theme, *io);
		ApplyRequests(*ImGui::EndMultiSelect());
		ShowMaterialsLater();  // Chapter 72g
		if (!ImGui::IsDragDropActive())
			m_Dragged.clear();
		m_ScrollTo.clear();

		if (m_Items.empty())
			ImGui::TextDisabled(m_Search[0] != '\0' || !m_Query.Kinds.empty() || m_Filter != Filter::All ? "Nothing found" : "This folder is empty");
	}

	// Chapter 72d
	void AssetPanel::ListItemsAgain()
	{
		m_Query.AllFolders = m_Filter != Filter::All;
		if (m_Filter == Filter::All)
		{
			m_Items = ListItems(m_Watch.Get(), m_Query);
			return;
		}
		// As if the project had only these files
		ProjectFiles files;
		files.Files = m_Filter == Filter::Unused ? FindUnused(m_Watch.Get(), *Uses) : FindMissing(m_Watch.Get(), *Uses);
		if (m_Filter == Filter::Missing) m_Query.Open.clear();  // A model without a file has no parts
		m_Items = ListItems(files, m_Query);
		for (AssetItem& item : m_Items) item.IsMissing = m_Filter == Filter::Missing;
	}

	void AssetPanel::ApplyRequests(const ImGuiMultiSelectIO& io)
	{
		for (const ImGuiSelectionRequest& request : io.Requests)
		{
			m_HasChosen |= request.Selected;  // Also if it was selected before (Chapter 72g)
			if (request.Type == ImGuiSelectionRequestType_SetAll)
			{
				m_Selected.clear();
				for (size_t i = 0; request.Selected && i < m_Items.size(); i++)
					m_Selected.insert(m_Items[i].ID);
				continue;
			}
			const int last = std::min(static_cast<int>(request.RangeLastItem), static_cast<int>(m_Items.size()) - 1);
			for (int i = static_cast<int>(request.RangeFirstItem); i <= last; i++)
			{
				if (request.Selected)
					m_Selected.insert(m_Items[i].ID);
				else
					m_Selected.erase(m_Items[i].ID);
			}
			if (request.Selected && last >= 0)
				m_Main = m_Items[request.RangeDirection < 0 ? static_cast<int>(request.RangeFirstItem) : last].ID;
		}
	}

	// Chapter 72g
	void AssetPanel::ShowMaterialsLater()
	{
		if (!std::exchange(m_HasChosen, false) || GetAssetKind(m_Main) != AssetKind::Material || !m_Selected.contains(m_Main)) return;
		std::vector<std::string> materials = GetSelected(m_Main);
		std::erase_if(materials, [](const std::string& id) { return GetAssetKind(id) != AssetKind::Material; });
		if (!materials.empty())
			m_Next = [this, materials] { ShowMaterials(materials); };
	}

	// Whoever gets them takes what fits. Only a folder takes everything (Chapter 72d)
	std::vector<std::string> AssetPanel::GetSelected(const std::string& first) const
	{
		std::vector<std::string> ids;
		for (const AssetItem& item : m_Items)
		{
			if (item.IsMissing || (item.ID != first && !(m_Selected.contains(first) && m_Selected.contains(item.ID)))) continue;
			ids.insert(item.ID == first ? ids.begin() : ids.end(), item.ID);
		}
		return ids;
	}

	// Lines that ImGui has to see, also if they are not visible
	static void Include(ImGuiListClipper& clipper, const std::vector<AssetItem>& items, const std::string& id, int columns)
	{
		if (id.empty()) return;
		const auto item = std::find_if(items.begin(), items.end(), [&](const AssetItem& each) { return each.ID == id; });
		if (item != items.end())
			clipper.IncludeItemByIndex(static_cast<int>(item - items.begin()) / columns);
	}

	// What mouse and keyboard do with the item that was drawn last
	void AssetPanel::UseItem(const AssetItem& item)
	{
		const bool isDouble = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
		const bool isEntered = ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
		if (isDouble || isEntered)
			OpenLater(item);
		if (item.ID == m_ScrollTo)
			ImGui::SetScrollHereY();
		if (item.ID != m_Renamed)
			DragAssets(GetSelected(item.ID));
		if (item.Kind == AssetKind::Folder)
			TakeFiles(item.ID);  // Chapter 72d
		if (ImGui::IsItemActive() && ImGui::IsDragDropActive())
			m_Dragged = item.ID;
	}

	// Shows the parts of a model
	void AssetPanel::DrawArrow(const AssetItem& item, float x, float y)
	{
		if (item.Kind != AssetKind::Model) return;
		const bool isOpen = m_Query.Open.contains(item.ID);
		ImGui::SetCursorScreenPos(ImVec2(x, y));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
		if (ImGui::ArrowButtonEx("##Parts", isOpen ? ImGuiDir_Down : ImGuiDir_Right, ImVec2(ImGui::GetFontSize(), ImGui::GetFontSize())))
		{
			m_Next = [this, id = item.ID]
			{
				if (m_Query.Open.erase(id) == 0)
					m_Query.Open.insert(id);
				m_IsListOld = true;
			};
		}
		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		ImGui::SetItemTooltip(isOpen ? "Hide its parts" : "Show its meshes, materials and textures");
	}

	// The picture of the asset, or the icon of its kind (Chapter 72b)
	void AssetPanel::DrawPicture(const AssetItem& item, const Theme& theme, const ImVec2& corner, const ImVec2& size)
	{
		ImDrawList* list = ImGui::GetWindowDrawList();
		const bool canShow = Previews::CanShow(item.Kind) && !item.IsMissing;
		if (const VizEngine::Texture* picture = canShow ? Pictures.Get(item.ID, ImGui::GetTime()) : nullptr)
		{
			Editor::DrawPicture(*picture, corner, size);  // Chapter 72g
			return;
		}
		const float iconSize = 0.45f * size.x;
		const char* icon = GetIcon(item.Kind);
		const ImVec2 text = ImGui::GetFont()->CalcTextSizeA(iconSize, FLT_MAX, 0.0f, icon);
		const bool isFaulty = canShow && Pictures.IsFaulty(item.ID, ImGui::GetTime());
		list->AddText(ImGui::GetFont(), iconSize, corner + 0.5f * (size - text), isFaulty || item.IsMissing ? ImGui::GetColorU32(ImGuiCol_TextDisabled) : GetColor(item.Kind, theme), icon);
	}

	// Chapter 72c
	static std::string DescribeFile(const AssetItem& item)
	{
		std::string text;
		const std::filesystem::path file = VizEngine::Paths::Resolve(GetFile(item.ID));
		glm::ivec2 size(0);
		if (item.Kind == AssetKind::Texture && item.IsPart)
		{
			if (const auto texture = GetModelTexture(item.ID))
				size = { texture->GetWidth(), texture->GetHeight() };
		}
		else if (item.Kind == AssetKind::Texture || item.Kind == AssetKind::Sky)
			size = VizEngine::Image::ReadSize(file);
		if (size.x > 0)
			text = fmt::format("{} x {} pixels", size.x, size.y);

		std::error_code error;
		if (const std::uintmax_t bytes = std::filesystem::file_size(file, error); !error && !item.IsPart && item.Kind != AssetKind::Folder)
			text += (text.empty() ? "" : ", ") + (bytes < 1000000 ? fmt::format("{:.1f} KB", bytes / 1e3) : fmt::format("{:.1f} MB", bytes / 1e6));
		return text;
	}

	void AssetPanel::DrawTooltip(const AssetItem& item)
	{
		if (!ImGui::BeginItemTooltip()) return;
		if (Pictures.Options.ShowLarge && Previews::CanShow(item.Kind) && !item.IsMissing)
		{
			if (const VizEngine::Texture* picture = Pictures.Get(item.ID, ImGui::GetTime()))
				DrawLargePicture(*picture, Pictures.Options.LargeSize * ImGui::GetFontSize());
		}
		ImGui::TextUnformatted(item.ID.c_str());
		if (m_Facts.first != item.ID || ImGui::IsWindowAppearing())
			m_Facts = { item.ID, DescribeFile(item) };
		if (!m_Facts.second.empty())
			ImGui::TextDisabled("%s", m_Facts.second.c_str());
		if (const FilesBehind* files = Pictures.GetFiles(item.ID); files && files->Files.size() > 1)
			ImGui::TextDisabled("Uses %zu other files", files->Files.size() - 1);
		// Chapter 72d
		if (item.IsMissing)
			ImGui::TextUnformatted("There is no such file");
		if (const size_t count = item.IsPart ? 0 : Uses->GetUsers(item.ID).size(); count > 0)
			ImGui::TextDisabled(count == 1 ? "Used by 1 file" : "Used by %zu files", count);
		if (const size_t count = item.IsPart || !ShowsCode ? 0 : Uses->GetCode(item.ID).size(); count > 0)
			ImGui::TextDisabled(count == 1 ? "In 1 line of the code" : "In %zu lines of the code", count);
		ImGui::EndTooltip();
	}

	// Lies on the tile, so a drag here does not take the file along
	void AssetPanel::TurnPicture(const AssetItem& item, const ImVec2& corner, const ImVec2& size)
	{
		if (Pictures.GetTurned() != item.ID) return;
		ImGui::SetCursorScreenPos(corner);
		ImGui::InvisibleButton("##Turn", size);
		if (ImGui::IsItemActive())
			Pictures.Turn(-0.7f * ImGui::GetIO().MouseDelta.x, 0.7f * ImGui::GetIO().MouseDelta.y);
		if (ImGui::IsItemHovered())
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
		ImGui::GetWindowDrawList()->AddRect(corner, corner + size, ImGui::GetColorU32(ImGuiCol_CheckMark), ImGui::GetStyle().FrameRounding, 0, 2.0f);
		const bool isElsewhere = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsItemHovered();
		if (isElsewhere || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			m_Next = [this, time = ImGui::GetTime()] { Pictures.StopTurning(time); };
	}

	void AssetPanel::DrawList(const Theme& theme, const ImGuiMultiSelectIO& io)
	{
		const bool isSearch = m_Search[0] != '\0';
		if (!ImGui::BeginTable("List", 3, ImGuiTableFlags_Resizable | ImGuiTableFlags_NoBordersInBody)) return;
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
		ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthFixed | (Options.ShowKind ? 0 : ImGuiTableColumnFlags_Disabled), 5.0f * ImGui::GetFontSize());
		ImGui::TableSetupColumn("Folder", ImGuiTableColumnFlags_WidthStretch | (isSearch ? 0 : ImGuiTableColumnFlags_Disabled), 2.0f);
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_Items.size()));
		if (io.RangeSrcItem >= 0)
			clipper.IncludeItemByIndex(std::min(static_cast<int>(io.RangeSrcItem), static_cast<int>(m_Items.size()) - 1));
		Include(clipper, m_Items, m_Dragged, 1);
		Include(clipper, m_Items, m_ScrollTo, 1);
		Include(clipper, m_Items, m_Renamed, 1);
		const float letter = ImGui::GetFontSize();
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				const AssetItem& item = m_Items[i];
				ImGui::PushID(item.ID.c_str());
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				const ImVec2 corner = ImGui::GetCursorScreenPos();
				ImGui::SetNextItemSelectionUserData(i);
				ImGui::SetNextItemAllowOverlap();
				ImGui::Selectable("##Item", m_Selected.contains(item.ID), ImGuiSelectableFlags_SpanAllColumns);
				UseItem(item);
				DrawTooltip(item);
				ImGui::SameLine(0.0f, 0.0f);
				DrawArrow(item, corner.x, corner.y);
				const float left = corner.x + (item.IsPart ? 2.4f : 1.2f) * letter;
				ImGui::GetWindowDrawList()->AddText(ImVec2(left, corner.y), GetColor(item.Kind, theme), GetIcon(item.Kind));
				ImGui::SetCursorScreenPos(ImVec2(left + 1.6f * letter, corner.y));
				if (item.ID == m_Renamed)
					DrawName(item, -FLT_MIN);  // Chapter 72d
				else
					ImGui::TextUnformatted(FitEnd(item.Name, ImGui::GetContentRegionAvail().x).c_str());
				if (ImGui::TableNextColumn())
					ImGui::TextDisabled("%s", GetKindName(item.Kind));
				if (ImGui::TableNextColumn())
					ImGui::TextDisabled("%s", FitEnd(GetFolder(item.ID), ImGui::GetContentRegionAvail().x).c_str());
				ImGui::PopID();
			}
		}
		ImGui::EndTable();
	}

	void AssetPanel::DrawTiles(const Theme& theme, const ImGuiMultiSelectIO& io)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		const float letter = ImGui::GetFontSize(), line = ImGui::GetTextLineHeight();
		const float padding = 0.3f * letter;
		const float width = Options.TileSize * letter;
		const float picture = 0.9f * width;
		const ImVec2 size(width, picture + (Options.ShowKind ? 3.0f : 2.0f) * line + 2.0f * padding);
		const float gap = style.ItemSpacing.x;
		const int columns = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + gap) / (width + gap)));
		const int rows = (static_cast<int>(m_Items.size()) + columns - 1) / columns;

		ImGuiListClipper clipper;
		clipper.Begin(rows, size.y + gap);
		if (io.RangeSrcItem >= 0 && !m_Items.empty())
			clipper.IncludeItemByIndex(std::min(static_cast<int>(io.RangeSrcItem) / columns, rows - 1));
		Include(clipper, m_Items, m_Dragged, columns);
		Include(clipper, m_Items, m_ScrollTo, columns);
		Include(clipper, m_Items, m_Renamed, columns);
		const ImVec2 start = ImGui::GetCursorScreenPos();
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart * columns; i < std::min(clipper.DisplayEnd * columns, static_cast<int>(m_Items.size())); i++)
			{
				const AssetItem& item = m_Items[i];
				const ImVec2 corner = start + ImVec2(static_cast<float>(i % columns) * (width + gap), static_cast<float>(i / columns) * (size.y + gap));
				const ImVec2 end = corner + size;
				ImGui::PushID(item.ID.c_str());
				ImGui::SetCursorScreenPos(corner);

				ImDrawList* list = ImGui::GetWindowDrawList();
				list->AddRectFilled(corner, end, ImGui::GetColorU32(ImGuiCol_FrameBg, item.IsPart ? 0.5f : 1.0f), style.FrameRounding);
				ImGui::SetNextItemSelectionUserData(i);
				ImGui::SetNextItemAllowOverlap();
				ImGui::Selectable("##Item", m_Selected.contains(item.ID), ImGuiSelectableFlags_None, size);
				UseItem(item);
				DrawTooltip(item);

				DrawPicture(item, theme, corner, ImVec2(width, picture));
				TurnPicture(item, corner, ImVec2(width, picture));

				// Two lines. The end of a name says more than the middle, such as brick_wall_diff.jpg
				const float space = width - 2.0f * padding;
				const char* text = item.Name.c_str();
				const char* rest = text;
				ImGui::GetFont()->CalcTextSizeA(letter, space, 0.0f, text, nullptr, &rest);
				const ImVec2 place = corner + ImVec2(padding, picture + padding);
				const bool isRenamed = item.ID == m_Renamed;  // Chapter 72d
				if (isRenamed)
				{
					ImGui::SetCursorScreenPos(place);
					DrawName(item, space);
				}
				if (!isRenamed)
					list->AddText(place, ImGui::GetColorU32(ImGuiCol_Text), text, rest);
				if (!isRenamed && *rest)
					list->AddText(place + ImVec2(0.0f, line), ImGui::GetColorU32(ImGuiCol_Text), FitEnd(rest, space).c_str());
				if (Options.ShowKind)
					list->AddText(place + ImVec2(0.0f, 2.0f * line), ImGui::GetColorU32(ImGuiCol_TextDisabled), GetKindName(item.Kind));
				DrawArrow(item, end.x - letter - padding, corner.y + padding);
				ImGui::PopID();
			}
		}
	}

	void AssetPanel::DrawMenu()
	{
		if (!ImGui::BeginPopup("Menu")) return;
		const auto item = std::find_if(m_Items.begin(), m_Items.end(), [this](const AssetItem& each) { return each.ID == m_Main; });
		if (item == m_Items.end() || !m_Selected.contains(m_Main))
		{
			ImGui::TextDisabled("%s", m_Places.GetFolder().c_str());
			DrawFileMenu({}, m_Places.GetFolder());  // Chapter 72d
			ImGui::EndPopup();
			return;
		}
		if (item->IsMissing)
		{
			if (ImGui::MenuItem("Use Another File...", nullptr, false, m_CanAdd))
				UseAnotherFile(item->ID);
			if (ImGui::MenuItem("Copy the Path"))
				ImGui::SetClipboardText(item->ID.c_str());
			ImGui::EndPopup();
			return;
		}

		if (item->Kind == AssetKind::Folder || item->Kind == AssetKind::Scene)
		{
			if (ImGui::MenuItem("Open", nullptr, false, item->Kind == AssetKind::Folder || m_CanAdd))
				OpenLater(*item);
		}
		std::vector<std::string> objects = GetSelected(item->ID);
		std::erase_if(objects, [](const std::string& id) { return !CanCreateFrom(id); });
		if (!objects.empty() && ImGui::MenuItem("Add to the Scene", nullptr, false, m_CanAdd))
			m_Next = [this, objects] { AddToScene(objects); };
		if (item->Kind == AssetKind::Folder && ImGui::MenuItem(m_Places.IsFavorite(item->ID) ? "Remove from the Favorites" : "Add to the Favorites"))
			m_Places.SwitchFavorite(item->ID);
		// Chapter 72b
		if (Options.Tiles && Pictures.Options.Show && Previews::CanTurn(item->Kind))
		{
			if (ImGui::MenuItem("Turn the Picture"))
				m_Next = [this, id = item->ID, time = ImGui::GetTime()] { Pictures.StartTurning(id, time); };
			if (ImGui::MenuItem("Reset the Picture", nullptr, false, Pictures.Angles.IsChanged(item->ID)))
				Pictures.Angles.Reset(item->ID);
		}
		if (m_Search[0] != '\0' && ImGui::MenuItem("Show in Its Folder"))
			m_Next = [this, id = item->ID] { Show(id); };
		if (ImGui::MenuItem("Copy the Path"))
			ImGui::SetClipboardText(item->ID.c_str());
		if (const std::vector<std::string> files = GetSelectedFiles(); !files.empty())
			DrawFileMenu(files, m_Places.GetFolder());  // Chapter 72d
		ImGui::EndPopup();
	}

	// ----- Changing files (Chapter 72d) -----

	std::vector<std::string> AssetPanel::GetSelectedFiles() const
	{
		std::vector<std::string> paths;
		for (const AssetItem& item : m_Items)
		{
			if (item.IsPart || !m_Selected.contains(item.ID)) continue;
			// A search can show a folder and a file in it
			const auto isInside = [&](const std::string& other) { return item.ID.starts_with(other + "/"); };
			if (std::none_of(m_Selected.begin(), m_Selected.end(), isInside)) paths.push_back(item.ID);
		}
		return paths;
	}

	void AssetPanel::StartRenaming(const std::string& path)
	{
		// The name could be in another folder, and a new one is not in the list yet
		if (std::none_of(m_Items.begin(), m_Items.end(), [&](const AssetItem& item) { return item.ID == path; }))
		{
			Refresh();
			Show(path);
		}
		const std::string name = path.substr(path.rfind('/') + 1);
		m_Renamed = path;
		const std::vector<std::string>& folders = m_Watch.Get().Folders;
		m_NewName = std::binary_search(folders.begin(), folders.end(), path) ? name : name.substr(0, name.rfind('.'));
		m_IsRenamingNew = true;
		m_ScrollTo = path;
	}

	// The name as a text field
	void AssetPanel::DrawName(const AssetItem& item, float width)
	{
		if (std::exchange(m_IsRenamingNew, false))
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(width);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));
		VizEngine::Engine::Get().GetUIManager().InputText("##Name", m_NewName);
		ImGui::PopStyleVar();

		// Enter, or a click somewhere else. Escape has given back the old text already
		if (ImGui::IsItemDeactivated())
		{
			const std::string ending = item.Kind == AssetKind::Folder || item.Name.find('.') == std::string::npos ? "" : item.Name.substr(item.Name.rfind('.'));
			if (const std::string name = m_NewName + ending; name != item.Name)
				m_Next = [this, path = item.ID, name] { RenameFile(path, name); };
			m_Renamed.clear();
		}
	}

	// The last item is a folder, and files can be dropped on it
	void AssetPanel::TakeFiles(const std::string& folder)
	{
		if (ImGui::IsItemHovered()) m_Pointed = folder;  // Chapter 72e
		TakeEntities(folder);  // Chapter 72h
		std::vector<std::string> paths = GetDraggedAssets();
		std::erase_if(paths, [&](const std::string& path) { return GetFile(path) != path || path == folder || GetFolder(path) == folder || !path.starts_with("assets/"); });
		if (paths.empty() || !ImGui::BeginDragDropTarget()) return;
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(AssetPayload, ImGuiDragDropFlags_AcceptBeforeDelivery))
		{
			if (!m_CanAdd)
				ShowDropFault(NoAssetsInGame);
			else if (payload->IsDelivery())
				m_Next = [this, paths, folder] { MoveFiles(paths, folder); };
		}
		ImGui::EndDragDropTarget();
	}

	void AssetPanel::Rename(const NewNames& names)
	{
		m_Places.Rename(names);
		Pictures.Angles.Rename(names);
		for (const std::string& id : std::exchange(m_Selected, {})) m_Selected.insert(GetNewName(id, names));
		for (const std::string& id : std::exchange(m_Query.Open, {})) m_Query.Open.insert(GetNewName(id, names));
		m_Main = m_ScrollTo = GetNewName(m_Main, names);
	}

	// Lines of the hierarchy become prefabs
	void AssetPanel::TakeEntities(const std::string& folder)
	{
		const ImGuiPayload* dragged = ImGui::GetDragDropPayload();
		if (!dragged || !dragged->IsDataType(EntityPayload) || !ImGui::BeginDragDropTarget()) return;
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(EntityPayload, ImGuiDragDropFlags_AcceptBeforeDelivery))
		{
			const auto* first = static_cast<const entt::entity*>(payload->Data);
			const std::vector<entt::entity> entities(first, first + payload->DataSize / sizeof(entt::entity));
			if (const std::string fault = m_CanAdd ? CheckPrefabs(entities) : NoAssetsInGame; !fault.empty())
				ShowDropFault(fault);
			else if (payload->IsDelivery())
				m_Next = [this, entities, folder]
				{
					MakePrefabs(entities, folder);
					Refresh();  // The new files are selected. Nothing that is not in the list stays selected
				};
		}
		ImGui::EndDragDropTarget();
	}

	void AssetPanel::Refresh()
	{
		m_Watch.Refresh();
		m_Subfolders = GetSubfolders(m_Watch.Get());
		m_IsListOld = true;
	}

	void AssetPanel::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Assets", Options)
			.Field("Tiles", &AssetOptions::Tiles).Help("Otherwise, the files are a list")
			.Field("Tile Size", &AssetOptions::TileSize, { 4.0f, 14.0f })
			.Field("Folder Tree", &AssetOptions::ShowFolders)
			.Field("Kind", &AssetOptions::ShowKind).Help("Say what each file is")
			.Field("Other Files", &AssetOptions::ShowOthers).Help("Also files that the engine does not know");
		// Chapter 72b
		file.AddGroup("Previews", Pictures.Options)
			.Field("Pictures", &PreviewOptions::Show).Help("Pictures instead of icons. For models, prefabs and materials, the editor has to load the files once")
			.Color("Background of the Pictures", &PreviewOptions::Background)
			// Chapter 72c
			.Field("Large Picture", &PreviewOptions::ShowLarge).Help("Where the mouse rests")
			.Field("Size of the Large Picture", &PreviewOptions::LargeSize, { 8.0f, 40.0f }).Help("In letters")
			.Field("Keep Pictures", &PreviewOptions::Keep).Help("On the disk, so that they are there at once after the next start")
			.Field("Limit for Kept Pictures", &PreviewOptions::Limit, { 10.0f, 5000.0f }).Help("Megabytes. At the start, the editor deletes what nobody has looked at for the longest time");
	}
}

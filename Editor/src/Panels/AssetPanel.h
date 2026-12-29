// Editor/src/Panels/AssetPanel.h
// Chapter 72: Asset Browser — the files of the project, to find them and to drag them to where they are needed.
// Chapter 72b: Previews — pictures instead of icons, and a mode to turn what is on them.
// Chapter 72c: Thumbnails — also of textures, skies and scenes, and a large one at the mouse.
// Chapter 72d: Changing Files — a name that can be written, folders as targets, unused and missing files.
// Chapter 72e: Importing Files — GetDropFolder.
// Chapter 72f: File Dialog — GetOpenFolder.
// Chapter 72g: Materials — tells which materials somebody has clicked.
// Chapter 72h: New Assets — entities can be dropped on a folder.

#pragma once

#include "Core/AssetList.h"
#include "Core/AssetUsers.h"
#include "Core/BrowserPlaces.h"
#include "Core/Previews.h"
#include "Core/Theme.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Scene.h>

#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct ImGuiMultiSelectIO;
struct ImVec2;

namespace Editor
{
	struct AssetOptions
	{
		bool Tiles = true;         // Otherwise a list
		float TileSize = 6.0f;     // In letters
		bool ShowFolders = true;   // The tree on the left
		bool ShowKind = true;
		bool ShowOthers = false;   // Files that the engine does not know
	};

	class AssetPanel
	{
	public:
		AssetOptions Options;
		Previews Pictures{ VizEngine::Paths::GetUserFile(".angles.json"), VizEngine::Paths::GetUserFile(".pictures") };  // Chapter 72b

		static constexpr const char* Name = "Assets";

		// What the panel cannot do itself
		std::function<void(const std::string& path)> OpenScene;
		std::function<void(const std::vector<std::string>& ids)> AddToScene;

		// Chapter 72d
		std::function<void(const std::string& path, const std::string& name)> RenameFile;
		std::function<void(const std::vector<std::string>& paths, const std::string& folder)> MoveFiles;
		std::function<void(const std::string& path)> UseAnotherFile;  // A missing one
		std::function<void(const std::vector<std::string>& paths, const std::string& folder)> DrawFileMenu;
		const ProjectUses* Uses = nullptr;
		bool ShowsCode = true;  // In the tooltip

		std::function<void(const std::vector<std::string>& ids)> ShowMaterials;  // Chapter 72g. The first one is the main one

		// Chapter 72h
		std::function<std::string(const std::vector<entt::entity>& entities)> CheckPrefabs;  // Why it is not possible, or an empty text
		std::function<void(const std::vector<entt::entity>& entities, const std::string& folder)> MakePrefabs;

		void Load() { m_Places.Load(); Pictures.Angles.Load(); }

		/** @param canAdd False while the game plays */
		void Draw(bool& isOpen, bool canAdd, const Theme& theme);

		/** Goes to the folder of an asset and selects it. */
		void Show(const std::string& id);

		// Chapter 72d
		/** The last panel that the user has clicked. It stays so while a menu is open. */
		bool HasFocus() const { return m_HasFocus; }
		bool IsVisible() const { return m_IsVisible; }
		bool ShowsMissing() const { return m_Filter == Filter::Missing; }

		/** Files and folders, also missing ones. No parts of models, and nothing that is inside of another one. */
		std::vector<std::string> GetSelectedFiles() const;
		void StartRenaming(const std::string& path);
		void Rename(const NewNames& names);  // They have other names now
		void Refresh();
		const ProjectFiles& GetFiles() const { return m_Watch.Get(); }
		void OnNewUses() { m_IsListOld |= m_Filter != Filter::All; }

		/** For files of another program: the one below the mouse, or the open one (Chapter 72e). */
		const std::string& GetDropFolder() const { return m_Pointed.empty() ? m_Places.GetFolder() : m_Pointed; }

		const std::string& GetOpenFolder() const { return m_Places.GetFolder(); }  // The open one (Chapter 72f)

		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		void DrawTop();
		void DrawWay();
		void DrawFilter();
		void DrawFolders();
		void DrawFolder(const std::string& folder);
		void DrawBottom();

		void DrawItems(const Theme& theme);
		void DrawList(const Theme& theme, const ImGuiMultiSelectIO& io);
		void DrawTiles(const Theme& theme, const ImGuiMultiSelectIO& io);
		void UseItem(const AssetItem& item);
		void DrawArrow(const AssetItem& item, float x, float y);
		void DrawPicture(const AssetItem& item, const Theme& theme, const ImVec2& corner, const ImVec2& size);
		void TurnPicture(const AssetItem& item, const ImVec2& corner, const ImVec2& size);
		void DrawTooltip(const AssetItem& item);  // Chapter 72c
		void DrawMenu();
		void DrawName(const AssetItem& item, float width);  // Chapter 72d
		void TakeFiles(const std::string& folder);
		void TakeEntities(const std::string& folder);  // Chapter 72h
		void ListItemsAgain();
		void ApplyRequests(const ImGuiMultiSelectIO& io);
		std::vector<std::string> GetSelected(const std::string& first) const;

		void Go(const std::string& folder);
		void Open(const AssetItem& item);
		void OpenLater(const AssetItem& item) { m_Next = [this, item] { Open(item); }; }

		ProjectWatch m_Watch;
		BrowserPlaces m_Places{ VizEngine::Paths::GetUserFile(".assets.json") };
		std::map<std::string, std::vector<std::string>> m_Subfolders;

		AssetQuery m_Query;
		char m_Search[128] = "";
		std::vector<AssetItem> m_Items;
		bool m_IsListOld = true;

		std::set<std::string> m_Selected;
		std::string m_Main;          // The one that was selected last
		std::string m_Dragged;       // Its line stays alive, also if somebody scrolls
		std::string m_ScrollTo;
		bool m_ShowsFolder = true;   // Open the tree down to the folder
		bool m_CanAdd = true;
		std::pair<std::string, std::string> m_Facts;  // About the asset in the tooltip, because reading its file takes time (Chapter 72c)

		// Chapter 72d
		enum class Filter { All, Unused, Missing };
		Filter m_Filter = Filter::All;
		bool m_HasFocus = false;
		bool m_IsVisible = false;
		std::string m_Renamed;       // Its name is a text field
		std::string m_NewName;       // Without the ending, which says what the file is
		bool m_IsRenamingNew = false;
		bool m_HasChosen = false;    // In this frame (Chapter 72g)
		void ShowMaterialsLater();
		std::string m_Pointed;       // The folder below the mouse (Chapter 72e)

		std::function<void()> m_Next;  // After the list, because it can change it
	};
}

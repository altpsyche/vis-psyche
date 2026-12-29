// Editor/src/Panels/AssetPanel.h
// Chapter 72: Asset Browser — the files of the project, to find them and to drag them to where they are needed.
// Chapter 72b: Previews — pictures instead of icons, and a mode to turn what is on them.
// Chapter 72c: Thumbnails — also of textures, skies and scenes, and a large one at the mouse.

#pragma once

#include "Core/AssetList.h"
#include "Core/BrowserPlaces.h"
#include "Core/Previews.h"
#include "Core/Theme.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>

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

		void Load() { m_Places.Load(); Pictures.Angles.Load(); }

		/** @param canAdd False while the game plays */
		void Draw(bool& isOpen, bool canAdd, const Theme& theme);

		/** Goes to the folder of an asset and selects it. */
		void Show(const std::string& id);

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
		std::function<void()> m_Next;  // After the list, because it can change it
	};
}

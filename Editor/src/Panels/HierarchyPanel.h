// Editor/src/Panels/HierarchyPanel.h
// Chapter 69: Scene Hierarchy — the entities of the scene as a tree.
// Chapter 69b: Editing Entities — renaming in the line, and a menu on a right click.
// Chapter 69c: Changes in Copies — a mark at changed parts of a prefab copy.
// Chapter 70: Inspector — an entity can be dragged to a field, and dragging does not select it.
// Chapter 71b: Viewport Helpers — components of the game can have their own icon.
// Chapter 71c: Hiding and Locking — an eye and a lock in each line, only for the editor.
// Chapter 72: Asset Browser — models and prefabs can be dropped into the tree.

#pragma once

#include "Core/HierarchyLines.h"
#include "Core/SceneDocument.h"
#include "Core/Selection.h"
#include "Core/Theme.h"
#include "Core/Visibility.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Scene.h>

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

struct ImGuiMultiSelectIO;

namespace Editor
{
	// Chapter 70
	const char* GetIcon(const VizEngine::Scene& scene, entt::entity entity);
	inline constexpr const char* EntityPayload = "Entities";  // While they are dragged: a list of entt::entity

	struct HierarchyOptions : LineOptions
	{
		bool ShowIcons = true;
		bool ShowKind = true;
		bool ShowCount = false;
		bool ShowGuides = true;
		bool Stripes = false;
		bool ShowChanges = true;  // Chapter 69c
		bool AlwaysMarks = false;  // Eyes and locks, also in lines that have none (Chapter 71c)
		float RowHeight = 1.3f;  // In letters

		bool Follow = true;
		bool KeepPlace = true;
	};

	class HierarchyPanel
	{
	public:
		HierarchyOptions Options;

		static constexpr const char* Name = "Hierarchy";

		void Draw(bool& isOpen, VizEngine::Scene& scene, Selection& selection, Visibility& visibility, const Theme& theme, const PartChangeMap& changes);
		void DescribeOptions(VizEngine::FieldFile& file);

		// Chapter 69b
		/** False if the search, an option or a closed branch hides it. */
		bool HasLine(VizEngine::Scene& scene, entt::entity entity) const;
		/** Open the branches above the main entity, and scroll to it. A search that does not find it ends. */
		void ShowMain(VizEngine::Scene& scene, const Selection& selection);
		/** Its line becomes a text field. */
		void StartRenaming(VizEngine::Scene& scene, entt::entity entity);
		/** What is in the menu of a right click. isOnLine is false in the empty space. */
		std::function<void(bool isOnLine)> DrawMenu;

		// Chapter 72
		std::function<void(const std::vector<std::string>& assets, entt::entity parent, entt::entity before)> AddAssets;
		bool CanAddAssets = true;  // Not while the game plays

	private:
		void DrawTop(VizEngine::Scene& scene, const Selection& selection);
		void DrawLines(VizEngine::Scene& scene, Selection& selection, const Theme& theme);
		void DrawLine(VizEngine::Scene& scene, Selection& selection, const Theme& theme, int index);
		void DrawVisibility(Mark mark, VizEngine::Scene& scene, const Selection& selection, const Theme& theme, entt::entity entity, bool isLineHovered);
		void DrawNameField(VizEngine::Scene& scene, entt::entity entity);
		void CountChanges(VizEngine::Scene& scene, const PartChangeMap& changes);
		void DrawMark(const Theme& theme, const HierarchyLine& line) const;
		void ApplyRequests(Selection& selection, const ImGuiMultiSelectIO& io) const;
		void DropOnLine(VizEngine::Scene& scene, const Theme& theme, const HierarchyLine& line);
		void DropBelowAll(VizEngine::Scene& scene, const Theme& theme, float top);
		bool Drop(VizEngine::Scene& scene, entt::entity parent, entt::entity before);
		bool DropAssets(VizEngine::Scene& scene, entt::entity parent, entt::entity before);  // Chapter 72
		std::function<void()> m_Next;

		std::vector<HierarchyLine> m_Lines;  // New in each frame
		std::set<VizEngine::UUID> m_Open;    // The branches
		char m_Search[128] = "";

		entt::entity m_Focus = entt::null;   // Its line gets the keyboard next
		bool m_ScrollToMain = false;
		std::string m_DropFault;             // Why the dragged entities cannot go where the mouse is
		std::string m_NextDropFault;

		// Chapter 69b
		entt::entity m_Renamed = entt::null;
		bool m_IsRenamingNew = false;  // The field gets the keyboard
		std::string m_NewName;
		entt::entity m_Hovered = entt::null;
		bool m_IsMenuOnLine = false;

		// Chapter 69c
		const PartChangeMap* m_Changes = nullptr;   // Only while it draws
		Visibility* m_Visibility = nullptr;         // The same (Chapter 71c)
		std::map<entt::entity, int> m_ChangesInside;  // For each copy, how many of its parts are changed or gone
	};
}

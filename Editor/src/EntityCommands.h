// Editor/src/EntityCommands.h
// Chapter 69b: Editing Entities — the menus Edit and Create, and the question before deleting.
// Chapter 69c: Changes in Copies — the menu Prefab, and the question before a file is written.
// Chapter 69d: Missing Prefabs — new parts, and another file for copies whose file is missing.
// Chapter 70b: Values of Copies — the question before one value is written, and Save as Prefab.
// Chapter 70e: Undo System — tells the history which file it is going to write.
// Chapter 71c: Hiding and Locking — the menu Visibility.
// Chapter 71f: Play Mode — writes no files while the game plays.
// Chapter 72: Asset Browser — entities from assets, at any place in the tree.
// Chapter 72h: New Assets — prefabs from entities that are dropped on a folder.

#pragma once

#include "Commands.h"
#include "Core/CopyChanges.h"
#include "Core/History.h"
#include "Core/SceneEditing.h"
#include "Core/Selection.h"
#include "Core/Theme.h"
#include "Panels/FilePlace.h"
#include "Panels/HierarchyPanel.h"
#include "Panels/ViewportPanel.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Prefab.h>

#include <functional>
#include <string>
#include <vector>

namespace Editor
{
	class EntityCommands
	{
	public:
		EditingOptions Options;

		/** Shows the file of a copy in the browser (Chapter 72). */
		std::function<void(const std::string& id)> ShowAsset;

		bool CanWriteFiles = true;  // Not while the game plays (Chapter 71f)

		/** @param showFault Tells the user why something is impossible */
		EntityCommands(Selection& selection, Visibility& visibility, HierarchyPanel& hierarchy, const ViewportPanel& viewport, History& history,
			std::function<void(const std::string&)> showFault);

		void AddCommands(std::vector<Command>& commands);
		void DescribeOptions(VizEngine::FieldFile& file);

		/** The prefabs in the menu Create, and the question before deleting. */
		void Draw(const Theme& theme);

		/** For a right click in the hierarchy. On a line, Create puts the new entity below it. */
		void DrawMenu(const std::vector<Command>& commands, bool isOnLine);

		/**
		 * Write one change into a file, after the question if there is one (Chapter 70b).
		 * @param copy Its file, see VizEngine::ApplyValue()
		 */
		void Apply(const ChangeLine& change, entt::entity copy);

		/**
		 * Entities from models, prefabs and meshes (Chapter 72).
		 * @param before As in CheckMove()
		 */
		void Add(const std::vector<std::string>& assets, entt::entity parent = entt::null, entt::entity before = entt::null);

		// Chapter 72h
		/** None of them is below another one. @return Why they cannot become prefabs, or an empty text */
		std::string CheckPrefabs(const std::vector<entt::entity>& entities) const;
		/** One file for each entity, with its name. */
		void MakePrefabs(const std::vector<entt::entity>& entities, const std::string& folder);

		/** Select what a command has made, or tell why it has made nothing. */
		void Show(const EditResult& result);

	private:
		void Create(NewEntity kind);
		void DrawPrefabs();
		void Copy();
		void Paste(bool isBelow);
		void Delete(bool isCut);
		void DeleteNow();
		void DrawDeleteQuestion(const Theme& theme);
		void Select(const std::vector<entt::entity>& entities);

		// Chapter 69c
		entt::entity GetOuterCopy() const;  // That the main entity belongs to, or entt::null
		void RevertParts();
		void DrawFileMenus();  // Chapter 71f
		void DrawApplyMenu();
		void DrawApplyQuestion(const Theme& theme);
		void DrawAddMenu();        // Chapter 69d
		void DrawOtherFileMenu();
		void DrawOtherFileQuestion(const Theme& theme);

		// Chapter 70b
		void ApplyNow();
		void DrawValueQuestion(const Theme& theme);
		void SaveAsPrefab();
		void DrawSaveAsPrefab();

		// Chapter 71c
		void AddVisibilityCommands(std::vector<Command>& commands);
		std::vector<entt::entity> GetMainFirst() const;

		Selection& m_Selection;
		Visibility& m_Visibility;
		HierarchyPanel& m_Hierarchy;
		const ViewportPanel& m_Viewport;
		History& m_History;  // Chapter 70e
		std::function<void(const std::string&)> m_ShowFault;

		bool m_IsBelow = false;        // Create below the main entity
		bool m_IsQuestionNew = false;
		bool m_IsCut = false;
		std::vector<std::string> m_Prefabs;  // Read when the menu opens

		// Chapter 69c
		VizEngine::UUID m_Applied;  // The root of the copy whose file is written
		bool m_IsApplyNew = false;
		bool m_WithRootValues = false;

		// Chapter 69d
		VizEngine::UUID m_Added;           // The entity that goes into the file, or all zero
		std::string m_Missing;
		std::string m_Other;               // Takes its place
		VizEngine::OtherPrefab m_Result;   // What it would do
		bool m_IsOtherNew = false;

		// Chapter 70b. As IDs, because a question can wait while the scene changes
		std::string m_Value;             // Empty: a part that is gone
		std::string m_ValueName;         // Of the entity or of the part
		VizEngine::UUID m_ValueEntity;
		VizEngine::UUID m_ValueCopy;
		VizEngine::UUID m_GonePart;
		bool m_IsValueNew = false;
		FilePlace m_Place;
		VizEngine::UUID m_NewPrefab;     // The entity that becomes one
		bool m_IsPlaceNew = false;
	};
}

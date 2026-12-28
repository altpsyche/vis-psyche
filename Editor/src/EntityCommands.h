// Editor/src/EntityCommands.h
// Chapter 69b: Editing Entities — the menus Edit and Create, and the question before deleting.
// Chapter 69c: Changes in Copies — the menu Prefab, and the question before a file is written.
// Chapter 69d: Missing Prefabs — new parts, and another file for copies whose file is missing.

#pragma once

#include "Commands.h"
#include "Core/SceneEditing.h"
#include "Core/Selection.h"
#include "Core/Theme.h"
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

		/** @param showFault Tells the user why something is impossible */
		EntityCommands(Selection& selection, HierarchyPanel& hierarchy, const ViewportPanel& viewport, std::function<void(const std::string&)> showFault);

		void AddCommands(std::vector<Command>& commands);
		void DescribeOptions(VizEngine::FieldFile& file);

		/** The prefabs in the menu Create, and the question before deleting. */
		void Draw(const Theme& theme);

		/** For a right click in the hierarchy. On a line, Create puts the new entity below it. */
		void DrawMenu(const std::vector<Command>& commands, bool isOnLine);

	private:
		void Create(NewEntity kind);
		void DrawPrefabs();
		void Copy();
		void Paste(bool isBelow);
		void Delete(bool isCut);
		void DeleteNow();
		void DrawDeleteQuestion(const Theme& theme);

		/** Select what a command has made, or tell why it has made nothing. */
		void Show(const EditResult& result);
		void Select(const std::vector<entt::entity>& entities);

		// Chapter 69c
		entt::entity GetOuterCopy() const;  // That the main entity belongs to, or entt::null
		void RevertParts();
		void DrawApplyMenu();
		void DrawApplyQuestion(const Theme& theme);
		void DrawAddMenu();        // Chapter 69d
		void DrawOtherFileMenu();
		void DrawOtherFileQuestion(const Theme& theme);

		Selection& m_Selection;
		HierarchyPanel& m_Hierarchy;
		const ViewportPanel& m_Viewport;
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
	};
}

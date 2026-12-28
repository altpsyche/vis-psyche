// Editor/src/EntityCommands.h
// Chapter 69b: Editing Entities — the menus Edit and Create, and the question before deleting.

#pragma once

#include "Commands.h"
#include "Core/SceneEditing.h"
#include "Core/Selection.h"
#include "Core/Theme.h"
#include "Panels/HierarchyPanel.h"
#include "Panels/ViewportPanel.h"

#include <VizEngine/Core/FieldFile.h>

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

		/** Select what a command has made, or tell why it has made nothing. */
		void Show(const EditResult& result);
		void Select(const std::vector<entt::entity>& entities);

		Selection& m_Selection;
		HierarchyPanel& m_Hierarchy;
		const ViewportPanel& m_Viewport;
		std::function<void(const std::string&)> m_ShowFault;

		bool m_IsBelow = false;        // Create below the main entity
		bool m_IsQuestionNew = false;
		bool m_IsCut = false;
		std::vector<std::string> m_Prefabs;  // Read when the menu opens
	};
}

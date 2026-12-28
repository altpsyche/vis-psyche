// Editor/src/Panels/HierarchyPanel.h
// Chapter 69: Scene Hierarchy — the entities of the scene as a tree.

#pragma once

#include "Core/HierarchyLines.h"
#include "Core/Selection.h"
#include "Core/Theme.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Scene.h>

#include <set>
#include <string>
#include <vector>

struct ImGuiMultiSelectIO;

namespace Editor
{
	struct HierarchyOptions : LineOptions
	{
		bool ShowIcons = true;
		bool ShowKind = true;
		bool ShowCount = false;
		bool ShowGuides = true;
		bool Stripes = false;
		float RowHeight = 1.3f;  // In letters

		bool Follow = true;
		bool KeepPlace = true;
	};

	class HierarchyPanel
	{
	public:
		HierarchyOptions Options;

		static constexpr const char* Name = "Hierarchy";

		void Draw(bool& isOpen, VizEngine::Scene& scene, Selection& selection, const Theme& theme);
		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		void DrawTop(VizEngine::Scene& scene, const Selection& selection);
		void DrawLines(VizEngine::Scene& scene, Selection& selection, const Theme& theme);
		void DrawLine(VizEngine::Scene& scene, Selection& selection, const Theme& theme, int index);
		void DrawSwitch(VizEngine::Scene& scene, const Selection& selection, const Theme& theme, entt::entity entity);
		void ApplyRequests(Selection& selection, const ImGuiMultiSelectIO& io) const;
		void DropOnLine(VizEngine::Scene& scene, const Selection& selection, const Theme& theme, const HierarchyLine& line);
		void DropBelowAll(VizEngine::Scene& scene, const Selection& selection, const Theme& theme, float top);
		bool Drop(VizEngine::Scene& scene, const Selection& selection, entt::entity parent, entt::entity before);

		std::vector<HierarchyLine> m_Lines;  // New in each frame
		std::set<VizEngine::UUID> m_Open;    // The branches
		char m_Search[128] = "";

		entt::entity m_Focus = entt::null;   // Its line gets the keyboard next
		bool m_ScrollToMain = false;
		std::string m_DropFault;             // Why the dragged entities cannot go where the mouse is
		std::string m_NextDropFault;
	};
}

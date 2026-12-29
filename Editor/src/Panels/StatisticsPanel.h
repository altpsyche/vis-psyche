// Editor/src/Panels/StatisticsPanel.h
// Chapter 71c: Hiding and Locking — what the scene and its picture consist of, and how long each step takes.

#pragma once

#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/RenderView.h>

#include <vector>

namespace Editor
{
	class Visibility;

	class StatisticsPanel
	{
	public:
		static constexpr const char* Name = "Statistics";

		/** @param view nullptr: the viewport is closed, so there is no picture */
		void Draw(bool& isOpen, const VizEngine::Scene& scene, const VizEngine::RenderView* view, const Visibility& visibility,
			const std::vector<entt::entity>& selected);
	};
}

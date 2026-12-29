// Editor/src/Core/Picking.h
// Chapter 71: Selecting in the Viewport — what a click means for the selection.

#pragma once

#include "Selection.h"

#include <VizEngine/Core/Bounds.h>
#include <VizEngine/Core/Scene.h>
#include <VizEngine/Renderer/SelectionPass.h>

#include <optional>
#include <vector>

namespace Editor
{
	/** The keys that the user holds. */
	enum class PickMode
	{
		Replace,
		Add,     // Shift
		Toggle   // Ctrl
	};

	/** The entity closest to a pixel, so that nobody has to hit a thin object exactly. entt::null if there is none. */
	entt::entity FindNearest(const VizEngine::PickAnswer& answer, int x, int y);

	/**
	 * What a click on this entity selects. First the whole copy of a prefab. If something above the entity is
	 * selected, one level deeper, and at the end from the top again. If a neighbor is selected, the same level.
	 */
	entt::entity FindClickTarget(const VizEngine::Scene& scene, entt::entity hit, const Selection& selection);

	/** A click on nothing is entt::null. */
	void Click(VizEngine::Scene& scene, entt::entity hit, PickMode mode, bool partsAtOnce, Selection& selection);

	/** Everything that a rectangle touches. */
	void SelectAll(VizEngine::Scene& scene, const std::vector<entt::entity>& hits, PickMode mode, bool partsAtOnce, Selection& selection);

	/** The box around these entities and everything below them. An entity without a mesh counts as a box of 1 m. */
	std::optional<VizEngine::Bounds> GetWorldBox(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities);
}

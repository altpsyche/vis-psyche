// Editor/src/Panels/AssetDrag.h
// Chapter 72: Asset Browser — an asset that somebody drags is only its ID. The place where it is dropped decides what happens.

#pragma once

#include "Core/AssetList.h"

#include <string>
#include <vector>

namespace Editor
{
	inline constexpr const char* AssetPayload = "Assets";  // While they are dragged: a text with one ID per line

	const char* GetIcon(AssetKind kind);

	/** For the item that was drawn last. The first ID is the one below the mouse. */
	void DragAssets(const std::vector<std::string>& ids);

	/** Those that are on their way right now, wherever the mouse is. */
	std::vector<std::string> GetDraggedAssets();

	/** Next to the mouse, below the name of the asset: why it cannot be dropped here. For this frame. */
	void ShowDropFault(const std::string& fault);
	std::string TakeDropFault();  // For whoever draws the text at the mouse (Chapter 72h)
	inline constexpr const char* NoAssetsInGame = "Stop the game first. After the stop, the scene is as it was before.";

	/**
	 * Lets the last item take assets of this kind. It has a frame as long as somebody drags one.
	 * @return Those that were dropped on it, in this frame
	 */
	std::vector<std::string> TakeAssets(AssetKind kind);
}

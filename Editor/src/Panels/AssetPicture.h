// Editor/src/Panels/AssetPicture.h
// Chapter 72g: Materials — the picture of an asset outside of the asset browser.

#pragma once

#include "Core/AssetList.h"

#include <functional>
#include <string>

struct ImVec2;
namespace VizEngine { class Texture; }

namespace Editor
{
	/** Null: no picture, or not yet. Ask in each frame in which somebody can see it (Chapter 72b). */
	using PictureSource = std::function<const VizEngine::Texture*(const std::string& id)>;

	/** In the middle of this area, as large as possible. A texture can be wide or high. */
	void DrawPicture(const VizEngine::Texture& picture, const ImVec2& corner, const ImVec2& size);

	/** The picture or the icon of its kind, as an item of this size. */
	void DrawAsset(const VizEngine::Texture* picture, AssetKind kind, float size);

	/** For a tooltip. @param side The longer one */
	void DrawLargePicture(const VizEngine::Texture& picture, float side);
}

// Editor/src/Core/Layout.h
// Chapter 67d: Themes and Layouts — which panels are open, and where.
// Chapter 69: Scene Hierarchy — one more panel.
// Chapter 70: Inspector — another one.
// Chapter 70e: Undo System — and the history.
// Chapter 71c: Hiding and Locking — and the statistics.
// Chapter 71g: Game View — and the game.
// Chapter 72: Asset Browser — and the assets.

#pragma once

#include <filesystem>
#include <string>

namespace VizEngine
{
	class FieldFile;
	template <typename Component> class ComponentBuilder;
}

namespace Editor
{
	// Which panels are open (Chapter 67c)
	struct OpenPanels
	{
		bool Viewport = true;
		bool Console = true;
		bool Hierarchy = true;  // Chapter 69
		bool Inspector = true;  // Chapter 70
		bool History = true;    // Chapter 70e
		bool Statistics = false;  // Chapter 71c
		bool Game = true;         // Chapter 71g
		bool Assets = true;       // Chapter 72
	};

	struct Layout
	{
		OpenPanels Open;
		std::string Places;  // What ImGui writes into its .ini file
	};

	/** For the preferences, and for the file of a layout. */
	VizEngine::ComponentBuilder<OpenPanels> DescribePanels(VizEngine::FieldFile& file, OpenPanels& open);

	/** A panel that the file does not know is closed. If the file is broken, the layout stays as it was. */
	bool ReadLayout(const std::filesystem::path& file, Layout& layout);
	void WriteLayout(const std::filesystem::path& file, Layout layout);
}

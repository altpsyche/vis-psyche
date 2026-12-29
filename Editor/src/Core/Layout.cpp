// Editor/src/Core/Layout.cpp

#include "Layout.h"

#include <VizEngine/Core/FieldFile.h>

namespace Editor
{
	VizEngine::ComponentBuilder<OpenPanels> DescribePanels(VizEngine::FieldFile& file, OpenPanels& open)
	{
		return file.AddGroup("Panels", open)
			.NotInInspector()  // The menu does it
			.Field("Viewport", &OpenPanels::Viewport)
			.Field("Console", &OpenPanels::Console)
			.Field("Hierarchy", &OpenPanels::Hierarchy)
			.Field("Inspector", &OpenPanels::Inspector)
			.Field("History", &OpenPanels::History)
			.Field("Statistics", &OpenPanels::Statistics)
			.Field("Game", &OpenPanels::Game)
			.Field("Assets", &OpenPanels::Assets);
	}

	static void DescribeLayout(VizEngine::FieldFile& file, Layout& layout)
	{
		DescribePanels(file, layout.Open);
		file.AddGroup("Layout", layout).Field("Places", &Layout::Places);
	}

	bool ReadLayout(const std::filesystem::path& file, Layout& layout)
	{
		Layout read;
		read.Open = { false, false, false, false, false, false, false, false };
		VizEngine::FieldFile fields(file);
		DescribeLayout(fields, read);
		if (!fields.Read() || read.Places.empty()) return false;
		layout = read;
		return true;
	}

	void WriteLayout(const std::filesystem::path& file, Layout layout)
	{
		VizEngine::FieldFile fields(file);
		DescribeLayout(fields, layout);
		fields.Save();
	}
}

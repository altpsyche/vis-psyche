// Editor/src/Core/RenderingOptions.h
// Chapter 67c: Preferences — the graphics settings of the engine, as fields.

#pragma once

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Settings.h>

namespace Editor
{
	/**
	 * The engine keeps and saves these settings (Chapter 55b). This is only a copy for the widgets.
	 */
	struct RenderingOptions
	{
		int Path = 0;
		int Level = 0;
		bool SSAO = false;
		int SSAOSamples = 0;
		bool SSR = false;
		int SSRSteps = 0;
		bool Bloom = false;
		int ShadowMap = 0;  // 1024, 2048, 4096
		bool VSync = false;

		void Read(const VizEngine::Settings& settings);

		/** @return true if something is different now. Then give it to the renderer */
		bool Write(VizEngine::GraphicsSettings& graphics) const;

		void Describe(VizEngine::FieldFile& file);
	};
}

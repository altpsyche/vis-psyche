// Editor/src/Core/RenderingOptions.cpp

#include "RenderingOptions.h"

namespace Editor
{
	using VizEngine::QualityLevel;
	using VizEngine::RenderPathType;

	void RenderingOptions::Read(const VizEngine::Settings& settings)
	{
		const VizEngine::GraphicsSettings& graphics = settings.Graphics;
		Path = static_cast<int>(graphics.Path);
		Level = static_cast<int>(graphics.Level);
		SSAO = graphics.SSAO;
		SSAOSamples = graphics.SSAOSamples;
		SSR = graphics.SSR;
		SSRSteps = graphics.SSRSteps;
		Bloom = graphics.Bloom;
		ShadowMap = graphics.ShadowMapSize <= 1024 ? 0 : graphics.ShadowMapSize <= 2048 ? 1 : 2;
		VSync = settings.Window.VSync;
	}

	bool RenderingOptions::Write(VizEngine::GraphicsSettings& graphics) const
	{
		VizEngine::Settings old;
		old.Graphics = graphics;
		RenderingOptions before;
		before.Read(old);

		const bool newLevel = Level != before.Level;
		const bool newValue = SSAO != before.SSAO || SSAOSamples != before.SSAOSamples || SSR != before.SSR
			|| SSRSteps != before.SSRSteps || Bloom != before.Bloom || ShadowMap != before.ShadowMap;
		graphics.Path = static_cast<RenderPathType>(Path);
		if (newLevel)
		{
			graphics.SetLevel(static_cast<QualityLevel>(Level));
		}
		else if (newValue)
		{
			graphics.Level = QualityLevel::Custom;  // Whoever changes a single value leaves the level
			graphics.SSAO = SSAO;
			graphics.SSAOSamples = SSAOSamples;
			graphics.SSR = SSR;
			graphics.SSRSteps = SSRSteps;
			graphics.Bloom = Bloom;
			if (ShadowMap != before.ShadowMap)
				graphics.ShadowMapSize = 1024 << ShadowMap;
		}
		return newLevel || newValue || Path != before.Path;
	}

	void RenderingOptions::Describe(VizEngine::FieldFile& file)
	{
		file.AddGroup("Rendering", *this)
			.NotSaved()  // The engine does it
			.Choice("Render Path", &RenderingOptions::Path, { "Forward", "Forward+", "Deferred" }).Help("How the lights reach the objects. The pictures are almost the same")
			.Choice("Quality", &RenderingOptions::Level, { "Low", "Medium", "High", "Custom" }).Help("Sets all the values below. Only for the editor, not for the game")
			.Field("SSAO", &RenderingOptions::SSAO).Help("Darker corners")
			.Field("SSAO Samples", &RenderingOptions::SSAOSamples, { 1.0f, 64.0f })
			.Field("SSR", &RenderingOptions::SSR).Help("Reflections of what is in the picture")
			.Field("SSR Steps", &RenderingOptions::SSRSteps, { 8.0f, 256.0f })
			.Field("Bloom", &RenderingOptions::Bloom).Help("Light that spreads around bright places")
			.Choice("Shadow Map", &RenderingOptions::ShadowMap, { "1024", "2048", "4096" }).Help("Pixels along one side")
			.Field("VSync", &RenderingOptions::VSync).Help("Wait for the screen, so that no picture is torn");
	}
}

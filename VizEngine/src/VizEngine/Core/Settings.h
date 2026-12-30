// VizEngine/src/VizEngine/Core/Settings.h
// Chapter 55b: Settings and Quality Levels — what the user chose, kept in a file.
// Chapter 67c: Preferences — a maximized window stays maximized.
// Chapter 73: Project Settings — fullscreen, and a file with only what the user has changed.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Renderer/RenderPassData.h"  // For RenderPathType

#include <filesystem>
#include <optional>

namespace VizEngine
{
	struct WindowSettings
	{
		// Smaller windows are not kept: nobody could grab them at the next start
		static constexpr int MinSize = 200;
		static constexpr int MaxSize = 16384;

		int Width = 800;
		int Height = 800;
		bool VSync = true;
		bool Maximized = false;  // Then Width and Height are those from before (Chapter 67c)
		bool Fullscreen = false;  // Here too (Chapter 73)

		bool operator==(const WindowSettings&) const = default;
	};

	enum class QualityLevel
	{
		Low,
		Medium,
		High,
		Custom  // The user has changed single values
	};

	/**
	 * What costs GPU time and does not belong to a scene.
	 */
	struct GraphicsSettings
	{
		RenderPathType Path = RenderPathType::ForwardPlus;  // Not part of a level: the picture is almost the same

		QualityLevel Level = QualityLevel::Medium;  // The values below are the ones of this level
		bool SSAO = true;
		int SSAOSamples = 16;
		bool SSR = true;
		int SSRSteps = 64;
		bool Bloom = true;
		int ShadowMapSize = 2048;

		/**
		 * Set the values of a level. Custom keeps the values as they are.
		 */
		VizEngine_API void SetLevel(QualityLevel level);
	};

	struct Settings
	{
		WindowSettings Window;
		std::optional<bool> DebugContext;  // Without an entry in the file, the build type decides (Chapter 54)
		GraphicsSettings Graphics;
	};

	/**
	 * Replace the settings that the file contains. The others keep their values.
	 * People edit this file, so a wrong value is a warning and never the end of the program.
	 */
	VizEngine_API void LoadSettings(const std::filesystem::path& file, Settings& settings);

	/**
	 * Writes only what is different, so that a new version of the program can have other defaults (Chapter 73).
	 * @param defaults What the program starts with if there is no file
	 */
	VizEngine_API void SaveSettings(const std::filesystem::path& file, const Settings& settings, const Settings& defaults = {});
}

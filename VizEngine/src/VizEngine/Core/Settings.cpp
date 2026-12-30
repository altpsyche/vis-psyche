// VizEngine/src/VizEngine/Core/Settings.cpp

#include "Settings.h"
#include "Paths.h"
#include "VizEngine/Log.h"

#include "json.hpp"  // Comes with tinygltf

#include <algorithm>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
using json = nlohmann::ordered_json;  // Keeps the order in which we add the entries

namespace VizEngine
{
	// The words in the file, in the order of the enums
	static const char* const s_PathNames[] = { "Forward", "Forward+", "Deferred" };
	static const char* const s_LevelNames[] = { "Low", "Medium", "High", "Custom" };

	void GraphicsSettings::SetLevel(QualityLevel level)
	{
		Level = level;
		if (level == QualityLevel::Custom)
			return;

		const bool low = level == QualityLevel::Low;
		const bool high = level == QualityLevel::High;
		SSAO = true;
		SSAOSamples = low ? 8 : 16;  // More cost time, and nobody sees them after the blur
		SSR = !low;
		SSRSteps = high ? 128 : 64;
		Bloom = true;
		ShadowMapSize = low ? 1024 : high ? 4096 : 2048;
	}


	// =========================================================================
	// Reading: each function changes the value only if the entry makes sense.
	// A missing entry is no mistake, the file can be older than the setting
	// =========================================================================
	template <typename Bool>  // bool or std::optional<bool>
	static void Read(const json& object, const char* key, Bool& value)
	{
		const auto entry = object.find(key);
		if (entry == object.end()) return;

		if (entry->is_boolean())
			value = entry->template get<bool>();
		else
			VP_CORE_WARN("Settings: \"{}\" must be true or false, not {}", key, entry->dump());
	}

	static void Read(const json& object, const char* key, int& value, int min, int max)
	{
		const auto entry = object.find(key);
		if (entry == object.end()) return;

		if (!entry->is_number_integer())
		{
			VP_CORE_WARN("Settings: \"{}\" must be a whole number, not {}", key, entry->dump());
			return;
		}

		// A double holds every number of the file. As an int, a large one would become a different one
		const double number = entry->get<double>();
		value = static_cast<int>(std::clamp<double>(number, min, max));
		if (value != number)
			VP_CORE_WARN("Settings: \"{}\" is {}, the nearest possible value is {}", key, entry->dump(), value);
	}

	// An enum, as one of its names
	template <typename Enum, size_t Count>
	static void Read(const json& object, const char* key, Enum& value, const char* const (&names)[Count])
	{
		const auto entry = object.find(key);
		if (entry == object.end()) return;

		const auto name = std::find(std::begin(names), std::end(names), *entry);
		if (name != std::end(names))
			value = static_cast<Enum>(name - std::begin(names));
		else
			VP_CORE_WARN("Settings: \"{}\" cannot be {}", key, entry->dump());
	}

	// A group of entries. Empty if it is missing
	static json ReadGroup(const json& object, const char* key)
	{
		const auto entry = object.find(key);
		if (entry != object.end() && entry->is_object())
			return *entry;

		if (entry != object.end())
			VP_CORE_WARN("Settings: \"{}\" must be a group in braces, not {}", key, entry->dump());
		return json::object();
	}


	void LoadSettings(const fs::path& file, Settings& settings)
	{
		std::error_code error;
		if (!fs::is_regular_file(file, error))
			return;  // The first start

		std::ifstream stream(file);
		const json root = json::parse(stream, nullptr, false);  // false: no exception (Chapter 55)
		stream.close();
		if (!root.is_object())
		{
			// Somebody may have worked on it, so keep it. We would write over it at the end
			fs::path broken = file;
			broken.replace_extension(".broken.json");
			fs::rename(file, broken, error);
			VP_CORE_WARN("{} is not a valid JSON object. It is now called {}, and all settings have their default values",
				Paths::ToUtf8(file), Paths::ToUtf8(broken.filename()));
			return;
		}

		const json window = ReadGroup(root, "window");
		Read(window, "width", settings.Window.Width, WindowSettings::MinSize, WindowSettings::MaxSize);
		Read(window, "height", settings.Window.Height, WindowSettings::MinSize, WindowSettings::MaxSize);
		Read(window, "vsync", settings.Window.VSync);
		Read(window, "maximized", settings.Window.Maximized);  // Chapter 67c
		Read(window, "fullscreen", settings.Window.Fullscreen);  // Chapter 73

		Read(root, "debugContext", settings.DebugContext);

		GraphicsSettings& graphics = settings.Graphics;
		const json group = ReadGroup(root, "graphics");
		Read(group, "path", graphics.Path, s_PathNames);
		Read(group, "level", graphics.Level, s_LevelNames);
		if (graphics.Level == QualityLevel::Custom)
		{
			Read(group, "ssao", graphics.SSAO);
			Read(group, "ssaoSamples", graphics.SSAOSamples, 1, 64);
			Read(group, "ssr", graphics.SSR);
			Read(group, "ssrSteps", graphics.SSRSteps, 1, 256);
			Read(group, "bloom", graphics.Bloom);
			Read(group, "shadowMapSize", graphics.ShadowMapSize, 256, 8192);
		}
		graphics.SetLevel(graphics.Level);  // The levels are in the code, so a new version can improve them
	}


	// Chapter 73
	template <typename Value>
	static void Write(json& root, const char* group, const char* key, const Value& value, const Value& usual)
	{
		if (value != usual) root[group][key] = value;  // The group comes with its first entry
	}

	void SaveSettings(const fs::path& file, const Settings& settings, const Settings& defaults)
	{
		if (file.empty())
			return;  // No user folder (Chapter 55)

		json root = json::object();
		Write(root, "window", "width", settings.Window.Width, defaults.Window.Width);
		Write(root, "window", "height", settings.Window.Height, defaults.Window.Height);
		Write(root, "window", "vsync", settings.Window.VSync, defaults.Window.VSync);
		Write(root, "window", "maximized", settings.Window.Maximized, defaults.Window.Maximized);
		Write(root, "window", "fullscreen", settings.Window.Fullscreen, defaults.Window.Fullscreen);
		if (settings.DebugContext)
			root["debugContext"] = *settings.DebugContext;

		const GraphicsSettings& graphics = settings.Graphics;
		if (graphics.Path != defaults.Graphics.Path)
			root["graphics"]["path"] = s_PathNames[static_cast<int>(graphics.Path)];
		if (graphics.Level != defaults.Graphics.Level || graphics.Level == QualityLevel::Custom)
			root["graphics"]["level"] = s_LevelNames[static_cast<int>(graphics.Level)];
		if (graphics.Level == QualityLevel::Custom)  // The user has seen all of them together, so they stay together
		{
			json& group = root["graphics"];
			group["ssao"] = graphics.SSAO;
			group["ssaoSamples"] = graphics.SSAOSamples;
			group["ssr"] = graphics.SSR;
			group["ssrSteps"] = graphics.SSRSteps;
			group["bloom"] = graphics.Bloom;
			group["shadowMapSize"] = graphics.ShadowMapSize;
		}

		// First into a second file: if this fails halfway, the old settings are still there
		fs::path temporary = file;
		temporary += ".tmp";
		std::ofstream stream(temporary);
		stream << root.dump(2) << '\n';
		stream.close();

		std::error_code error;
		if (stream)
			fs::rename(temporary, file, error);
		if (!stream || error)
			VP_CORE_WARN("Cannot save the settings to {}", Paths::ToUtf8(file));
	}
}

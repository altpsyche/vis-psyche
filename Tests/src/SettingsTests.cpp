// Tests/src/SettingsTests.cpp
// Chapter 55b: Settings and Quality Levels — whatever is in the file, the program gets values it can use.
// Chapter 73: Project Settings — the file has only what the user has changed.

#include <doctest.h>

#include <VizEngine/Core/Settings.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

// A settings file in a folder of its own. The folder is deleted at the end of each test
struct SettingsFile
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheSettingsTests";
	fs::path File = Folder / "Test.settings.json";

	SettingsFile()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder);
	}
	~SettingsFile() { fs::remove_all(Folder); }

	Settings Load(const std::string& text)
	{
		std::ofstream(File) << text;
		Settings settings;
		LoadSettings(File, settings);
		return settings;
	}
};

TEST_CASE("Settings survive the way through the file")
{
	SettingsFile test;
	Settings settings;
	settings.Window = { 1600, 900, false, true };
	settings.DebugContext = true;
	settings.Graphics = { RenderPathType::Deferred, QualityLevel::Custom, false, 24, false, 100, false, 1024 };
	SaveSettings(test.File, settings);

	Settings loaded;
	LoadSettings(test.File, loaded);
	CHECK(loaded.Window.Width == 1600);
	CHECK(loaded.Window.Height == 900);
	CHECK_FALSE(loaded.Window.VSync);
	CHECK(loaded.Window.Maximized);  // Chapter 67c
	CHECK(loaded.DebugContext == true);
	CHECK(loaded.Graphics.Path == RenderPathType::Deferred);
	CHECK(loaded.Graphics.Level == QualityLevel::Custom);
	CHECK_FALSE(loaded.Graphics.SSAO);
	CHECK(loaded.Graphics.SSAOSamples == 24);
	CHECK_FALSE(loaded.Graphics.SSR);
	CHECK(loaded.Graphics.SSRSteps == 100);
	CHECK_FALSE(loaded.Graphics.Bloom);
	CHECK(loaded.Graphics.ShadowMapSize == 1024);

	// Only the file itself is left, not the second one
	CHECK(std::distance(fs::directory_iterator(test.Folder), fs::directory_iterator()) == 1);
}

TEST_CASE("Missing entries keep the values of the application")
{
	SettingsFile test;
	Settings settings;
	settings.Window.Width = 1000;
	LoadSettings(test.File, settings);  // No file at all
	CHECK(settings.Window.Width == 1000);

	settings = test.Load(R"({ "window": { "height": 700 } })");
	CHECK(settings.Window.Width == 800);
	CHECK(settings.Window.Height == 700);
	CHECK_FALSE(settings.DebugContext.has_value());
	CHECK(settings.Graphics.Level == QualityLevel::Medium);
}

TEST_CASE("A number is moved into its limits, everything else that is wrong is ignored")
{
	SettingsFile test;
	const auto width = [&](const std::string& value)
	{
		return test.Load(R"({ "window": { "width": )" + value + " } }").Window.Width;
	};

	CHECK(width("1280") == 1280);
	CHECK(width("-5") == WindowSettings::MinSize);
	CHECK(width("5000000000") == WindowSettings::MaxSize);            // Does not fit into an int
	CHECK(width("18446744073709551615") == WindowSettings::MaxSize);  // Would be -1
	CHECK(width("1280.7") == 800);
	CHECK(width("\"1280\"") == 800);
	CHECK(width("null") == 800);
}

TEST_CASE("Wrong types and names do not disturb the other entries")
{
	SettingsFile test;
	const Settings settings = test.Load(
		R"({ "window": 5, "debugContext": "yes", "graphics": { "path": "Raytracing", "level": 3, "ssao": 1, "path2": 0 } })");
	CHECK(settings.Window.Width == 800);
	CHECK_FALSE(settings.DebugContext.has_value());
	CHECK(settings.Graphics.Path == RenderPathType::ForwardPlus);
	CHECK(settings.Graphics.Level == QualityLevel::Medium);
	CHECK(settings.Graphics.SSAO);

	CHECK(test.Load(R"({ "window": { "width": "wide", "height": 700 } })").Window.Height == 700);
}

TEST_CASE("A file that is no JSON object is put aside")
{
	SettingsFile test;
	for (const char* text : { "", "{ \"window\": ", "[1, 2]", "{ \"window\": { \"width\": 1e400 } }" })
	{
		CAPTURE(text);
		CHECK(test.Load(text).Window.Width == 800);
		CHECK_FALSE(fs::exists(test.File));
		CHECK(fs::exists(test.Folder / "Test.settings.broken.json"));
		fs::remove(test.Folder / "Test.settings.broken.json");
	}
}

TEST_CASE("Single values count only with the level Custom")
{
	SettingsFile test;
	GraphicsSettings low;
	low.SetLevel(QualityLevel::Low);

	CHECK(test.Load(R"({ "graphics": { "level": "Low", "ssaoSamples": 50 } })").Graphics.SSAOSamples == low.SSAOSamples);
	CHECK(test.Load(R"({ "graphics": { "level": "Custom", "ssaoSamples": 50 } })").Graphics.SSAOSamples == 50);
	CHECK(test.Load(R"({ "graphics": { "ssaoSamples": 50 } })").Graphics.SSAOSamples == 16);
}

// ----- Chapter 73 -----

TEST_CASE("Only what the user has changed is in the file")
{
	SettingsFile test;
	Settings defaults;
	defaults.Window = { 1280, 720 };
	defaults.Graphics.SetLevel(QualityLevel::High);
	const auto read = [&]
	{
		std::ifstream stream(test.File);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	};

	SaveSettings(test.File, defaults, defaults);
	CHECK(read() == "{}\n");

	Settings settings = defaults;
	settings.Window.Width = 1000;
	settings.Window.Fullscreen = true;
	SaveSettings(test.File, settings, defaults);
	CHECK(read().find("height") == std::string::npos);
	CHECK(read().find("graphics") == std::string::npos);

	// The next version of the game has another window and other graphics
	Settings later;
	later.Window = { 1920, 1080 };
	later.Graphics.SetLevel(QualityLevel::Low);
	LoadSettings(test.File, later);
	CHECK(later.Window.Width == 1000);
	CHECK(later.Window.Height == 1080);
	CHECK(later.Window.Fullscreen);
	CHECK(later.Graphics.Level == QualityLevel::Low);
}

TEST_CASE("Values of the level Custom stay together")
{
	SettingsFile test;
	Settings settings;
	settings.Graphics.Level = QualityLevel::Custom;
	settings.Graphics.SSAOSamples = 30;
	SaveSettings(test.File, settings, settings);

	Settings later;
	later.Graphics.SetLevel(QualityLevel::High);
	LoadSettings(test.File, later);
	CHECK(later.Graphics.Level == QualityLevel::Custom);
	CHECK(later.Graphics.SSAOSamples == 30);
	CHECK(later.Graphics.SSRSteps == 64);
}

// Tests/src/ThemeTests.cpp
// Chapter 67d: Themes and Layouts — colors, sizes, names of files and layouts, without a window.

#include <doctest.h>

#include <Core/Layout.h>
#include <Core/NamedFiles.h>
#include <Core/Style.h>
#include <Core/Theme.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using namespace Editor;

static const fs::path s_Supplied = fs::path(TEST_EDITOR_RESOURCES) / "themes";

struct ThemeFolder
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheThemeTests";

	ThemeFolder()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder);
	}
	~ThemeFolder() { fs::remove_all(Folder); }

	void Write(const std::string& name, const std::string& text) const { std::ofstream(Folder / name) << text; }
	std::string Read(const std::string& name) const
	{
		std::ifstream stream(Folder / name);
		return { std::istreambuf_iterator<char>(stream), {} };
	}
};

TEST_CASE("The supplied themes are complete and can be read by people")
{
	for (const std::string name : { "dark", "high contrast", "light" })
	{
		INFO(name);
		Theme theme;
		theme.Text = glm::vec3(0.5f);
		REQUIRE(ReadTheme(s_Supplied / (name + ".theme.json"), theme));

		// Writing it again adds a color that the file does not have
		ThemeFolder test;
		fs::copy_file(s_Supplied / (name + ".theme.json"), test.Folder / "copy.theme.json");
		const std::string before = test.Read("copy.theme.json");
		WriteTheme(test.Folder / "copy.theme.json", theme);
		CHECK(test.Read("copy.theme.json") == before);

		const float needed = name == "high contrast" ? 7.0f : 4.5f;
		for (const glm::vec3& background : { theme.Background, theme.Panel, theme.Popup, theme.Field, theme.Button })
			CHECK(GetContrast(theme.Text, background) >= needed);
		for (const glm::vec3& color : { theme.DimText, theme.Accent, theme.Warning, theme.Error })
			CHECK(GetContrast(color, theme.Panel) >= needed);
	}

	Theme dark;
	REQUIRE(ReadTheme(s_Supplied / "dark.theme.json", dark));
	CHECK(dark == Theme());  // The editor works without the file
}

TEST_CASE("A theme file can be short, but not broken")
{
	ThemeFolder test;
	const fs::path file = test.Folder / "a.theme.json";
	test.Write("a.theme.json", R"({ "Colors": { "Text": [1, 0, 0] } })");
	Theme theme;
	theme.Panel = glm::vec3(0.5f);
	REQUIRE(ReadTheme(file, theme));
	CHECK(theme.Text == glm::vec3(1.0f, 0.0f, 0.0f));
	CHECK(theme.Panel == Theme().Panel);  // Not of the theme before

	const Theme before = theme;
	test.Write("a.theme.json", R"({ "Colors": { "Text": [0, 1,)");
	CHECK_FALSE(ReadTheme(file, theme));
	CHECK(theme == before);
	CHECK(fs::exists(file));  // Somebody still works on it, so it keeps its name
}

TEST_CASE("A theme sets each color of ImGui")
{
	const ImGuiStyle style = MakeStyle({}, {}, 1.0f);
	for (int i = 0; i < ImGuiCol_COUNT; i++)
	{
		INFO("Color ", i);
		const ImVec4& color = style.Colors[i];
		CHECK_FALSE((color.x == 1.0f && color.y == 0.0f && color.z == 1.0f));
	}
}

TEST_CASE("Text stays readable on the shades of the accent")
{
	for (const std::string name : { "dark", "high contrast", "light" })
	{
		INFO(name);
		Theme theme;
		REQUIRE(ReadTheme(s_Supplied / (name + ".theme.json"), theme));
		const ImGuiStyle style = MakeStyle(theme, {}, 1.0f);
		for (ImGuiCol place : { ImGuiCol_Header, ImGuiCol_HeaderActive, ImGuiCol_ButtonHovered })
		{
			const ImVec4& color = style.Colors[place];
			CHECK(GetContrast(theme.Text, { color.x, color.y, color.z }) >= 4.5f);
		}
	}
}

TEST_CASE("The scale of the display and of the user are multiplied")
{
	StyleOptions options;
	options.Scale = 1.5f;
	const ImGuiStyle normal = MakeStyle({}, {}, 1.0f);
	const ImGuiStyle large = MakeStyle({}, options, 2.0f);
	CHECK(large.FontScaleDpi == 3.0f);
	CHECK(large.FontSizeBase == normal.FontSizeBase);
	CHECK(large.WindowPadding.x == 3.0f * normal.WindowPadding.x);
	CHECK(large.FrameRounding == 3.0f * normal.FrameRounding);
}

TEST_CASE("A mark stays visible on any accent")
{
	for (const glm::vec3& accent : { glm::vec3(1.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 0.5f), glm::vec3(1.0f), glm::vec3(0.0f) })
	{
		Theme theme;
		theme.Accent = accent;
		const ImGuiStyle style = MakeStyle(theme, {}, 1.0f);
		const ImVec4& mark = style.Colors[ImGuiCol_CheckMark];
		const ImVec4& box = style.Colors[ImGuiCol_CheckboxSelectedBg];
		CHECK(GetContrast({ mark.x, mark.y, mark.z }, { box.x, box.y, box.z }) >= 4.5f);
	}
	CHECK(GetContrast(glm::vec3(0.0f), glm::vec3(1.0f)) == doctest::Approx(21.0f));
}

TEST_CASE("Names of files work on each system")
{
	ThemeFolder test;
	const NamedFiles files(test.Folder, ".theme.json", s_Supplied);
	CHECK(files.Check("My theme_2-b").empty());
	for (const char* name : { "", " a", "a ", "../a", "a/b", "a.b", "a:b", "ä", "CON", "nul", "Com1", "Dark", "dark" })
	{
		INFO(name);
		CHECK_FALSE(files.Check(name).empty());
	}
	CHECK_FALSE(files.Check(std::string(41, 'a')).empty());
	CHECK(files.Find("../dark").empty());

	test.Write("Mine.theme.json", "{}");
	test.Write("dark.theme.json", "{}");  // Hidden behind the supplied one
	test.Write("other.txt", "");
	CHECK(files.List() == std::vector<std::string>{ "dark", "high contrast", "light", "Mine" });
	CHECK_FALSE(files.Check("mine").empty());
	CHECK(files.Find("dark").parent_path() == s_Supplied);
	CHECK_FALSE(files.Delete("dark"));
	CHECK(files.Delete("Mine"));
	CHECK_FALSE(files.Delete("Mine"));
	CHECK_FALSE(NamedFiles(fs::path(), ".theme.json").Check("a").empty());
}

TEST_CASE("A layout brings back its panels, and closes those that it does not know")
{
	ThemeFolder test;
	const fs::path file = test.Folder / "a.layout.json";
	WriteLayout(file, { { true, false, true, false }, "[Window][Viewport]\nPos=1,2\n" });
	Layout layout;
	REQUIRE(ReadLayout(file, layout));
	CHECK(layout.Open.Viewport);
	CHECK_FALSE(layout.Open.Console);
	CHECK(layout.Places == "[Window][Viewport]\nPos=1,2\n");

	test.Write("a.layout.json", R"({ "Panels": { "Console": true }, "Layout": { "Places": "[Docking][Data]" } })");
	REQUIRE(ReadLayout(file, layout));
	CHECK_FALSE(layout.Open.Viewport);
	CHECK(layout.Open.Console);
	CHECK_FALSE(layout.Open.Game);  // Chapter 71g

	test.Write("a.layout.json", R"({ "Panels": { "Viewport": true } })");
	CHECK_FALSE(ReadLayout(file, layout));
	CHECK(layout.Open.Console);
}

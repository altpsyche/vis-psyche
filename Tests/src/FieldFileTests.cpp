// Tests/src/FieldFileTests.cpp
// Chapter 67c: Preferences — options in a file, whatever people write into it.
// Chapter 67d: Themes and Layouts — reading a file that somebody is still writing.

#include <doctest.h>

#include <VizEngine/Core/FieldFile.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

struct TestOptions
{
	float Speed = 5.0f;
	int Count = 3;
	int Color = 0;
	bool IsOn = true;
	std::string Text = "Ctrl+Q";
	glm::vec3 Place = glm::vec3(1.0f, 2.0f, 3.0f);
};

// A file in a folder of its own. The folder is deleted at the end of each test
struct OptionsFile
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheFieldFileTests";
	fs::path File = Folder / "Test.preferences.json";

	OptionsFile()
	{
		fs::remove_all(Folder);
		fs::create_directories(Folder);
	}
	~OptionsFile() { fs::remove_all(Folder); }

	void Write(const std::string& text) const { std::ofstream(File) << text; }
	std::string Read() const
	{
		std::ifstream stream(File);
		return { std::istreambuf_iterator<char>(stream), {} };
	}
};

static void Describe(FieldFile& file, TestOptions& options, const std::string& name = "Test")
{
	file.AddGroup(name, options)
		.Field("Speed", &TestOptions::Speed, { 1.0f, 10.0f }).Help("How fast")
		.Field("Count", &TestOptions::Count, { 0.0f, 5.0f })
		.Choice("Color", &TestOptions::Color, { "Red", "Green" })
		.Field("On", &TestOptions::IsOn)
		.Field("Text", &TestOptions::Text)
		.Field("Place", &TestOptions::Place);
}

TEST_CASE("Options survive the way through the file")
{
	OptionsFile test;
	TestOptions options;
	FieldFile file(test.File);
	Describe(file, options);
	file.Load();  // There is no file yet
	CHECK(options.Speed == 5.0f);
	CHECK(file.GetGroups()[0].Type.Fields[0].Help == "How fast");

	options = { 2.5f, 1, 1, false, "F5", glm::vec3(4.0f) };
	file.Save();

	TestOptions loaded;
	FieldFile second(test.File);
	Describe(second, loaded);
	second.Load();
	CHECK(loaded.Speed == 2.5f);
	CHECK(loaded.Count == 1);
	CHECK(loaded.Color == 1);
	CHECK_FALSE(loaded.IsOn);
	CHECK(loaded.Text == "F5");
	CHECK(loaded.Place == glm::vec3(4.0f));
}

TEST_CASE("Wrong options keep their default, and large ones get the limit")
{
	OptionsFile test;
	test.Write(R"({ "Test": { "Speed": 1000, "Count": -7, "Color": "Blue", "On": "yes", "Place": [1, 2] } })");
	TestOptions options;
	FieldFile file(test.File);
	Describe(file, options);
	file.Load();
	CHECK(options.Speed == 10.0f);
	CHECK(options.Count == 0);
	CHECK(options.Color == 0);
	CHECK(options.IsOn);
	CHECK(options.Place == glm::vec3(1.0f, 2.0f, 3.0f));

	options.Color = 7;  // The number of a color that does not exist
	file.Clamp();
	CHECK(options.Color == 1);
}

TEST_CASE("Reset brings back the values from before loading")
{
	OptionsFile test;
	test.Write(R"({ "Test": { "Speed": 7, "Text": "" } })");
	TestOptions options;
	options.Speed = 4.0f;
	FieldFile file(test.File);
	Describe(file, options);
	file.Load();
	FieldGroup& group = file.GetGroups()[0];
	CHECK(options.Speed == 7.0f);
	CHECK_FALSE(file.IsDefault(group, 0));
	CHECK(file.IsDefault(group, 1));

	file.Reset(group, 0);
	file.Reset(group, 4);
	CHECK(options.Speed == 4.0f);
	CHECK(options.Text == "Ctrl+Q");
	CHECK(file.IsDefault(group, 0));
}

TEST_CASE("Saving keeps what the program does not know")
{
	OptionsFile test;
	test.Write(R"({ "Other": { "A": 1 }, "Test": { "Speed": 7, "Newer": true } })");
	TestOptions options, hidden;
	FieldFile file(test.File);
	Describe(file, options);
	Describe(file, hidden, "Hidden");
	file.GetGroups()[1].Type.Saved = false;
	file.Load();
	file.Save();

	const std::string text = test.Read();
	CHECK(text.find("\"Other\"") != std::string::npos);
	CHECK(text.find("\"Newer\"") != std::string::npos);
	CHECK(text.find("\"Speed\": 7") != std::string::npos);
	CHECK(text.find("\"Hidden\"") == std::string::npos);
}

TEST_CASE("A broken file is kept under another name")
{
	OptionsFile test;
	test.Write("{ \"Test\": { \"Speed\": 7, }");
	TestOptions options;
	FieldFile file(test.File);
	Describe(file, options);
	file.Load();
	CHECK(options.Speed == 5.0f);
	CHECK_FALSE(fs::exists(test.File));
	CHECK(fs::exists(test.Folder / "Test.preferences.broken.json"));

	// Without a user folder, there is no name for the file
	FieldFile nothing{ fs::path() };
	Describe(nothing, options);
	nothing.Load();
	nothing.Save();
}

TEST_CASE("Reading again leaves a broken file alone")
{
	OptionsFile test;
	TestOptions options;
	FieldFile file(test.File);
	Describe(file, options);
	CHECK_FALSE(file.Read());  // There is no file

	test.Write(R"({ "Test": { "Speed": 7 } })");
	CHECK(file.Read());
	test.Write("{ \"Test\": { \"Speed\": ");
	CHECK_FALSE(file.Read());
	CHECK(options.Speed == 7.0f);
	CHECK(fs::exists(test.File));
}

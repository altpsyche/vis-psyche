// Tests/src/MaterialFileTests.cpp
// Chapter 56b: Shared Materials — a material survives the way through its file, also through a bad one.
// Textures need OpenGL, so the materials here have none.

#include <doctest.h>

#include <VizEngine/Core/Material.h>
#include <VizEngine/Core/MaterialFile.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using namespace VizEngine;

// A material file in a folder of its own. The folder is deleted at the end of each test
struct MaterialTestFile
{
	fs::path Folder = fs::temp_directory_path() / "VizPsycheMaterialTests";
	fs::path File = Folder / "Copper.material";

	MaterialTestFile() { fs::remove_all(Folder); }
	~MaterialTestFile() { fs::remove_all(Folder); }

	Material Load(const std::string& text)
	{
		fs::create_directories(Folder);
		std::ofstream(File) << text;
		Material material;
		CHECK(LoadMaterial(File, material));
		return material;
	}
};

TEST_CASE("A material survives the way through the file")
{
	MaterialTestFile test;
	Material material(glm::vec4(0.1f, 0.2f, 0.3f, 0.4f), 0.6f, 0.7f);
	material.AO = 0.8f;
	material.EmissiveFactor = glm::vec3(2.0f, 0.5f, 30.0f);
	material.Alpha = Material::AlphaMode::Mask;
	material.AlphaCutoff = 0.9f;
	material.DoubleSided = true;
	REQUIRE(SaveMaterial(test.File, material));  // Creates the folder

	Material loaded;
	REQUIRE(LoadMaterial(test.File, loaded));
	CHECK(loaded.Name == "Copper");
	CHECK(loaded.BaseColor == material.BaseColor);
	CHECK(loaded.Metallic == 0.6f);
	CHECK(loaded.Roughness == 0.7f);
	CHECK(loaded.AO == 0.8f);
	CHECK(loaded.EmissiveFactor == material.EmissiveFactor);
	CHECK(loaded.Alpha == Material::AlphaMode::Mask);
	CHECK(loaded.AlphaCutoff == 0.9f);
	CHECK(loaded.DoubleSided);

	// People read these files, so 0.6 must not become 0.6000000238418579
	std::ifstream stream(test.File);
	const std::string text(std::istreambuf_iterator<char>(stream), {});
	CHECK(text.find("\"metallic\": 0.6,") != std::string::npos);
}

TEST_CASE("What is missing in a material file keeps its default")
{
	MaterialTestFile test;
	const Material material = test.Load(R"({ "metallic": 1 })");
	CHECK(material.Metallic == 1.0f);
	CHECK(material.Roughness == 0.5f);
	CHECK(material.BaseColor == glm::vec4(1.0f));
}

TEST_CASE("Wrong values in a material file are ignored or moved into their limits")
{
	MaterialTestFile test;
	const Material material = test.Load(R"({
		"baseColor": [1, 0], "metallic": "yes", "roughness": 7, "ao": [0.5], "emissive": [0, "red", 0],
		"alphaMode": "Glass", "doubleSided": 1, "normalTexture": 5 })");
	CHECK(material.BaseColor == glm::vec4(1.0f));
	CHECK(material.Metallic == 0.0f);
	CHECK(material.Roughness == 1.0f);
	CHECK(material.AO == 1.0f);
	CHECK(material.EmissiveFactor == glm::vec3(0.0f));
	CHECK(material.Alpha == Material::AlphaMode::Opaque);
	CHECK_FALSE(material.DoubleSided);
	CHECK(material.NormalTexture == nullptr);
}

TEST_CASE("A broken material file is refused")
{
	MaterialTestFile test;
	Material material;
	CHECK_FALSE(LoadMaterial(test.File, material));  // There is no file yet
	fs::create_directories(test.Folder);
	for (const char* text : { "", "{ \"metallic\": ", "[1, 2]", "5" })
	{
		CAPTURE(text);
		std::ofstream(test.File) << text;
		CHECK_FALSE(LoadMaterial(test.File, material));
	}
}

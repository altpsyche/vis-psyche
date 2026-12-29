// Tests/src/TextureSetTests.cpp
// Chapter 72h: New Assets — which textures belong together.

#include <doctest.h>

#include <Core/TextureSets.h>

#include <VizEngine/Core/Material.h>

#include <string>
#include <vector>

using namespace Editor;
using Names = std::vector<std::string>;

static std::vector<TextureSet> Find(const Names& names, Names& leftOut)
{
	Names ids;
	for (const std::string& name : names) ids.push_back("assets/bricks/" + name);
	leftOut.clear();
	return FindTextureSets(ids, leftOut);
}

TEST_CASE("The names say which texture goes where")
{
	struct { Names Files; std::string Name, Color, Rough, Normal, Occlusion, Emissive; bool HasMetallic; } const sets[] =
	{
		{ { "red_brick_arm_1k.jpg", "red_brick_diff_1k.jpg", "red_brick_nor_gl_1k.jpg" }, "red_brick",
			"red_brick_diff_1k.jpg", "red_brick_arm_1k.jpg", "red_brick_nor_gl_1k.jpg", "red_brick_arm_1k.jpg", "", true },
		{ { "tiles_diff_2k.jpg", "tiles_rough_2k.jpg", "tiles_ao_2k.jpg" }, "tiles",
			"tiles_diff_2k.jpg", "tiles_rough_2k.jpg", "", "tiles_ao_2k.jpg", "", false },
		{ { "Bricks001_1K-JPG_Color.jpg", "Bricks001_1K-JPG_NormalGL.jpg", "Bricks001_1K-JPG_Roughness.jpg", "Bricks001_1K-JPG_AmbientOcclusion.jpg" }, "Bricks001",
			"Bricks001_1K-JPG_Color.jpg", "Bricks001_1K-JPG_Roughness.jpg", "Bricks001_1K-JPG_NormalGL.jpg", "Bricks001_1K-JPG_AmbientOcclusion.jpg", "", false },
		{ { "WaterBottle_baseColor.png", "WaterBottle_occlusionRoughnessMetallic.png", "WaterBottle_normal.png", "WaterBottle_emissive.png" }, "WaterBottle",
			"WaterBottle_baseColor.png", "WaterBottle_occlusionRoughnessMetallic.png", "WaterBottle_normal.png", "WaterBottle_occlusionRoughnessMetallic.png", "WaterBottle_emissive.png", true },
		{ { "chair_damask_basecolor.jpg", "chair_damask_roughmetal.jpg" }, "chair_damask", "chair_damask_basecolor.jpg", "chair_damask_roughmetal.jpg", "", "", "", true },
		{ { "wicker_basecolor.png", "wicker_occlusion-rough-metal.png" }, "wicker", "wicker_basecolor.png", "wicker_occlusion-rough-metal.png", "", "wicker_occlusion-rough-metal.png", "", true },
		{ { "goldleaf_col.png", "goldleaf_nrm.png", "goldleaf_orm.png" }, "goldleaf", "goldleaf_col.png", "goldleaf_orm.png", "goldleaf_nrm.png", "goldleaf_orm.png", "", true },
		{ { "chair_metal_roughness255.jpg" }, "chair_metal", "", "chair_metal_roughness255.jpg", "", "", "", false },
		{ { "color.png", "normal.png" }, "bricks", "color.png", "", "normal.png", "", "", false },
		{ { "wood.png", "Wood_Normal.png" }, "wood", "wood.png", "", "Wood_Normal.png", "", "", false },
		{ { "abnormal.png" }, "abnormal", "abnormal.png", "", "", "", "", false },
	};
	for (const auto& set : sets)
	{
		CAPTURE(set.Name);
		Names leftOut;
		const auto found = Find(set.Files, leftOut);
		REQUIRE(found.size() == 1);
		const auto full = [](const std::string& name) { return name.empty() ? name : "assets/bricks/" + name; };
		CHECK(found[0].Name == set.Name);
		CHECK(found[0].Color == full(set.Color));
		CHECK(found[0].MetallicRoughness == full(set.Rough));
		CHECK(found[0].Normal == full(set.Normal));
		CHECK(found[0].Occlusion == full(set.Occlusion));
		CHECK(found[0].Emissive == full(set.Emissive));
		CHECK(found[0].HasMetallic == set.HasMetallic);
		CHECK(leftOut.empty());
	}
}

TEST_CASE("Several sets, and textures without a place")
{
	Names leftOut;
	const auto sets = Find({ "a_diff.jpg", "b_diff.jpg", "a_nor_dx.jpg", "b_metallic.jpg", "a_disp.png", "b_albedo.jpg", "c_height.png" }, leftOut);
	REQUIRE(sets.size() == 2);
	CHECK(sets[0].Name == "a");
	CHECK(sets[0].Normal.empty());
	CHECK(sets[1].Name == "b");
	CHECK(sets[1].MetallicRoughness.empty());
	CHECK(leftOut.size() == 5);  // Also the second color of b
	CHECK(Find({}, leftOut).empty());
}

TEST_CASE("The values do not cover the textures")
{
	// Without files, because a texture needs OpenGL
	const auto material = MakeMaterial(TextureSet());
	CHECK(material->Roughness == VizEngine::Material().Roughness);
	CHECK(material->Metallic == 0.0f);
}

// Tests/src/AssetsTests.cpp
// Chapter 56: Asset Manager — every asset has one ID, however it is written.
// Loading needs OpenGL, so only the IDs are tested here.

#include <doctest.h>

#include <VizEngine/Core/Assets.h>

using VizEngine::Assets;

TEST_CASE("Different spellings give the same ID")
{
	CHECK(Assets::CleanID("assets/Duck.glb") == "assets/Duck.glb");
	CHECK(Assets::CleanID("./assets//birds/../Duck.glb") == "assets/Duck.glb");
	CHECK(Assets::CleanID("assets/birds/../Duck.glb#mesh/0") == "assets/Duck.glb#mesh/0");
	CHECK(Assets::CleanID("assets/Duck.glb#mesh/2/1") == "assets/Duck.glb#mesh/2/1");
	CHECK(Assets::CleanID("assets/./Duck.glb#material/0") == "assets/Duck.glb#material/0");  // Chapter 56b
}

TEST_CASE("A # in a file name is not a part")
{
	CHECK(Assets::CleanID("assets/C#/../take #2.png") == "assets/take #2.png");
	CHECK(Assets::CleanID("assets/take #2.glb#texture/0") == "assets/take #2.glb#texture/0");
}

TEST_CASE("A shape has all its numbers in the ID")
{
	CHECK(Assets::CleanID("builtin/cube") == "builtin/cube");
	CHECK(Assets::CleanID("builtin/plane") == "builtin/plane/1/1");
	CHECK(Assets::CleanID("builtin/plane/20.0/5") == "builtin/plane/20/5");
	CHECK(Assets::CleanID("builtin/plane/0.5") == "builtin/plane/0.5/1");
	CHECK(Assets::CleanID("builtin/sphere/2") == "builtin/sphere/2/32");
}

TEST_CASE("What cannot be an ID is refused")
{
	for (const char* id : { "", "Duck.glb", "../assets/Duck.glb", "#mesh/0", "Duck.glb#mesh/0",
		"builtin/", "builtin/duck", "builtin/cube/2", "builtin/plane/", "builtin/plane/20/", "builtin/plane/20/5/1",
		"builtin/plane/-1", "builtin/plane/0", "builtin/plane/nan", "builtin/plane/inf", "builtin/plane/5m",
		"builtin/sphere/1/2", "builtin/sphere/1/2.5", "builtin/sphere/1/1000000" })
	{
		CAPTURE(id);
		CHECK(Assets::CleanID(id) == "");
	}
}

TEST_CASE("No text means no sky")  // Chapter 58b
{
	CHECK(Assets::GetSky("") == nullptr);
	CHECK(Assets::FindID(Assets::GetSky("")) == "");
	CHECK(Assets::GetBrokenFiles().empty());
}

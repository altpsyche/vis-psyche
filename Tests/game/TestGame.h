// Tests/game/TestGame.h
// Chapter 66d: What the tests and their small game tell each other.
// Chapter 66e: There are two versions of it, and it gives something to the test.

#pragma once

#include <memory>
#include <string>

// The test puts a pointer to it into the context of the registry
struct TestGameOrder
{
	std::string What;          // An extra that this test wants
	std::string MaterialFile;
	std::string SceneFile;
	std::string Calls;         // One letter for each function of the game that runs
	int Loads = 0;             // Counted by a static variable of the library. 1 only if the old library was really gone
	int Version = 0;
	std::shared_ptr<void> Kept;  // As the renderer keeps the maps of a sky
};

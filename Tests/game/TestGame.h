// Tests/game/TestGame.h
// Chapter 66d: What the tests and their small game tell each other.

#pragma once

#include <string>

// The test puts a pointer to it into the context of the registry
struct TestGameOrder
{
	std::string What;          // An extra that this test wants
	std::string MaterialFile;
	std::string Calls;         // One letter for each function of the game that runs
	int Loads = 0;             // Counted by a static variable of the library. 1 only if the old library was really gone
};

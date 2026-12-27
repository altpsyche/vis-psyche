// Tests/game/WrongGame.cpp
// Chapter 66d: A game from another build. Nobody may call its function.

#include <VizEngine/Core/GameLibrary.h>

#include <cstdlib>

extern "C" VP_GAME_EXPORT const char* VizPsycheGameBuild() { return "engine 0.1, GCC 1.0, Release"; }
extern "C" VP_GAME_EXPORT void VizPsycheGame(VizEngine::SceneRuntime&) { std::abort(); }

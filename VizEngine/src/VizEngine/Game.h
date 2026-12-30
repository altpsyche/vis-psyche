// VizEngine/src/VizEngine/Game.h
// Chapter 68: Installed Engine — everything that a game needs. VizEngine.h is for programs.

#pragma once

// The start of the game: VP_GAME()
#include "VizEngine/Core/GameLibrary.h"

// The engine while it runs: input, clock, scenes, files, log
#include "VizEngine/Engine.h"
#include "VizEngine/Log.h"
#include "VizEngine/Core/Assets.h"
#include "VizEngine/Core/Files.h"
#include "VizEngine/Core/GameClock.h"
#include "VizEngine/Core/Input.h"
#include "VizEngine/Core/InputActions.h"
#include "VizEngine/Core/Paths.h"
#include "VizEngine/Core/SceneRuntime.h"

// What is in a scene
#include "VizEngine/Core/Components.h"
#include "VizEngine/Core/Light.h"
#include "VizEngine/Core/Prefab.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Core/Transform.h"

// Code of a game
#include "VizEngine/Core/Behaviour.h"
#include "VizEngine/Core/ComponentRegistry.h"
#include "VizEngine/Core/Messages.h"
#include "VizEngine/Core/Task.h"

// Text and lines on the screen
#include "VizEngine/GUI/UIManager.h"
#include "VizEngine/Renderer/DebugDraw.h"
#include "VizEngine/Renderer/EntityShapes.h"

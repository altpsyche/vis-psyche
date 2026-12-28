// VizEngine/src/VizEngine/GUI/ImGuiConfig.h
// Chapter 67b: The Editor Program — how ImGui is compiled, for the engine and for a program that uses its copy.
// imgui.h includes this file, because CMake gives its name in IMGUI_USER_CONFIG.

#pragma once

#include "VizEngine/Core.h"

// ImGui is inside of the engine library. This makes its functions visible from outside
#define IMGUI_API VizEngine_API

namespace VizEngine
{
	/** Logs the mistake, once for each line of code. A debug build stops there. */
	VizEngine_API void ReportImGuiMistake(const char* condition, const char* file, int line);
}

// The checks of ImGui itself, which a release build would not have
#define IM_ASSERT(condition) \
	((condition) ? static_cast<void>(0) : ::VizEngine::ReportImGuiMistake(#condition, __FILE__, __LINE__))

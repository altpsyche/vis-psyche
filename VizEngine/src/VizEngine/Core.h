// VizEngine/src/VizEngine/Core.h
// Chapter 4: DLL Architecture — VizEngine_API dllexport/dllimport visibility macro.
// Chapter 54: Debug and Release Builds — VP_DEBUG_BUILD.

#pragma once

// CMake defines NDEBUG in release builds. Our own name for the opposite is easier to read
#ifndef NDEBUG
    #define VP_DEBUG_BUILD
#endif

#ifdef VP_PLATFORM_WINDOWS
    #ifdef VP_BUILD_DLL
        #define VizEngine_API __declspec(dllexport)
    #else
        #define VizEngine_API __declspec(dllimport)
    #endif
#elif defined(__GNUC__) || defined(__clang__)
    #define VizEngine_API __attribute__((visibility("default")))
#else
    #define VizEngine_API  // Fallback for unknown compilers
#endif

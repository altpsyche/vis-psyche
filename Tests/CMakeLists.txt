project(VizEngineTests)

# =============================================================================
# Test Program (Chapter 54)
# =============================================================================
add_executable(VizEngineTests
    src/main.cpp
    src/TransformTests.cpp
    src/SceneTests.cpp
    src/PathsTests.cpp
    src/SettingsTests.cpp
    src/AssetsTests.cpp
    src/MaterialFileTests.cpp
    src/FileWatchTests.cpp
    src/ComponentRegistryTests.cpp
    src/SkyAtmosphereTests.cpp
    src/SceneFileTests.cpp
    src/PrefabTests.cpp
    src/PrefabEditingTests.cpp
    src/DebugDrawTests.cpp
    src/CullingTests.cpp
    src/GameClockTests.cpp
    src/FixedStepTests.cpp
    src/InputActionsTests.cpp
    src/SceneRuntimeTests.cpp
    src/BehaviourTests.cpp
    src/MessageTests.cpp
    src/TaskTests.cpp
)

target_link_libraries(VizEngineTests PRIVATE VizEngine)

# doctest is a single header. We do not need its own CMake file
target_include_directories(VizEngineTests PRIVATE ${CMAKE_SOURCE_DIR}/VizEngine/vendor/doctest/doctest)

if(MSVC)
    target_compile_options(VizEngineTests PRIVATE /W4 /utf-8 /Zc:preprocessor)
else()
    target_compile_options(VizEngineTests PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ctest runs the program. Its exit code says if all tests passed
add_test(NAME VizEngineTests COMMAND VizEngineTests)

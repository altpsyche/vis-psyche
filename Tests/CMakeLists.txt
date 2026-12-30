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
    src/GameLibraryTests.cpp
    src/EditorTests.cpp
    src/FieldFileTests.cpp
    src/ThemeTests.cpp
    src/SceneDocumentTests.cpp
    src/EditingTests.cpp
    src/HierarchyTests.cpp
    src/InspectorTests.cpp
    src/MaterialEditingTests.cpp
    src/ListFieldTests.cpp
    src/HistoryTests.cpp
    src/PickingTests.cpp
    src/ViewportIconTests.cpp
    src/VisibilityTests.cpp
    src/StatisticsTests.cpp
    src/GizmoTests.cpp
    src/PlacingTests.cpp
    src/PlayModeTests.cpp
    src/GameScreenTests.cpp
    src/AssetBrowserTests.cpp
    src/PreviewTests.cpp
    src/ThumbnailTests.cpp
    src/FileChangeTests.cpp
    src/FileImportTests.cpp
    src/TextureSetTests.cpp
    src/ProjectTests.cpp
    src/BuildTests.cpp
    src/ProjectSettingsTests.cpp
    src/ExportTests.cpp
    src/PackTests.cpp
    src/VersionTests.cpp
)

target_link_libraries(VizEngineTests PRIVATE VizEngine EditorCore)

# doctest is a single header. We do not need its own CMake file
target_include_directories(VizEngineTests PRIVATE ${CMAKE_SOURCE_DIR}/VizEngine/vendor/doctest/doctest)
target_compile_definitions(VizEngineTests PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)  # Or CHECK(pointer) fails in Visual Studio

if(MSVC)
    target_compile_options(VizEngineTests PRIVATE /W4 /utf-8 /Zc:preprocessor)
else()
    target_compile_options(VizEngineTests PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Two small games for GameLibraryTests.cpp (Chapter 66d). The second one pretends to come from another build
vizpsyche_add_game(TestGame game/TestGame.vizproject game/TestGame.cpp)
vizpsyche_add_game(WrongGame game/TestGame.vizproject game/WrongGame.cpp)
add_dependencies(VizEngineTests TestGame WrongGame)

# The first one after a change of its code (Chapter 66e)
vizpsyche_add_game(TestGame2 game/TestGame.vizproject game/TestGame.cpp)
target_compile_definitions(TestGame PRIVATE TEST_GAME_VERSION=1)
target_compile_definitions(TestGame2 PRIVATE TEST_GAME_VERSION=2)
add_dependencies(VizEngineTests TestGame2)

target_compile_definitions(VizEngineTests PRIVATE
    TEST_GAME="$<TARGET_FILE:TestGame>"
    TEST_GAME_2="$<TARGET_FILE:TestGame2>"
    TEST_WRONG_GAME="$<TARGET_FILE:WrongGame>"
    TEST_ENGINE="$<TARGET_FILE:VizEngine>"
    TEST_EDITOR_RESOURCES="${CMAKE_SOURCE_DIR}/VizEngine/src/resources/editor"
)

# ctest runs the program. Its exit code says if all tests passed
add_test(NAME VizEngineTests COMMAND VizEngineTests)

# Installs the engine, moves it, and builds a game that knows nothing else (Chapter 68)
add_test(NAME InstalledEngine COMMAND ${CMAKE_COMMAND}
    -DBUILD=${CMAKE_BINARY_DIR}
    -DCONFIG=$<CONFIG>
    -DGENERATOR=${CMAKE_GENERATOR}
    -DCOMPILER=${CMAKE_CXX_COMPILER}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/installed/RunTest.cmake
)

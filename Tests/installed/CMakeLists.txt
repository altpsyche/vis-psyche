# Chapter 68: A project that knows only the installed engine. RunTest.cmake builds it, and not the engine itself.
cmake_minimum_required(VERSION 3.21)
project(InstalledGame LANGUAGES CXX)

find_package(VizPsyche 1.0 REQUIRED)
vizpsyche_add_game(InstalledGame InstalledGame.vizproject src/InstalledGame.cpp)

# Does what the player does, without a window
add_executable(LoadGame src/LoadGame.cpp)
target_link_libraries(LoadGame PRIVATE VizPsyche::VizEngine)
if(WIN32)
    add_custom_command(TARGET LoadGame POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:LoadGame> $<TARGET_FILE_DIR:LoadGame>
        COMMAND_EXPAND_LISTS)
endif()

enable_testing()
add_test(NAME LoadGame COMMAND LoadGame $<TARGET_FILE_DIR:InstalledGame>/InstalledGame.paths.json)

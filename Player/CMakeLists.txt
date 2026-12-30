project(Player)

# Starts any game that is a library (Chapter 66d). See vizpsyche_add_game()
add_executable(Player src/Player.cpp)
target_link_libraries(Player PRIVATE VizEngine)

if(MSVC)
    target_compile_options(Player PRIVATE /W4)
else()
    target_compile_options(Player PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The editor copies this program next to the engine library of an exported game (Chapter 73c). $ORIGIN is its folder.
# Also in the build folder, where CMake would write the complete path of our computer into it
if(UNIX)
    set_target_properties(Player PROPERTIES INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib" BUILD_WITH_INSTALL_RPATH ON)
endif()

# A part of the package (Chapter 68). A game has to know where the player is, see vizpsyche_add_game()
add_executable(VizPsyche::Player ALIAS Player)
install(TARGETS Player EXPORT VizPsycheTargets)

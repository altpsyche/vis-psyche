project(Player)

# Starts any game that is a library (Chapter 66d). See vizpsyche_add_game()
add_executable(Player src/Player.cpp)
target_link_libraries(Player PRIVATE VizEngine)

if(MSVC)
    target_compile_options(Player PRIVATE /W4)
else()
    target_compile_options(Player PRIVATE -Wall -Wextra -Wpedantic)
endif()

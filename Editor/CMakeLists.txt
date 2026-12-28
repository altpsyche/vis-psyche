project(Editor)

# What the editor knows, without any UI (Chapter 67b). The tests use it too, and they have no window
add_library(EditorCore STATIC
    src/Core/EditorCamera.cpp
    src/Core/EditorCamera.h
    src/Core/IdleTimer.h
    src/Core/LogHistory.cpp
    src/Core/LogHistory.h
    src/Core/RenderingOptions.cpp
    src/Core/RenderingOptions.h
)
target_link_libraries(EditorCore PUBLIC VizEngine)
target_include_directories(EditorCore PUBLIC src)

# The program: panels, menus and keys
add_executable(Editor
    src/Main.cpp
    src/EditorApp.cpp
    src/EditorApp.h
    src/Commands.cpp
    src/Commands.h
    src/Panels/ViewportPanel.cpp
    src/Panels/ViewportPanel.h
    src/Panels/ConsolePanel.cpp
    src/Panels/ConsolePanel.h
    src/Panels/PreferencesPanel.cpp
    src/Panels/PreferencesPanel.h
)
target_link_libraries(Editor PRIVATE EditorCore VizEngineImGui)

foreach(target EditorCore Editor)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

# What it opens without an argument
vizpsyche_add_project(Editor ../Sandbox/Sandbox.vizproject)

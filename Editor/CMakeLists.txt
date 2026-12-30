project(Editor)

# What the editor knows, without any UI (Chapter 67b). The tests use it too, and they have no window
add_library(EditorCore STATIC
    src/Core/ActionDocument.cpp
    src/Core/ActionDocument.h
    src/Core/AssetFiles.cpp
    src/Core/AssetFiles.h
    src/Core/AssetList.cpp
    src/Core/AssetList.h
    src/Core/AssetPlacing.cpp
    src/Core/AssetPlacing.h
    src/Core/AssetUsers.cpp
    src/Core/AssetUsers.h
    src/Core/BrowserPlaces.cpp
    src/Core/BrowserPlaces.h
    src/Core/BuildOutput.cpp
    src/Core/BuildOutput.h
    src/Core/Calculation.cpp
    src/Core/Calculation.h
    src/Core/ComponentEditing.cpp
    src/Core/ComponentEditing.h
    src/Core/CopyChanges.cpp
    src/Core/CopyChanges.h
    src/Core/EditorCamera.cpp
    src/Core/EditorCamera.h
    src/Core/ExportCommand.cpp
    src/Core/ExportCommand.h
    src/Core/ExportFiles.cpp
    src/Core/ExportFiles.h
    src/Core/FieldEditing.cpp
    src/Core/FieldEditing.h
    src/Core/FileChanges.cpp
    src/Core/FileChanges.h
    src/Core/FileImport.cpp
    src/Core/FileImport.h
    src/Core/FolderList.cpp
    src/Core/FolderList.h
    src/Core/GameBuild.cpp
    src/Core/GameBuild.h
    src/Core/GameExport.cpp
    src/Core/GameExport.h
    src/Core/GameScreen.cpp
    src/Core/GameScreen.h
    src/Core/Gizmo.cpp
    src/Core/Gizmo.h
    src/Core/HierarchyLines.cpp
    src/Core/HierarchyLines.h
    src/Core/History.cpp
    src/Core/History.h
    src/Core/IconImage.cpp
    src/Core/IconImage.h
    src/Core/IdleTimer.h
    src/Core/ImportSources.cpp
    src/Core/ImportSources.h
    src/Core/Layout.cpp
    src/Core/Layout.h
    src/Core/LogHistory.cpp
    src/Core/LogHistory.h
    src/Core/NamedFiles.cpp
    src/Core/NamedFiles.h
    src/Core/MaterialEditing.cpp
    src/Core/MaterialEditing.h
    src/Core/Picking.cpp
    src/Core/Picking.h
    src/Core/PictureFolder.cpp
    src/Core/PictureFolder.h
    src/Core/PlayMode.cpp
    src/Core/PlayMode.h
    src/Core/Previews.cpp
    src/Core/Previews.h
    src/Core/ProgramFile.cpp
    src/Core/ProgramFile.h
    src/Core/Programs.cpp
    src/Core/Programs.h
    src/Core/ProjectDocument.cpp
    src/Core/ProjectDocument.h
    src/Core/ProjectList.cpp
    src/Core/ProjectList.h
    src/Core/ProjectTemplates.cpp
    src/Core/ProjectTemplates.h
    src/Core/Recovery.cpp
    src/Core/Recovery.h
    src/Core/RenderingOptions.cpp
    src/Core/RenderingOptions.h
    src/Core/SceneDocument.cpp
    src/Core/SceneDocument.h
    src/Core/SceneEditing.cpp
    src/Core/SceneEditing.h
    src/Core/SceneStatistics.cpp
    src/Core/SceneStatistics.h
    src/Core/Selection.cpp
    src/Core/Selection.h
    src/Core/Studio.cpp
    src/Core/Studio.h
    src/Core/Style.cpp
    src/Core/Style.h
    src/Core/Surfaces.cpp
    src/Core/Surfaces.h
    src/Core/TextHistory.cpp
    src/Core/TextHistory.h
    src/Core/TextureSets.cpp
    src/Core/TextureSets.h
    src/Core/Theme.cpp
    src/Core/Theme.h
    src/Core/Trash.cpp
    src/Core/Trash.h
    src/Core/ViewportIcons.cpp
    src/Core/ViewportIcons.h
    src/Core/Visibility.cpp
    src/Core/Visibility.h
)
target_link_libraries(EditorCore PUBLIC VizEngineImGui)  # Only Style.cpp needs it, and draws nothing (Chapter 67d)
target_include_directories(EditorCore PUBLIC src)
target_compile_definitions(EditorCore PRIVATE EDITOR_BUILD_TYPE="$<CONFIG>")  # GameBuild.cpp (Chapter 72j)

# The program: panels, menus and keys
add_executable(Editor
    src/Main.cpp
    src/EditorApp.cpp
    src/EditorApp.h
    src/Appearance.cpp
    src/Appearance.h
    src/CodeCommands.cpp
    src/CodeCommands.h
    src/EntityCommands.cpp
    src/EntityCommands.h
    src/ExportWindow.cpp
    src/ExportWindow.h
    src/FileCommands.cpp
    src/FileCommands.h
    src/ImportWindow.cpp
    src/ImportWindow.h
    src/Layouts.cpp
    src/Layouts.h
    src/ProjectSettingsWindow.cpp
    src/ProjectSettingsWindow.h
    src/SceneFiles.cpp
    src/SceneFiles.h
    src/StartScreen.cpp
    src/StartScreen.h
    src/Commands.cpp
    src/Commands.h
    src/Icons.h
    src/Panels/ActionsPage.cpp
    src/Panels/ActionsPage.h
    src/Panels/AssetDrag.cpp
    src/Panels/AssetDrag.h
    src/Panels/AssetPanel.cpp
    src/Panels/AssetPanel.h
    src/Panels/AssetPicture.cpp
    src/Panels/AssetPicture.h
    src/Panels/FieldWidgets.cpp
    src/Panels/FieldWidgets.h
    src/Panels/FileDialog.cpp
    src/Panels/FileDialog.h
    src/Panels/FilePlace.cpp
    src/Panels/FilePlace.h
    src/Panels/GamePanel.cpp
    src/Panels/GamePanel.h
    src/Panels/HierarchyPanel.cpp
    src/Panels/HierarchyPanel.h
    src/Panels/HistoryPanel.cpp
    src/Panels/HistoryPanel.h
    src/Panels/InspectorPanel.cpp
    src/Panels/InspectorPanel.h
    src/Panels/PanelWindow.h
    src/Panels/Picker.cpp
    src/Panels/Picker.h
    src/Panels/StatisticsPanel.cpp
    src/Panels/StatisticsPanel.h
    src/Panels/ViewportPanel.cpp
    src/Panels/ViewportPanel.h
    src/Panels/ConsolePanel.cpp
    src/Panels/ConsolePanel.h
    src/Panels/NamePopup.cpp
    src/Panels/NamePopup.h
    src/Panels/PreferencesPanel.cpp
    src/Panels/PreferencesPanel.h
)
target_link_libraries(Editor PRIVATE EditorCore)

foreach(target EditorCore Editor)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

# Where the engine is, and an example for the list of projects (Chapter 72i)
vizpsyche_add_project(Editor ../Sandbox/Sandbox.vizproject)

# A part of the package (Chapter 68)
install(TARGETS Editor)

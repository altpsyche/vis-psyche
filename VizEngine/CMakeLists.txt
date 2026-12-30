# VizEngine/CMakeLists.txt

project(VizEngine)

# =============================================================================
# Source Files
# =============================================================================
set(VIZENGINE_SOURCES
    # Core
    src/VizEngine/Application.cpp
    src/VizEngine/Log.cpp
    src/VizEngine/Core/Mesh.cpp
    src/VizEngine/Core/Bounds.cpp
    src/VizEngine/Core/Triangles.cpp
    src/VizEngine/Core/CPUTimer.cpp
    src/VizEngine/Core/GameClock.cpp
    src/VizEngine/Core/TimeAverages.cpp
    src/VizEngine/Core/Camera.cpp
    src/VizEngine/Core/Scene.cpp
    src/VizEngine/Core/TinyGLTF.cpp
    src/VizEngine/Core/Model.cpp
    src/VizEngine/Core/Input.cpp
    src/VizEngine/Core/InputActions.cpp
    src/VizEngine/Core/InputFile.cpp
    src/VizEngine/Core/Paths.cpp
    src/VizEngine/Core/ProjectSettings.cpp
    src/VizEngine/Core/Image.cpp
    src/VizEngine/Core/Files.cpp
    src/VizEngine/Core/PackFile.cpp
    src/VizEngine/Core/Settings.cpp
    src/VizEngine/Core/Assets.cpp
    src/VizEngine/Core/MaterialFile.cpp
    src/VizEngine/Core/FileWatch.cpp
    src/VizEngine/Core/ComponentRegistry.cpp
    src/VizEngine/Core/Behaviour.cpp
    src/VizEngine/Core/Messages.cpp
    src/VizEngine/Core/ComponentFile.cpp
    src/VizEngine/Core/FieldFile.cpp
    src/VizEngine/Core/UUID.cpp
    src/VizEngine/Core/SceneFile.cpp
    src/VizEngine/Core/SceneChanges.cpp
    src/VizEngine/Core/SceneRuntime.cpp
    src/VizEngine/Core/GameLibrary.cpp
    src/VizEngine/Core/Prefab.cpp
src/VizEngine/Engine.cpp
    src/VizEngine/Core/Material.cpp
    # GUI
    src/VizEngine/GUI/UIManager.cpp
    src/VizEngine/GUI/Inspector.cpp
    # OpenGL
    src/VizEngine/OpenGL/ErrorHandling.cpp
    src/VizEngine/OpenGL/GLFWManager.cpp
    src/VizEngine/OpenGL/VertexBuffer.cpp    # NEW
    src/VizEngine/OpenGL/IndexBuffer.cpp     # NEW
    src/VizEngine/OpenGL/VertexArray.cpp     # NEW
    src/VizEngine/OpenGL/Shader.cpp
    src/VizEngine/OpenGL/Renderer.cpp
    src/VizEngine/OpenGL/Texture.cpp
    src/VizEngine/OpenGL/glad.c
    src/VizEngine/OpenGL/FullscreenQuad.cpp
    src/VizEngine/OpenGL/Texture3D.cpp
    src/VizEngine/OpenGL/ShaderStorageBuffer.cpp
    src/VizEngine/OpenGL/GPUTimer.cpp
    # Renderer
    src/VizEngine/Renderer/Sky.cpp
    src/VizEngine/Renderer/SkyAtmosphere.cpp
    src/VizEngine/Renderer/Skybox.cpp
    src/VizEngine/OpenGL/Framebuffer.cpp
    src/VizEngine/OpenGL/CubemapUtils.cpp
    src/VizEngine/Renderer/Bloom.cpp
    src/VizEngine/Renderer/RenderMaterial.cpp
    src/VizEngine/Renderer/PBRMaterial.cpp
    src/VizEngine/Renderer/UnlitMaterial.cpp
    src/VizEngine/Renderer/MaterialFactory.cpp
    src/VizEngine/Renderer/ShadowPass.cpp
    src/VizEngine/Renderer/DepthNormalPrepass.cpp
    src/VizEngine/Renderer/SSAOEffect.cpp
    src/VizEngine/Renderer/SSREffect.cpp
    src/VizEngine/Renderer/PostProcessPipeline.cpp
    src/VizEngine/Renderer/ForwardRenderPath.cpp
    src/VizEngine/Renderer/ForwardPlusRenderPath.cpp
    src/VizEngine/Renderer/DeferredRenderPath.cpp
    src/VizEngine/Renderer/RenderView.cpp
    src/VizEngine/Renderer/SceneRenderer.cpp
    src/VizEngine/Renderer/LightManager.cpp
    src/VizEngine/Renderer/DebugDraw.cpp
    src/VizEngine/Renderer/DebugLinePass.cpp
    src/VizEngine/Renderer/SelectionPass.cpp
    src/VizEngine/Renderer/EntityShapes.cpp
    src/VizEngine/Renderer/LineList.cpp
    src/VizEngine/Renderer/IconPass.cpp
    src/VizEngine/Renderer/GridPass.cpp
)

set(VIZENGINE_HEADERS
    src/VizEngine/Game.h
    # Core headers
    src/VizEngine.h
    src/VizEngine/Application.h
    src/VizEngine/Core.h
    src/VizEngine/EntryPoint.h
    src/VizEngine/Log.h
    src/VizEngine/Core/Mesh.h
    src/VizEngine/Core/Bounds.h
    src/VizEngine/Core/Triangles.h
    src/VizEngine/Core/CPUTimer.h
    src/VizEngine/Core/TimeAverages.h
    src/VizEngine/Core/Transform.h
    src/VizEngine/Core/Camera.h
    src/VizEngine/Core/Scene.h
    src/VizEngine/Core/Components.h
    src/VizEngine/Core/GameClock.h
    src/VizEngine/Core/Light.h
    src/VizEngine/Core/Model.h
    src/VizEngine/Core/Material.h
    src/VizEngine/Core/Input.h
    src/VizEngine/Core/InputActions.h
    src/VizEngine/Core/InputFile.h
    src/VizEngine/Core/Paths.h
    src/VizEngine/Core/ProjectSettings.h
    src/VizEngine/Core/Image.h
    src/VizEngine/Core/Files.h
    src/VizEngine/Core/PackFile.h
    src/VizEngine/Core/Settings.h
    src/VizEngine/Core/Assets.h
    src/VizEngine/Core/MaterialFile.h
    src/VizEngine/Core/FileWatch.h
    src/VizEngine/Core/ComponentRegistry.h
    src/VizEngine/Core/Behaviour.h
    src/VizEngine/Core/Messages.h
    src/VizEngine/Core/Task.h
    src/VizEngine/Core/ComponentFile.h
    src/VizEngine/Core/FieldFile.h
    src/VizEngine/Core/UUID.h
    src/VizEngine/Core/JsonFiles.h
    src/VizEngine/Core/SceneFile.h
    src/VizEngine/Core/SceneChanges.h
    src/VizEngine/Core/SceneRuntime.h
    src/VizEngine/Core/GameLibrary.h
    src/VizEngine/Core/Prefab.h
src/VizEngine/Engine.h
    # Events headers
    src/VizEngine/Events/Event.h
    src/VizEngine/Events/ApplicationEvent.h
    src/VizEngine/Events/KeyEvent.h
    src/VizEngine/Events/MouseEvent.h
    # GUI headers
    src/VizEngine/GUI/UIManager.h
    src/VizEngine/GUI/Inspector.h
    src/VizEngine/GUI/ImGuiConfig.h
    # OpenGL headers
    src/VizEngine/OpenGL/ErrorHandling.h
    src/VizEngine/OpenGL/GLFWManager.h
    src/VizEngine/OpenGL/VertexBuffer.h       # NEW
    src/VizEngine/OpenGL/IndexBuffer.h        # NEW
    src/VizEngine/OpenGL/VertexArray.h        # NEW
    src/VizEngine/OpenGL/VertexBufferLayout.h # NEW
    src/VizEngine/OpenGL/Shader.h
    src/VizEngine/OpenGL/Renderer.h
    src/VizEngine/OpenGL/Texture.h
    include/glad/glad.h
    include/KHR/khrplatform.h
    src/VizEngine/OpenGL/FullscreenQuad.h
    src/VizEngine/OpenGL/Texture3D.h
    src/VizEngine/OpenGL/Commons.h
    src/VizEngine/OpenGL/ShaderStorageBuffer.h
    src/VizEngine/OpenGL/GPUTimer.h
    # Renderer headers
    src/VizEngine/Renderer/Sky.h
    src/VizEngine/Renderer/SkyAtmosphere.h
    src/VizEngine/Renderer/Skybox.h
    src/VizEngine/OpenGL/Framebuffer.h
    src/VizEngine/OpenGL/CubemapUtils.h
    src/VizEngine/Renderer/Bloom.h
    src/VizEngine/Renderer/MaterialParameter.h
    src/VizEngine/Renderer/RenderMaterial.h
    src/VizEngine/Renderer/PBRMaterial.h
    src/VizEngine/Renderer/UnlitMaterial.h
    src/VizEngine/Renderer/MaterialFactory.h
    src/VizEngine/Renderer/RenderPassData.h
    src/VizEngine/Renderer/RenderPath.h
    src/VizEngine/Renderer/ShadowPass.h
    src/VizEngine/Renderer/DepthNormalPrepass.h
    src/VizEngine/Renderer/SSAOEffect.h
    src/VizEngine/Renderer/SSREffect.h
    src/VizEngine/Renderer/PostProcessPipeline.h
    src/VizEngine/Renderer/ForwardRenderPath.h
    src/VizEngine/Renderer/ForwardPlusRenderPath.h
    src/VizEngine/Renderer/DeferredRenderPath.h
    src/VizEngine/Renderer/RenderView.h
    src/VizEngine/Renderer/SceneState.h
    src/VizEngine/Renderer/SceneRenderer.h
    src/VizEngine/Renderer/LightManager.h
    src/VizEngine/Renderer/DebugDraw.h
    src/VizEngine/Renderer/DebugLinePass.h
    src/VizEngine/Renderer/SelectionPass.h
    src/VizEngine/Renderer/EntityShapes.h
    src/VizEngine/Renderer/LineList.h
    src/VizEngine/Renderer/IconPass.h
    src/VizEngine/Renderer/GridPass.h
)

# Vendor sources
set(VENDOR_SOURCES
    vendor/stb_image/stb_image.cpp
    # ImGui
    vendor/imgui/imgui.cpp
    vendor/imgui/imgui_demo.cpp
    vendor/imgui/imgui_draw.cpp
    vendor/imgui/imgui_tables.cpp
    vendor/imgui/imgui_widgets.cpp
    vendor/imgui/misc/cpp/imgui_stdlib.cpp  # InputText with std::string (Chapter 58)
    vendor/imgui/backends/imgui_impl_glfw.cpp
    vendor/imgui/backends/imgui_impl_opengl3.cpp
)

# =============================================================================
# Hash of the Headers (Chapter 66e)
# =============================================================================
# A game only fits if it was compiled with the same headers. The hash changes only its own file, so a build
# compiles what includes it, and not everything. The empty file says when it was calculated
set(HASH_FILE ${CMAKE_CURRENT_BINARY_DIR}/generated/VizEngineHash.h)
add_custom_command(
    OUTPUT ${HASH_FILE}.stamp
    BYPRODUCTS ${HASH_FILE}
    COMMAND ${CMAKE_COMMAND} -DFOLDER=${CMAKE_CURRENT_SOURCE_DIR} -DOUTPUT=${HASH_FILE}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/HashHeaders.cmake
    COMMAND ${CMAKE_COMMAND} -E touch ${HASH_FILE}.stamp
    DEPENDS ${VIZENGINE_HEADERS} cmake/HashHeaders.cmake
    COMMENT "Hashing the headers of the engine"
    VERBATIM
)

# =============================================================================
# Library Target (DLL)
# =============================================================================
add_library(VizEngine SHARED
    ${VIZENGINE_SOURCES}
    ${VIZENGINE_HEADERS}
    ${VENDOR_SOURCES}
    ${HASH_FILE}.stamp
)

source_group("Source Files" FILES ${VIZENGINE_SOURCES})
source_group("Header Files" FILES ${VIZENGINE_HEADERS})

# Hide every symbol without VizEngine_API, as a Windows DLL does
set_target_properties(VizEngine PROPERTIES
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
)

# =============================================================================
# Include Directories
# =============================================================================
target_include_directories(VizEngine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/vendor/glm/glm>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/vendor/spdlog/include>  # NEW
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/vendor/entt/src>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/generated>  # VizEngineHash.h (Chapter 66e)
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/vendor/glfw/include
        ${CMAKE_CURRENT_SOURCE_DIR}/vendor/stb_image
        ${CMAKE_CURRENT_SOURCE_DIR}/vendor/imgui
        ${CMAKE_CURRENT_SOURCE_DIR}/vendor/imgui/backends
        ${CMAKE_CURRENT_SOURCE_DIR}/vendor/tinygltf
)

# =============================================================================
# Compile Definitions
# =============================================================================
target_compile_definitions(VizEngine
    PUBLIC
        $<$<PLATFORM_ID:Windows>:VP_PLATFORM_WINDOWS>
        # Lets spdlog open files whose names are not ASCII (Chapter 55)
        $<$<PLATFORM_ID:Windows>:SPDLOG_WCHAR_FILENAMES>
        VP_ENGINE_VERSION="${VizPsyche_VERSION}"  # A game has to have the same (Chapter 66d)
    PRIVATE
        VP_BUILD_DLL
        "IMGUI_USER_CONFIG=\"VizEngine/GUI/ImGuiConfig.h\""  # Chapter 67b
        _CRT_SECURE_NO_WARNINGS
)

# =============================================================================
# Compiler Warnings
# =============================================================================
# PUBLIC: our headers need C++20, so every program that uses them does too (Chapter 55)
target_compile_features(VizEngine PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(VizEngine
      PUBLIC
        /utf-8              # Required by spdlog
        /Zc:preprocessor    # Required for __VA_OPT__ in Log.h
      PRIVATE
        /W4
        /wd4251
        /wd4275
    )
else()
    target_compile_options(VizEngine PRIVATE
        -Wall -Wextra -Wpedantic
    )
    # Not our code, and stb_image_write.h has many warnings (Chapter 72c)
    set_source_files_properties(vendor/stb_image/stb_image.cpp PROPERTIES COMPILE_OPTIONS -w)
endif()

# =============================================================================
# Link Libraries
# =============================================================================
target_link_libraries(VizEngine
    PRIVATE
        glfw
        ${CMAKE_DL_LIBS}  # dlopen() (Chapter 66d)
        $<$<PLATFORM_ID:Windows>:opengl32>
        $<$<PLATFORM_ID:Linux>:GL>
)

# =============================================================================
# ImGui for a Program (Chapter 67b)
# =============================================================================
# Only headers: the code is in the engine library, so there is one ImGui with one context.
# A program that links this target can include imgui.h. Games and the Sandbox use UIManager
add_library(VizEngineImGui INTERFACE)
target_link_libraries(VizEngineImGui INTERFACE VizEngine)
target_include_directories(VizEngineImGui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/vendor/imgui)
target_compile_definitions(VizEngineImGui INTERFACE "IMGUI_USER_CONFIG=\"VizEngine/GUI/ImGuiConfig.h\"")

# =============================================================================
# Projects (Chapter 55)
# =============================================================================
set_property(GLOBAL PROPERTY VIZPSYCHE_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/resources")
set_property(GLOBAL PROPERTY VIZPSYCHE_VERSION ${VizPsyche_VERSION})  # Chapter 73e
include(cmake/VizPsycheGame.cmake)

# =============================================================================
# Installed Engine (Chapter 68)
# =============================================================================
# The package calls the library VizPsyche::VizEngine. With this, it has the same name in the source tree
add_library(VizPsyche::VizEngine ALIAS VizEngine)

# Game.h and everything that it includes. Nobody else sees the other headers, so we can change them
set(GAME_HEADERS
    VizEngine/Core.h
    VizEngine/Core/Assets.h
    VizEngine/Core/Behaviour.h
    VizEngine/Core/Bounds.h
    VizEngine/Core/CPUTimer.h
    VizEngine/Core/Camera.h
    VizEngine/Core/ComponentRegistry.h
    VizEngine/Core/Components.h
    VizEngine/Core/FileWatch.h
    VizEngine/Core/Files.h
    VizEngine/Core/GameClock.h
    VizEngine/Core/GameLibrary.h
    VizEngine/Core/Input.h
    VizEngine/Core/InputActions.h
    VizEngine/Core/Light.h
    VizEngine/Core/Material.h
    VizEngine/Core/Mesh.h
    VizEngine/Core/Messages.h
    VizEngine/Core/Model.h
    VizEngine/Core/Paths.h
    VizEngine/Core/ProjectSettings.h
    VizEngine/Core/Prefab.h
    VizEngine/Core/Scene.h
    VizEngine/Core/SceneRuntime.h
    VizEngine/Core/Settings.h
    VizEngine/Core/Task.h
    VizEngine/Core/TimeAverages.h
    VizEngine/Core/Transform.h
    VizEngine/Core/Triangles.h
    VizEngine/Core/UUID.h
    VizEngine/Engine.h
    VizEngine/GUI/UIManager.h
    VizEngine/Game.h
    VizEngine/Log.h
    VizEngine/OpenGL/IndexBuffer.h
    VizEngine/OpenGL/Texture.h
    VizEngine/OpenGL/VertexArray.h
    VizEngine/OpenGL/VertexBuffer.h
    VizEngine/OpenGL/VertexBufferLayout.h
    VizEngine/Renderer/DebugDraw.h
    VizEngine/Renderer/EntityShapes.h
    VizEngine/Renderer/LineList.h
    VizEngine/Renderer/RenderPassData.h
    VizEngine/Renderer/Sky.h
)
foreach(header IN LISTS GAME_HEADERS)
    get_filename_component(folder ${header} DIRECTORY)
    install(FILES src/${header} DESTINATION include/${folder})
endforeach()

# What these headers include themselves. The folder keeps our GLM apart from the one of the system
install(
    DIRECTORY
        include/
        ${CMAKE_CURRENT_BINARY_DIR}/generated/
        vendor/glm/glm/
        vendor/spdlog/include/
        vendor/entt/src/
    DESTINATION include/vizpsyche-vendor
    FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp" PATTERN "*.inl"
)
target_include_directories(VizEngine PUBLIC
    $<INSTALL_INTERFACE:include>
    $<INSTALL_INTERFACE:include/vizpsyche-vendor>
)

set(RESOURCES_FOLDER share/vizpsyche/resources)
install(DIRECTORY src/resources/ DESTINATION ${RESOURCES_FOLDER})

# The library, and a file that describes it to CMake. Player/CMakeLists.txt adds the player to the same file
set(PACKAGE_FOLDER lib/cmake/VizPsyche)
install(TARGETS VizEngine EXPORT VizPsycheTargets)
install(EXPORT VizPsycheTargets NAMESPACE VizPsyche:: DESTINATION ${PACKAGE_FOLDER})
if(MSVC)
    install(FILES $<TARGET_PDB_FILE:VizEngine> DESTINATION bin OPTIONAL)  # For the debugger
endif()

# What find_package(VizPsyche) looks for
include(CMakePackageConfigHelpers)
configure_package_config_file(cmake/VizPsycheConfig.cmake.in VizPsycheConfig.cmake
    INSTALL_DESTINATION ${PACKAGE_FOLDER}
    PATH_VARS RESOURCES_FOLDER
)
write_basic_package_version_file(VizPsycheConfigVersion.cmake
    VERSION ${VizPsyche_VERSION}
    COMPATIBILITY SameMinorVersion
)

# The same for the build folder, so that the editor can build games without an installed engine (Chapter 72j).
# These files name the places in the source tree and in the build folder
set(BUILD_PACKAGE_FOLDER ${CMAKE_BINARY_DIR}/${PACKAGE_FOLDER})
set(RESOURCES_FOLDER ${CMAKE_CURRENT_SOURCE_DIR}/src/resources)
configure_package_config_file(cmake/VizPsycheConfig.cmake.in ${BUILD_PACKAGE_FOLDER}/VizPsycheConfig.cmake
    INSTALL_DESTINATION ${BUILD_PACKAGE_FOLDER}
    PATH_VARS RESOURCES_FOLDER
    INSTALL_PREFIX ${CMAKE_BINARY_DIR}
)
configure_file(${CMAKE_CURRENT_BINARY_DIR}/VizPsycheConfigVersion.cmake ${BUILD_PACKAGE_FOLDER}/VizPsycheConfigVersion.cmake COPYONLY)
configure_file(cmake/VizPsycheGame.cmake ${BUILD_PACKAGE_FOLDER}/VizPsycheGame.cmake COPYONLY)
export(EXPORT VizPsycheTargets NAMESPACE VizPsyche:: FILE ${BUILD_PACKAGE_FOLDER}/VizPsycheTargets.cmake)

install(
    FILES
        ${CMAKE_CURRENT_BINARY_DIR}/VizPsycheConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/VizPsycheConfigVersion.cmake
        cmake/VizPsycheGame.cmake
    DESTINATION ${PACKAGE_FOLDER}
)

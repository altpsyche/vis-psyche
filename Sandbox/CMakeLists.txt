project(Sandbox)

# =============================================================================
# Source Files
# =============================================================================
set(SANDBOX_SOURCES
    src/SandboxApp.cpp
)

# =============================================================================
# Executable Target
# =============================================================================
add_executable(Sandbox ${SANDBOX_SOURCES})

# =============================================================================
# Link Libraries
# =============================================================================
# VizEngine propagates ImGui via PUBLIC linkage, so Sandbox gets it automatically
target_link_libraries(Sandbox PRIVATE VizEngine)

# =============================================================================
# Compile Definitions
# =============================================================================

# =============================================================================
# Compile Definitions
# =============================================================================
target_compile_definitions(Sandbox PRIVATE
    $<$<PLATFORM_ID:Windows>:VP_PLATFORM_WINDOWS>
)

# =============================================================================
# Compiler Warnings
# =============================================================================
if(MSVC)
    target_compile_options(Sandbox PRIVATE /W4 /utf-8 /Zc:preprocessor)
else()
    target_compile_options(Sandbox PRIVATE -Wall -Wextra -Wpedantic)
endif()

# =============================================================================
# Visual Studio Debugger Configuration
# =============================================================================
# Set working directory to where the executable and resources are located
set_target_properties(Sandbox PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Sandbox>"
)

# =============================================================================
# Copy Resources
# =============================================================================
# A custom target runs on every build. A POST_BUILD command runs only when the executable is linked again,
# so an edited shader would not be copied until some C++ code changed too.

# Folder of the executable. Visual Studio adds a folder per configuration (Debug, Release).
# Not $<TARGET_FILE_DIR:Sandbox>: before CMake 3.19 that makes this target depend on Sandbox, a cycle
set(SANDBOX_OUTPUT_DIR "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
get_property(IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(IS_MULTI_CONFIG)
    set(SANDBOX_OUTPUT_DIR "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>")
endif()

add_custom_target(SandboxResources
    COMMENT "Copying resources to output directory..."
    # Copy shaders and textures
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SANDBOX_OUTPUT_DIR}/resources"
    COMMAND ${CMAKE_COMMAND} -E copy_directory 
        "${CMAKE_SOURCE_DIR}/VizEngine/src/resources" 
        "${SANDBOX_OUTPUT_DIR}/resources"
    # Copy glTF sample assets (only the ones we use, to save space)
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/VizEngine/assets/gltf-samples/Models/ClearcoatWicker/glTF"
        "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/ClearcoatWicker/glTF"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/VizEngine/assets/gltf-samples/Models/AlphaBlendModeTest/glTF"
        "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/AlphaBlendModeTest/glTF"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/VizEngine/assets/gltf-samples/Models/ChairDamaskPurplegold/glTF"
        "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/ChairDamaskPurplegold/glTF"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/VizEngine/assets/gltf-samples/Models/IridescentDishWithOlives/glTF"
        "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/IridescentDishWithOlives/glTF"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/Duck/glTF-Binary"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_SOURCE_DIR}/VizEngine/assets/gltf-samples/Models/Duck/glTF-Binary/Duck.glb"
        "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/Duck/glTF-Binary/"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/WaterBottle/glTF-Binary"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_SOURCE_DIR}/VizEngine/assets/gltf-samples/Models/WaterBottle/glTF-Binary/WaterBottle.glb"
        "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/WaterBottle/glTF-Binary/"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/GlassVaseFlowers/glTF-Binary"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_SOURCE_DIR}/VizEngine/assets/gltf-samples/Models/GlassVaseFlowers/glTF-Binary/GlassVaseFlowers.glb"
        "${SANDBOX_OUTPUT_DIR}/assets/gltf-samples/Models/GlassVaseFlowers/glTF-Binary/"
    VERBATIM
)
add_dependencies(Sandbox SandboxResources)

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
# Project (Chapter 55)
# =============================================================================
# The program reads the source folders, so nothing has to be copied
vizpsyche_add_project(Sandbox Sandbox.vizproject)

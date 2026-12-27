project(Sandbox)

set(SANDBOX_SOURCES src/SandboxApp.cpp)

add_executable(Sandbox ${SANDBOX_SOURCES})

target_link_libraries(Sandbox PRIVATE VizEngine)

if(MSVC)
    target_compile_options(Sandbox PRIVATE /W4 /utf-8 /Zc:preprocessor)
else()
    target_compile_options(Sandbox PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Start in the executable's folder when debugging in Visual Studio
set_target_properties(Sandbox PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Sandbox>"
)

# The program reads the source folders, so nothing has to be copied (Chapter 55)
vizpsyche_add_project(Sandbox Sandbox.vizproject)

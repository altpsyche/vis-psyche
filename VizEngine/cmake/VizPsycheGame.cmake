# Chapter 68: The functions for projects and games. The source tree and the installed package both use this file.

# Writes a paths file. It says where the engine, the project and the library of the game are.
# "library" is empty if the program contains its game itself (Chapter 66d)
function(vizpsyche_write_paths file project_file library)
    get_filename_component(project_file "${project_file}" ABSOLUTE)
    if(NOT EXISTS "${project_file}")
        message(FATAL_ERROR "There is no project file ${project_file}")
    endif()
    get_property(resources GLOBAL PROPERTY VIZPSYCHE_RESOURCES)  # Source tree or package (Chapter 68)
    file(GENERATE OUTPUT "${file}" CONTENT "{
  \"engine\": \"${resources}\",
  \"project\": \"${project_file}\",
  \"library\": \"${library}\"
}
")
endfunction()

# For a program: <program>.paths.json next to it, so it finds its files from any working directory
function(vizpsyche_add_project target project_file)
    vizpsyche_write_paths("$<TARGET_FILE_DIR:${target}>/$<TARGET_FILE_BASE_NAME:${target}>.paths.json"
        "${project_file}" "")
endfunction()

# For a game: a library that the player loads, and <game>.paths.json next to the player (Chapter 66d),
# or next to the game if the engine is installed (Chapter 68).
# The source files come after the project file
function(vizpsyche_add_game target project_file)
    add_library(${target} MODULE ${ARGN})  # MODULE: nobody links it, a program loads it
    target_link_libraries(${target} PRIVATE VizPsyche::VizEngine)
    add_dependencies(${target} VizPsyche::Player)

    # Without this, GCC marks some static variables in a way that keeps the library in memory forever
    target_compile_options(${target} PRIVATE $<$<CXX_COMPILER_ID:GNU>:-fno-gnu-unique>)

    # Without this, Visual Studio believes that an extern "C" function such as VP_GAME() never throws
    if(MSVC)
        target_compile_options(${target} PRIVATE /EHc-)
    endif()

    # The player looks at this file, and not at the library, which can take seconds to write (Chapter 66e).
    # While it exists, the library is complete
    set(stamp "$<TARGET_FILE:${target}>.stamp")
    add_custom_command(TARGET ${target} PRE_LINK COMMAND ${CMAKE_COMMAND} -E rm -f "${stamp}" VERBATIM)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E touch "${stamp}" VERBATIM)

    get_target_property(is_installed VizPsyche::Player IMPORTED)
    if(is_installed)
        set(paths_file "$<TARGET_FILE_DIR:${target}>/${target}.paths.json")
    else()
        set(paths_file "$<TARGET_FILE_DIR:Player>/${target}.paths.json")
    endif()
    vizpsyche_write_paths("${paths_file}" "${project_file}" "$<TARGET_FILE:${target}>")

    # What Visual Studio starts for this library
    set_target_properties(${target} PROPERTIES
        VS_DEBUGGER_COMMAND "$<TARGET_FILE:VizPsyche::Player>"
        VS_DEBUGGER_COMMAND_ARGUMENTS "\"${paths_file}\""
    )
endfunction()

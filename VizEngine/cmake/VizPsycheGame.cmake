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

# Warns if the project was made for another version of the engine (Chapter 73e).
# The editor asks, but nobody asks in a terminal
function(vizpsyche_check_version project_file)
    file(READ "${project_file}" text)
    string(JSON made_for ERROR_VARIABLE missing GET "${text}" engine)
    get_property(version GLOBAL PROPERTY VIZPSYCHE_VERSION)
    string(REGEX MATCH "^[0-9]+\\.[0-9]+" version "${version}")
    if(NOT missing AND NOT made_for VERSION_EQUAL version)
        message(WARNING "This project was made for version ${made_for} of the engine, and this is ${version}. "
            "Open it in the editor, which can update an older one")
    endif()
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
    get_filename_component(project_file "${project_file}" ABSOLUTE)
    vizpsyche_check_version("${project_file}")

    # The runtime of Visual C++, for players who do not have it (Chapter 73e). It has to be at least as new as the
    # compiler of the game, so it is the one of this Visual Studio. The export reads the list
    if(MSVC AND CMAKE_HOST_WIN32)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)  # Only tell us where they are
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_NO_WARNINGS TRUE)  # The export has one of its own
        include(InstallRequiredSystemLibraries)
        list(JOIN CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS "\n" runtime)
        file(GENERATE OUTPUT "$<TARGET_FILE:${target}>.runtime.txt" CONTENT "${runtime}\n")
    endif()

    # What Visual Studio starts for this library
    set_target_properties(${target} PROPERTIES
        VS_DEBUGGER_COMMAND "$<TARGET_FILE:VizPsyche::Player>"
        VS_DEBUGGER_COMMAND_ARGUMENTS "\"${paths_file}\""
    )
endfunction()

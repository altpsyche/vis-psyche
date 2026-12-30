# Packaging/Package.cmake
# Chapter 73f: Release 0.1 — makes all downloads of one version, and tests them. It needs Docker, Git and CMake:
#
#   cmake -DACCEPT_MICROSOFT_LICENSE=ON -P Packaging/Package.cmake
#
# The Windows part downloads the compiler of Visual Studio, whose license you accept with this option:
# https://visualstudio.microsoft.com/license-terms/vs2022-ga-diagnosticbuildtools/
#
#   -DSYSTEMS=linux   only this one
#   -DDRAFT=ON        with changes that are not committed, to try something. The names end in -draft
cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED SYSTEMS)
    set(SYSTEMS linux windows)
endif()
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(work "${root}/build/release")

# Stops at the first command that fails
function(run)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${root}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()

if("windows" IN_LIST SYSTEMS AND NOT ACCEPT_MICROSOFT_LICENSE)
    message(FATAL_ERROR "Read the license of Microsoft first, see the top of this file. Or take -DSYSTEMS=linux")
endif()

# ----- The source: what is committed, and nothing else -----

file(STRINGS "${root}/CMakeLists.txt" line REGEX "^project\\(VizPsyche VERSION")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" version "${line}")
execute_process(COMMAND git status --porcelain WORKING_DIRECTORY "${root}" OUTPUT_VARIABLE changes COMMAND_ERROR_IS_FATAL ANY)
if(DRAFT)
    string(APPEND version "-draft")
elseif(changes)
    message(FATAL_ERROR "These files are not committed, so nobody could make this release again:\n${changes}")
endif()
set(name "VizPsyche-${version}")
message(STATUS "Making ${name} for ${SYSTEMS}")

file(REMOVE_RECURSE "${work}")
file(MAKE_DIRECTORY "${work}/source" "${work}/out")
execute_process(COMMAND git -c core.quotepath=off ls-files --recurse-submodules -- . ":!VizEngine/docs"
    WORKING_DIRECTORY "${root}" OUTPUT_FILE "${work}/files.txt" COMMAND_ERROR_IS_FATAL ANY)
if(DRAFT)  # Also new files, but none that are gone
    execute_process(COMMAND git -c core.quotepath=off ls-files --others --exclude-standard
        WORKING_DIRECTORY "${root}" OUTPUT_VARIABLE others COMMAND_ERROR_IS_FATAL ANY)
    file(APPEND "${work}/files.txt" "${others}")
    file(STRINGS "${work}/files.txt" files)
    file(WRITE "${work}/files.txt" "")
    foreach(file ${files})
        if(EXISTS "${root}/${file}")
            file(APPEND "${work}/files.txt" "${file}\n")
        endif()
    endforeach()
endif()
run("${CMAKE_COMMAND}" -E tar cf "${work}/source.tar" "--files-from=${work}/files.txt")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${work}/source.tar" WORKING_DIRECTORY "${work}/source" COMMAND_ERROR_IS_FATAL ANY)

# Only these are not in the repository. The materials and scenes say which ones are needed
set(assets Examples/Street/assets)
file(GLOB_RECURSE texts "${work}/source/${assets}/*.material" "${work}/source/${assets}/*.prefab" "${work}/source/${assets}/*.scene")
foreach(text ${texts})
    file(STRINGS "${text}" lines REGEX "assets/polyhaven/")
    foreach(line ${lines})
        string(REGEX MATCH "polyhaven/[a-z0-9_]+" set "${line}")
        list(APPEND sets "${set}")
    endforeach()
endforeach()
list(REMOVE_DUPLICATES sets)
foreach(set ${sets})
    if(NOT EXISTS "${root}/${assets}/${set}")
        message(FATAL_ERROR "${assets}/${set} is missing. Examples/Street/README.md says where it comes from")
    endif()
    file(COPY "${root}/${assets}/${set}" DESTINATION "${work}/source/${assets}/polyhaven")
endforeach()

# ----- Build, test and pack, each system in its own container -----

if(CMAKE_HOST_UNIX)  # Otherwise, the files would belong to root
    execute_process(COMMAND id -u OUTPUT_VARIABLE user OUTPUT_STRIP_TRAILING_WHITESPACE)
    execute_process(COMMAND id -g OUTPUT_VARIABLE group OUTPUT_STRIP_TRAILING_WHITESPACE)
    set(user_option "--user=${user}:${group}")
endif()

foreach(system ${SYSTEMS})
    set(license)
    if(system STREQUAL "windows")
        set(license --build-arg ACCEPT_MICROSOFT_LICENSE=yes)
    endif()
    run(docker build --tag vizpsyche-release-${system} ${license} "Packaging/${system}")
    file(MAKE_DIRECTORY "${work}/${system}")
    run(docker run --rm ${user_option} --env "NAME=${name}"
        --volume "${work}/source:/source:ro" --volume "${work}/${system}:/work" --volume "${work}/out:/out"
        vizpsyche-release-${system} bash /source/Packaging/${system}/build.sh)
endforeach()

# ----- Computers that are not ours -----

if("linux" IN_LIST SYSTEMS)
    foreach(other debian:12 fedora:43)
        string(REPLACE ":" "-" tag "vizpsyche-check-${other}")
        run(docker build --tag ${tag} --build-arg "SYSTEM=${other}" Packaging/check)
        run(docker run --rm --volume "${work}/source:/source:ro" --volume "${work}/out:/out:ro" --env "NAME=${name}"
            ${tag} bash /source/Packaging/check/check.sh)
    endforeach()
endif()

# ----- The example, and the checksums -----

file(RENAME "${work}/source/Examples/Street" "${work}/Street")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${work}/out/${name}-street.zip" --format=zip Street WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)

file(GLOB downloads RELATIVE "${work}/out" "${work}/out/VizPsyche-*")
set(sums)
foreach(download ${downloads})
    file(SHA256 "${work}/out/${download}" sum)
    file(SIZE "${work}/out/${download}" size)
    math(EXPR size "${size} / 100000")
    string(REGEX REPLACE "(.)$" ".\\1" size "0${size}")
    string(REGEX REPLACE "^0+([1-9])" "\\1" size "${size}")
    message(STATUS "${download}: ${size} MB")
    string(APPEND sums "${sum}  ${download}\n")
endforeach()
file(WRITE "${work}/out/SHA256SUMS" "${sums}")
message(STATUS "Everything is in ${work}/out")

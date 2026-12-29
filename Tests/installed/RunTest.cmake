# Chapter 68: ctest runs this file.
# Chapter 72i: Creating and Opening Projects — also builds a project from each template of the editor.
#   cmake -DBUILD=<build folder of the engine> -DCONFIG= -DGENERATOR= -DCOMPILER= -P RunTest.cmake

set(folder ${BUILD}/installed)
file(REMOVE_RECURSE ${folder})  # A header that is no longer in the package must not stay

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Failed: ${ARGN}")
    endif()
endfunction()

# Moved after the installation: nothing may contain the old path
run(${CMAKE_COMMAND} --install ${BUILD} --config ${CONFIG} --prefix ${folder}/first)
file(RENAME ${folder}/first ${folder}/engine)

run(${CMAKE_COMMAND} -S ${CMAKE_CURRENT_LIST_DIR} -B ${folder}/game -G ${GENERATOR}
    -DCMAKE_PREFIX_PATH=${folder}/engine -DCMAKE_CXX_COMPILER=${COMPILER} -DCMAKE_BUILD_TYPE=${CONFIG})
run(${CMAKE_COMMAND} --build ${folder}/game --config ${CONFIG} --parallel)
run(${CMAKE_CTEST_COMMAND} --test-dir ${folder}/game --build-config ${CONFIG} --output-on-failure)

# As MakeProject() does it: CMake replaces what is between two @ too
set(CODE MyGame)
set(NAME "My Game")
set(templates ${folder}/engine/share/vizpsyche/resources/editor/templates)
foreach(template "Empty" "First Game")
    file(GLOB_RECURSE files RELATIVE "${templates}/${template}" "${templates}/${template}/*")
    foreach(file IN LISTS files)
        string(CONFIGURE "${file}" target @ONLY)
        configure_file("${templates}/${template}/${file}" "${folder}/${template}/${target}" @ONLY)
    endforeach()
    run(${CMAKE_COMMAND} -S "${folder}/${template}" -B "${folder}/${template}/build" -G ${GENERATOR}
        -DCMAKE_PREFIX_PATH=${folder}/engine -DCMAKE_CXX_COMPILER=${COMPILER} -DCMAKE_BUILD_TYPE=${CONFIG})
    run(${CMAKE_COMMAND} --build "${folder}/${template}/build" --config ${CONFIG} --parallel)
endforeach()

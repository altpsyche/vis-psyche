# Chapter 66e: writes a header with a number that changes whenever a header of the engine does.
#   cmake -DFOLDER=<folder of VizEngine> -DOUTPUT=<VizEngineHash.h> -P HashHeaders.cmake

file(GLOB_RECURSE headers "${FOLDER}/src/*.h" "${FOLDER}/include/*.h")
foreach(header IN LISTS headers)
    file(SHA256 "${header}" hash)
    string(APPEND hashes "${hash}")
endforeach()
string(SHA256 hash "${hashes}")
string(SUBSTRING "${hash}" 0 8 hash)

# Leaves the file alone if the number is the same, so that nothing is compiled without a reason
file(CONFIGURE OUTPUT "${OUTPUT}" CONTENT "#pragma once\n#define VP_ENGINE_HASH \"@hash@\"\n" @ONLY)

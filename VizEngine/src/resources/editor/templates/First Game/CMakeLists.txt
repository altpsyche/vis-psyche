cmake_minimum_required(VERSION 3.21)
project(@CODE@ LANGUAGES CXX)

# Say once where the engine is: cmake -S . -B build -DCMAKE_PREFIX_PATH=<folder of the engine>
find_package(VizPsyche 1.0 REQUIRED)

# Add your other .cpp files at the end
vizpsyche_add_game(@CODE@ @CODE@.vizproject src/@CODE@.cpp)

# Packaging/windows/build.sh
# Chapter 73f: Release 0.1 — runs in the container. /source: the repository, /work: for us, /out: the downloads
set -e
export HOME=/tmp/home LC_ALL=C.UTF-8 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
mkdir -p $HOME
wineboot --init > /dev/null 2>&1
wineserver --wait
wineserver --persistent  # Otherwise, each call of the compiler starts Wine again

# The CMake of Linux calls the compiler for Windows
export PATH=/msvc/bin/x64:$PATH
link="/DEBUG /OPT:REF /OPT:ICF"
CC=cl CXX=cl cmake -S /source -B /work/build -G Ninja -DCMAKE_SYSTEM_NAME=Windows -DGIT_SUBMODULE=OFF \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release \
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded \
    "-DCMAKE_SHARED_LINKER_FLAGS=$link" "-DCMAKE_EXE_LINKER_FLAGS=$link"
cmake --build /work/build --parallel 12  # With 34 at once, cl.exe sometimes crashes in Wine

cmake --install /work/build --prefix "/work/$NAME" > /dev/null
cd "/work/$NAME"
sed "s/@NAME@/$NAME/; s/\$/\r/" /source/Packaging/README.txt > README.txt
sed "s/\$/\r/" /source/VizEngine/src/resources/licenses.txt > LICENSES.txt
mkdir -p "/work/debug/$NAME/bin"
rm -f bin/*.pdb
cp /work/build/bin/{Editor,Player,VizEngine}.pdb "/work/debug/$NAME/bin"

# The tests run as on a computer with Visual Studio: with its compiler, its libraries, and a CMake for Windows
runtime=$(echo /msvc/VC/Redist/MSVC/*/x64/*.CRT)
redist=$(echo "Z:${runtime%/x64/*}")
source /msvc/bin/x64/msvcenv.sh
export WINEPATH="$WINEPATH;Z:\\tools\\cmake\\bin" CMAKE_GENERATOR=Ninja
export WINEDLLOVERRIDES="mscoree,mshtml=;msvcp140,vcruntime140,vcruntime140_1=n"
cp "$runtime"/*.dll /work/build/bin
(cd /work/build/bin && wine VizEngineTests.exe)

# The package exports the street
cp -r "/work/$NAME" /tmp/engine
cp "$runtime"/*.dll /tmp/engine/bin
cp -r /source/Examples/Street /tmp/street
settings="$HOME/.wine/drive_c/users/$(whoami)/AppData/Roaming/VizPsyche/Editor"
mkdir -p "$settings"
echo "{ \"Code\": { \"Arguments for CMake\": \"-DMSVC_REDIST_DIR=$redist -DCMAKE_TRY_COMPILE_CONFIGURATION=Release\" } }" > "$settings/Editor.preferences.json"
wine /tmp/engine/bin/Editor.exe --export Release Z:/tmp/street/Street.vizproject --to Z:/tmp/export
ls /tmp/export/*/*.exe /tmp/export/*/msvcp140.dll

cd /work
cmake -E tar cf "/out/$NAME-windows-x64.zip" --format=zip "$NAME"
cd debug
cmake -E tar cf "/out/$NAME-windows-x64-debug.zip" --format=zip "$NAME"

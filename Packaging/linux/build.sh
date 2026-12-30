# Packaging/linux/build.sh
# Chapter 73f: Release 0.1 — runs in the container. /source: the repository, /work: for us, /out: the downloads
set -e
export HOME=/tmp/home LC_ALL=C.UTF-8 XZ_OPT=-T0  # Pack with all cores
mkdir -p $HOME

cmake -S /source -B /work/build -G Ninja -DGIT_SUBMODULE=OFF -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS=-g -DCMAKE_CXX_FLAGS=-g  # With debug information
cmake --build /work/build
ctest --test-dir /work/build --output-on-failure --parallel 4

cmake --install /work/build --prefix "/work/$NAME" > /dev/null
cd "/work/$NAME"
sed "s/@NAME@/$NAME/" /source/Packaging/README.txt > README.txt
cp /source/VizEngine/src/resources/licenses.txt LICENSES.txt

# The debug information goes into files of its own. A debugger looks for them next to the program
for file in bin/Editor bin/Player lib/libVizEngine.so; do
    mkdir -p "/work/debug/$NAME/$(dirname $file)"
    objcopy --only-keep-debug $file "/work/debug/$NAME/$file.debug"
    objcopy --strip-all --add-gnu-debuglink="/work/debug/$NAME/$file.debug" $file
done

tar -C /work --owner=0 --group=0 --sort=name -cJf "/out/$NAME-linux-x64.tar.xz" "$NAME"
tar -C /work/debug --owner=0 --group=0 --sort=name -cJf "/out/$NAME-linux-x64-debug.tar.xz" "$NAME"

#!/bin/bash
# Builds the browser version into a single HTML file. Needs emscripten (emcc) in the PATH.
# usage: apps/campablo/web/build.sh [output.html]
set -e
output="$(realpath -m "${1:-cursed-lake.html}")"
cd "$(dirname "$0")/../../.."

emcc -std=c++17 -O3 -DNDEBUG \
    -Icomponents -Iapps/freeablo -Iextern/filesystem \
    apps/campablo/core/{defs,game,jobs,map}.cpp \
    apps/campablo/client/{art,canvas,client,platform_web,sound,world}.cpp \
    apps/freeablo/falevelgen/mst.cpp apps/freeablo/faworld/findpath.cpp \
    components/random/random.cpp components/serial/loader.cpp \
    components/misc/{direction,fixedpoint,int128,simplevec2}.cpp \
    --shell-file apps/campablo/web/shell.html \
    -s SINGLE_FILE=1 -s MINIFY_HTML=0 -s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=67108864 -s ENVIRONMENT=web -s FILESYSTEM=0 \
    -s EXPORTED_FUNCTIONS=_malloc,_free -s EXPORTED_RUNTIME_METHODS=HEAPF32,HEAPU8,UTF8ToString,stringToUTF8,lengthBytesUTF8 \
    -o "$output"
echo "$output"

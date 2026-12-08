#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
deps=${PHONEBANK_BUILD_CACHE:-"$PWD/build-web"}
out=${PHONEBANK_WEB_OUTPUT:-"$PWD/dist"}
mkdir -p "$deps" "$out"
if [[ ! -d "$deps/raylib" ]]; then
  git clone --depth 1 --branch 5.5 https://github.com/raysan5/raylib "$deps/raylib"
fi
[[ $(git -C "$deps/raylib" rev-parse HEAD) == c1ab645ca298a2801097931d1079b10ff7eb9df8 ]]
if [[ ! -f "$deps/sqlite.zip" ]]; then
  curl -fsSL https://www.sqlite.org/2025/sqlite-amalgamation-3500400.zip -o "$deps/sqlite.zip"
fi
echo "1d3049dd0f830a025a53105fc79fd2ab9431aea99e137809d064d8ee8356b032  $deps/sqlite.zip" | sha256sum -c
unzip -qo "$deps/sqlite.zip" -d "$deps"
sqlite="$deps/sqlite-amalgamation-3500400"
emcmake cmake -S "$deps/raylib" -B "$deps/raybuild" -DPLATFORM=Web -DBUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build "$deps/raybuild" --parallel 4
emcc -O2 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -c "$sqlite/sqlite3.c" -o "$deps/sqlite.o"
em++ -O2 -fexceptions -std=c++17 -I. -I"$sqlite" -I"$deps/raylib/src" \
  web/main.cpp Database.cpp Renderer.cpp Smartphone3D.cpp BankUI.cpp HackerUI.cpp CameraController.cpp UIComponents.cpp \
  "$deps/sqlite.o" "$deps/raybuild/raylib/libraylib.a" -sUSE_GLFW=3 -sASYNCIFY -sASYNCIFY_STACK_SIZE=131072 \
  -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=2097152 -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,addRunDependency,removeRunDependency \
  -lidbfs.js --preload-file schema.sql@/schema.sql --preload-file web/seed.db@/seed.db -o "$out/phonebank.js"
cp web/index.html "$out/index.html"

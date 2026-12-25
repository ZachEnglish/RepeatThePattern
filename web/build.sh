#!/bin/sh
# Builds the page into web/dist. Needs Emscripten (em++) on the PATH.
set -eu
cd "$(dirname "$0")"
rm -rf dist
mkdir dist
em++ -std=c++17 -Os -Wall -Wextra -fno-exceptions -fno-rtti \
  bridge.cpp ../firmware/components/core/*.cpp ../firmware/components/core/games/*.cpp \
  -sMODULARIZE -sEXPORT_NAME=createGames -sENVIRONMENT=web,node -sSINGLE_FILE -sALLOW_MEMORY_GROWTH \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString,ccall \
  -o dist/games.js
cp -r index.html style.css app.js guide.js fonts dist/

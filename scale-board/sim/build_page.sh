#!/bin/bash
# The simulator for the browser: page/sim.js, beside page/index.html. Needs
# Emscripten's em++. Only this repository's code goes into it.
set -euo pipefail
cd "$(dirname "$0")/../.."
em++ -std=c++17 -O2 -include cstdlib -Iconsole/core/include \
    -Iios/GinaKit/Sources/CBrew/include \
    scale-board/sim/web.cpp ios/GinaKit/Sources/CBrew/cbrew.cpp console/core/src/*.cpp \
    -sMODULARIZE -sEXPORT_NAME=GrammaSim -sSINGLE_FILE -sENVIRONMENT=web,node \
    -sALLOW_MEMORY_GROWTH -o scale-board/sim/page/sim.js

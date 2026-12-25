#!/bin/bash
# The simulator for the browser: page/sim.js, beside page/index.html. Needs
# Emscripten's em++, and bullet-ble's textkit for the KitchenPi's screen:
#
#   GINA_BULLET_DIR=<path to bullet-ble> scale-board/sim/build_page.sh
#
# sim.js has textkit compiled into it, and bullet-ble is private: don't commit it.
set -euo pipefail
cd "$(dirname "$0")/../.."
text=${GINA_BULLET_DIR:-../bullet-ble}/text
em++ -std=c++17 -O2 -include cstdlib -Iconsole/core/include -Iconsole/kitchen/include \
    -Iconsole/app -I"$text/include" -Iios/GinaKit/Sources/CBrew/include \
    scale-board/sim/web.cpp ios/GinaKit/Sources/CBrew/cbrew.cpp console/core/src/*.cpp \
    console/kitchen/src/*.cpp console/app/{screen,catchgame,huge,fireworks,newyear,saver}.cpp \
    "$text"/src/{row,panel,figures}.cpp \
    -sMODULARIZE -sEXPORT_NAME=GrammaSim -sSINGLE_FILE -sENVIRONMENT=web,node \
    -sALLOW_MEMORY_GROWTH -sEXPORTED_RUNTIME_METHODS=UTF8ToString -o scale-board/sim/page/sim.js

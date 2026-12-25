#!/bin/bash
# Prints the simulation's tables (experiments.cpp). A second or so.
set -euo pipefail
cd "$(dirname "$0")/../.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
g++ -std=c++17 -O2 -Wall -Wextra -include cstdlib -Iconsole/core/include \
    -Iios/GinaKit/Sources/CBrew/include scale-board/sim/experiments.cpp \
    ios/GinaKit/Sources/CBrew/cbrew.cpp console/core/src/*.cpp -o "$bin"
"$bin"

#!/bin/bash
# Prints the simulation's tables: experiments.cpp in a second or so, then
# confidence.cpp, a thousand Grammas, in well under a minute.
set -euo pipefail
cd "$(dirname "$0")/../.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
for name in experiments confidence; do
    g++ -std=c++17 -O2 -Wall -Wextra -include cstdlib -pthread -Iconsole/core/include \
        -Iios/GinaKit/Sources/CBrew/include "scale-board/sim/$name.cpp" \
        ios/GinaKit/Sources/CBrew/cbrew.cpp console/core/src/*.cpp -o "$dir/$name" &
done
wait
"$dir/experiments"
"$dir/confidence"

#!/bin/bash
# Tests the prototype's program without the parts (Linux, about a minute).
# With ZEPHYR_BASE set and west on the path, it also runs the whole program
# against a pretend amplifier, with record.py listening.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
core=$here/../../../console/core
out=$(mktemp -d)
g++ -std=c++17 -O2 -Wall -Wextra -I"$core/include" "$here/test_weighing.cpp" "$core"/src/scales.cpp \
    "$core"/src/decode.cpp -o "$out/weighing"
"$out/weighing"
if [ -n "${ZEPHYR_BASE:-}" ]; then
    (cd "$ZEPHYR_BASE" && west build -b native_sim/native/64 "$here/.." -d "$out/sim" > "$out/build.txt" 2>&1) ||
        { tail -30 "$out/build.txt"; exit 1; }
    python3 "$here/test_together.py" "$out/sim/zephyr/zephyr.exe"
fi

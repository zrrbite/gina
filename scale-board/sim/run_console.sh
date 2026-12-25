#!/bin/bash
# The real gina-console against a pretend Gramma, in real time (Linux).
#
#   GINA_BUILD=<build dir> scale-board/sim/run_console.sh <out dir> <seconds> [pretend_gramma's options]
#
# Leaves in <out dir>: the last screen, the console's own log and trace, and
# what the scale saw. Its settings and files go there too, not in your home.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
console=${GINA_BUILD:-$here/../../build}/console/gina-console
mkdir -p "$1"
out=$(cd "$1" && pwd)
secs=$2
shift 2
g++ -std=c++17 -O2 -Wall -Wextra "$here/pretend_gramma.cpp" -o "$out/pretend_gramma"
gcc -O2 -Wall -shared -fPIC "$here/bluetooth_shim.c" -o "$out/shim.so" -ldl
"$out/pretend_gramma" "$out/sock" --for "$((secs + 1))" "$@" > "$out/scale.txt" &
sleep 0.3
HOME=$out GRAMMA_SOCKET=$out/sock LD_PRELOAD=$out/shim.so "$console" \
    --address C0:00:00:00:00:01 --settings "$out/settings" --live-file "$out/live" \
    --log "$out/log.csv" --trace "$out/trace" --exit-after "$secs" --press 1=enter \
    --chime-command true --music-command true --weather-command true > "$out/screen.txt"
wait
cat "$out/screen.txt"
grep -v ' on ' "$out/scale.txt"

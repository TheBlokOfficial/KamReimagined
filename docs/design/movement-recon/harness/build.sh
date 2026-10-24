#!/bin/sh
# Builds the harness against the Release static libs of one checkout or worktree.
#   KR_ROOT  source tree whose headers are used (default: the main checkout)
#   KR_BUILD build dir holding the libs (default: $KR_ROOT/build/linux-rel)
#   KR_OUT   output binary (default: next to this script)
# Libs: cmake --build $KR_BUILD --target kr_sim kr_data kr_core -j 4
set -e
R=${KR_ROOT:-/home/user/KamReimagined}
B=${KR_BUILD:-$R/build/linux-rel}
H=$(dirname "$0")
OUT=${KR_OUT:-$H/harness}
g++ -std=c++20 -O2 -Wall -I$R/src/core/include -I$R/src/data/include -I$R/src/sim/include "$H/harness.cpp" -o "$OUT" \
    $B/src/sim/libkr_sim.a $B/src/data/libkr_data.a $B/src/core/libkr_core.a $B/libkr_yyjson.a $B/libkr_zlib.a

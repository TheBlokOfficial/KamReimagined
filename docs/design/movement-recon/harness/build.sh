#!/bin/sh
# Builds the harness against the Release static libs (build/linux-rel; rebuild them with
# cmake --build /home/user/KamReimagined/build/linux-rel --target kr_sim kr_data kr_core -j 4).
set -e
R=/home/user/KamReimagined
B=${KR_BUILD:-$R/build/linux-rel}
H=$(dirname "$0")
g++ -std=c++20 -O2 -Wall -I$R/src/core/include -I$R/src/data/include -I$R/src/sim/include "$H/harness.cpp" -o "$H/harness" \
    $B/src/sim/libkr_sim.a $B/src/data/libkr_data.a $B/src/core/libkr_core.a $B/libkr_yyjson.a $B/libkr_zlib.a

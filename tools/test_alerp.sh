#!/bin/sh
# test_alerp.sh [RadeonGL checkout] -- runs tools/test_alerp.c: shaders/alerp.vp
# in RadeonGL's R200 simulator against GLQuake's 68k model interpolation.
Q=$(cd "$(dirname "$0")/.." && pwd)
R=${1:-$Q/../RadeonGL-060}
cd "$R" || exit 2
gmake build/host/test_pvs >/dev/null || exit 2
OBJS="build/host/r200sim.o $(ls build/host/core_*.o) build/host/r2cs.o build/host/r2emit.o build/host/r2ring.o build/host/r2check.o build/host/r2cp.o build/host/r2ucode.o"
cc -O2 -std=c99 -Wall -Wextra -ffp-contract=off -Itest/host/shim -Isrc/r200 -Itest/host \
   "$Q/tools/test_alerp.c" $OBJS -lm -o "${TMPDIR:-/tmp}/test_alerp" || exit 2
"${TMPDIR:-/tmp}/test_alerp"

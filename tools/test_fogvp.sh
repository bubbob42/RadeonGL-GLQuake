#!/bin/sh
# test_fogvp.sh [RadeonGL checkout] -- runs tools/test_fogvp.c: the fog variants
# (shaders/alerpf.vp, uwarpf.vp, turbf.vp) in RadeonGL's R200 simulator
# against their plain programs.
Q=$(cd "$(dirname "$0")/.." && pwd)
R=${1:-$Q/../RadeonGL-060}
cd "$R" || exit 2
gmake build/host/test_pvs >/dev/null || exit 2
OBJS="build/host/r200sim.o $(ls build/host/core_*.o) build/host/r2cs.o build/host/r2emit.o build/host/r2ring.o build/host/r2check.o build/host/r2cp.o build/host/r2ucode.o"
cc -O2 -std=c99 -Wall -Wextra -ffp-contract=off -Itest/host/shim -Isrc/r200 -Itest/host \
   "$Q/tools/test_fogvp.c" $OBJS -lm -o "${TMPDIR:-/tmp}/test_fogvp" || exit 2
"${TMPDIR:-/tmp}/test_fogvp" || exit 1
# the files GLQuake reads (shaders/<name>.rvp, shipped as fogvp/) hold the
# same bytes as the arrays tested above
python3 - "$Q" <<'PY' || exit 1
import re, sys
q = sys.argv[1]
for n in ('uwarpf', 'turbf', 'alerpf'):
    h = open('%s/shaders/%s_rvp.h' % (q, n), encoding='latin-1').read()
    a = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{1,2})', h[h.index('{') + 1:h.rindex('}')]))
    f = open('%s/shaders/%s.rvp' % (q, n), 'rb').read()
    print('%s.rvp %s (%d bytes)' % (n, 'matches its array' if a == f else 'DIFFERS from its array', len(f)))
    if a != f:
        sys.exit(1)
PY

#!/bin/sh
# Builds SC3Access.dll into out/SC3Access with the recomp kit's GCC (mingw-w64; which one: tools/recomp.sh). Only
# KERNEL32, ole32 (our sounds) and the UCRT are left as dependencies (libstdc++, libgcc and winpthread are linked in).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$ROOT/tools/recomp.sh"
export PATH="$KIT/ucrt64/bin:$PATH"
OUT=$ROOT/out/SC3Access
mkdir -p "$OUT/plugin"
[ -f "$RECOMP/source/bozo/port/sc3_plugin.h" ] || { echo "the recomp in $RECOMP has no plugins: 0.7.0 or newer is needed" >&2; exit 1; }
g++ -std=c++17 -O2 $WARNINGS -s -shared -static-libgcc -static-libstdc++ -isystem "$RECOMP/source/bozo/port" \
    -o "$OUT/SC3Access.dll" "$ROOT"/dll/src/*.cpp \
    -Wl,-Bstatic,--whole-archive -lwinpthread -Wl,--no-whole-archive,-Bdynamic -lole32
# The Prism that we ship, beside it: what is started from out/ speaks with it (the tests don't speak).
[ ! -f "$ROOT/work/prism-build/prism.dll" ] || cp "$ROOT/work/prism-build/prism.dll" "$OUT/"
# What the game itself loads, from its plugins folder: it finds SC3Access.dll and passes the call on.
gcc -std=c11 -O2 $WARNINGS -s -shared -static-libgcc -isystem "$RECOMP/source/bozo/port" -o "$OUT/plugin/sc3_access.dll" "$ROOT/loader/sc3_access.c"
echo "built $OUT/SC3Access.dll and plugin/sc3_access.dll"

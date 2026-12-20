#!/bin/sh
# Builds "Play SC3 Access.exe" into out/ with the recomp kit's GCC (mingw-w64; which one: tools/recomp.sh).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$ROOT/tools/recomp.sh"
export PATH="$KIT/ucrt64/bin:$PATH"
mkdir -p "$ROOT/out"
windres -I "$ROOT/bootstrap/src" "$ROOT/bootstrap/src/app.rc" -O coff -o "$ROOT/out/app.res.o"
g++ -std=c++17 -O2 $WARNINGS -s -municode -mwindows -static -o "$ROOT/out/Play SC3 Access.exe" \
    "$ROOT"/bootstrap/src/*.cpp "$ROOT/dll/src/speech.cpp" "$ROOT/dll/src/log.cpp" "$ROOT/dll/src/utf.cpp" "$ROOT/dll/src/settings.cpp" \
    "$ROOT/out/app.res.o" -I"$ROOT/dll/src" -lcomctl32 -lgdi32 -lwinhttp -lbcrypt -lcomdlg32 -lshell32 -lole32 -luuid
rm "$ROOT/out/app.res.o"
echo "built $ROOT/out/Play SC3 Access.exe"

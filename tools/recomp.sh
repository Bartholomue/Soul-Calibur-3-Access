# Where the recomp is that everything here is built and tested with: an unpacked release of it in work/recomp, or another with
# RECOMP=<folder> or KIT=<folder>/kit. The other scripts source this, after setting ROOT.
RECOMP=${RECOMP:-$ROOT/work/recomp}
KIT=${KIT:-$RECOMP/kit}
# What its compiler is to warn of in our programs (they build without any).
WARNINGS="-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wlogical-op -Wduplicated-cond -Wnull-dereference"
if [ ! -d "$KIT/ucrt64/bin" ]; then
    echo "no recomp in $RECOMP: unpack a release of SoulCaliburIII_Recomp there, or set RECOMP to the folder of one" >&2
    exit 1
fi

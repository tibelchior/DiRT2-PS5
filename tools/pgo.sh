#!/bin/bash
# Profile-guided optimisation, after ./build.sh has run once.
#
#   tools/pgo.sh record               build a title that records which code runs: dist/pgo-record/
#   tools/pgo.sh use dirt2.profraw    rebuild dist/ using that recording from the console
#
# A recording fits only the sources it was made from: record again after changing them.
# Environment: BUILD_VOLUME, TREE, OUT as in build.sh and tools/container/common.sh.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
source "$HERE/tools/pins.env"
VOLUME=${BUILD_VOLUME:-dirt2ps5-build-data} TREE=${TREE:-/build/tree} OUT=${OUT:-/build/game}
STEP=${1:-}
run() {  # PGO dist-folder
    docker run --rm -v "$VOLUME":/build -v "$HERE":/work -e VOL=/build -e TREE="$TREE" -e OUT="$OUT-pgo-$1" \
        -e PGO="$1" -e PGO_PROFILE=/work/cache/dirt2.profdata -e DIST="$2" dirt2ps5-build \
        bash -c 'bash /work/tools/container/sources.sh && bash /work/tools/container/title.sh'
}
mkdir -p "$HERE/cache"
case $STEP in
    record) run record /work/dist/pgo-record ;;
    use)
        [ -f "${2:-}" ] || { echo "usage: tools/pgo.sh use path/to/dirt2.profraw" >&2; exit 2; }
        cp "$2" "$HERE/cache/dirt2.profraw"
        docker run --rm -v "$HERE":/work dirt2ps5-build \
            llvm-profdata merge -o /work/cache/dirt2.profdata /work/cache/dirt2.profraw
        run use /work/dist ;;
    *) echo "usage: tools/pgo.sh record | use <dirt2.profraw>" >&2; exit 2 ;;
esac

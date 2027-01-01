#!/usr/bin/env bash
# Use a host build produced by GFX=1 tools/gmltest/build.sh.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
build=${1:?expected a graphics harness build directory}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
objects=()
for obj in "$build"/*.o; do
    if [[ ${obj##*/} != main.o ]]; then objects+=("$obj"); fi
done
gcc -I"$here/../../engine/include" "$here/test_capture.c" "${objects[@]}" -lm -o "$tmp/check"
"$tmp/check" "$tmp/frame.ppm"

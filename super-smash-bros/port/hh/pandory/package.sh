#!/bin/sh
# Stages and zips the device package (run build.sh first):  sh package.sh [output folder, default port/build/dist]
set -e
HERE=$(cd "$(dirname "$0")" && pwd); PORT=$(cd "$HERE/../.." && pwd); PDX=${PDX:-/opt/pandorydx}
BIN=${BIN:-$PORT/build/pandory/ssb64}; OUT=${1:-$PORT/build/dist}
[ -f "$BIN" ] || { echo "build first: sh $HERE/build.sh" >&2; exit 1; }
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
S=$(mktemp -d); trap 'rm -rf "$S"' EXIT
G="$S/ssb64/pandory/ssb64"; mkdir -p "$G" "$S/ssb64/roms_pandory/scripts"
cp "$BIN" "$G/SmashBros"; "$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-strip" "$G/SmashBros"
cp "$HERE/dist/README.txt" "$HERE/dist/LICENSE.txt" "$G/"; cp -r "$HERE/dist/licenses" "$G/"
cp "$HERE/dist/ssb64.sh" "$S/ssb64/roms_pandory/scripts/"
find "$S" -type f -exec chmod 644 {} +; chmod 755 "$G/SmashBros" "$S/ssb64/roms_pandory/scripts/ssb64.sh"
rm -f "$OUT/ssb64.zip"; (cd "$S" && zip -r -X -q "$OUT/ssb64.zip" ssb64)
echo "wrote $OUT/ssb64.zip"

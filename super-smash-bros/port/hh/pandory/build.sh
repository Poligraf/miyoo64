#!/bin/sh
# Builds Super Smash Bros. for the Pandory DX. No ROM is needed.
#   sh build.sh          build/pandory/ssb64 (with symbols)
#   sh build.sh clean    from nothing
# PDX: Poligraf/pandorydx-toolchain (default /opt/pandorydx). SDL2_INC: a folder holding SDL2/SDL.h of SDL 2.0.7.
set -e
PORT=$(cd "$(dirname "$0")/../.." && pwd); PDX=${PDX:-/opt/pandorydx}; SDL2_INC=${SDL2_INC:-$PDX/ports/.cache/inc207}
[ -x "$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-gcc" ] || { echo "no toolchain in $PDX (set PDX)"; exit 1; }
[ -f "$SDL2_INC/SDL2/SDL.h" ] || { echo "no SDL2/SDL.h of SDL 2.0.7 in $SDL2_INC (set SDL2_INC)"; exit 1; }
CC_=; command -v ccache >/dev/null && CC_=ccache
cd "$PORT"
[ "$1" = clean ] && rm -rf build/pandory
mkdir -p build
make PLAT=pandory PDX_ROOT="$PDX" SDL2_INC="$SDL2_INC" CCACHE=$CC_ -j"${JOBS:-$(nproc)}" $MAKE_ARGS > build/pandory.log 2>&1 || {
    grep -E "(error|Error|undefined reference)[: ]" build/pandory.log | cut -c1-300 | head -20; echo "FAILED: see $PORT/build/pandory.log"; exit 1; }
ls -l build/pandory/ssb64

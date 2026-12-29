#!/bin/sh
# The picture on every screen size: a test picture goes through the port's screen code (pandory_panel.c); in whole-number mode
# each game pixel must be an exact n x n block, centred, black around. Twice: with the PC's SDL2 on OpenGL ES 2, as the cabinet
# draws; and with the cabinet's own SDL 2.0.7 under qemu, which has only its software renderer there (that one steps by thirds
# inexactly, so 3x is checked by the first way alone).
#   sh scaling_test.sh          exits with 1 if a size fails
#   MUTANT=1 sh scaling_test.sh the picture one pixel off its place: must fail
. "$(dirname "$0")/qemu.sh"
CC="$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-gcc"
cd "$PORT/hh/pandory/tests" || exit 1
SRC=../pandory_panel.c
[ -n "$MUTANT" ] && { SRC="$T/mutant_panel.c"; sed 's|sDst.x = (w - sDst.w) / 2;|sDst.x = (w - sDst.w) / 2 + 1;|' ../pandory_panel.c > "$SRC"; cmp -s "$SRC" ../pandory_panel.c && { echo "no mutant made"; exit 1; }; }
I="-std=gnu11 -DPANDORY=1 -DMIYOO=1 -DHANDHELD=1 -I.. -I../.. -I../../../kit/platform -I../../gfx"
gcc -O1 $I panel_test.c "$SRC" -o "$T/panel_pc" -lSDL2 -lpthread || exit 1
"$CC" -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -O2 $I \
    -I"${SDL2_INC:-$PDX/ports/.cache/inc207}" panel_test.c "$SRC" -o "$T/panel_test" \
    "$PDX/libraries_from_pandoradx/libSDL2-2.0.so.0" -Wl,-rpath-link,"$PDX/libraries_from_pandoradx" -Wl,--allow-shlib-undefined -lpthread || exit 1
one() { # pc|box size scale expected
    f="$T/shot-$1-$2-$3.ppm"; rm -f "$f"
    export SSB64_WINDOW=$2 SSB64_SCALE=$3 SSB64_SHOT="$f"
    if [ $1 = pc ]; then out=$(SDL_VIDEODRIVER=offscreen SDL_RENDER_DRIVER=opengles2 timeout 30 "$T/panel_pc" picture 2>&1)
    else out=$(box 40 "$T/panel_test" picture 2>&1); fi
    line=$(echo "$out" | sed -n 's/^display: //p')
    [ $1 = pc ] && ! echo "$out" | grep -q "Renderer: opengles2" && { echo "FAIL $2: no OpenGL ES 2 on this PC: $out"; return 1; }
    echo "$1 $(python3 -I "$PORT/hh/pandory/tests/check_shot.py" "$f" "$2" "$line" "$4")" | tee "$f.txt" | grep -q " ok "
}
rm -f "$T"/shot-*.txt
P=""; for a in "640x480 auto 2:640x480" "1280x720 auto 3:960x720" "1024x600 auto 2:640x480" "384x224 auto fit:298x224" "336x240 auto 1:320x240" \
    "1024x600 fit fit:800x600" "1280x720 stretch stretch:1280x720" "640x480 integer 2:640x480"; do
    set -- $a; one pc "$1" "$2" "$3" & P="$P $!"
    [ "$1 $2" = "1280x720 auto" ] || { one box "$1" "$2" "$3" & P="$P $!"; }
done
R=0; for p in $P; do wait "$p" || R=1; done
cat "$T"/shot-*.txt; [ $R = 0 ] && echo "scaling ok" || echo "scaling FAILED"; exit $R

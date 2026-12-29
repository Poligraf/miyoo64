#!/bin/sh
# The triangle queue (gfx_soft.c, "tq") against the drawing before it, by picture:  sh queue_test.sh <exe before> <folder with romdata.bin>
# On the probe build (make PLAT=pandory PROBE=1), whose helpers can be made to dawdle, so that code that does not wait for the
# queue shows. Then two builds with one wait taken out, which must fail.
. "$(dirname "$0")/qemu.sh"
A=$1; D=$2; cd "$PORT" || exit 1; export PDX
CC="$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-gcc"; B=build/pandory-probe; R=0
P="python3 -I hh/pandory/tests/pictures_test.py $A"
mutant() { # name sed-expression stages
    M="$T/queue-$1"; mkdir -p "$M"; sed "$2" hh/gfx/gfx_soft.c > "$M/gfx_soft.c"
    [ "$(diff "$M/gfx_soft.c" hh/gfx/gfx_soft.c | grep -c '^<')" = 1 ] || { echo "FAIL mutant $1: not one line changed"; return 1; }
    C=$(make -n -W hh/gfx/gfx_soft.c PLAT=pandory PROBE=1 PDX_ROOT="$PDX" 2>/dev/null | grep -- "-c hh/gfx/gfx_soft.c" | head -1 | sed "s|-MMD -MP -c hh/gfx/gfx_soft.c -o .*|-Ihh/gfx -c $M/gfx_soft.c -o $M/gfx_soft.o|")
    eval "$C" 2> "$M/cc.txt" || { echo "FAIL mutant $1: does not build"; return 1; }
    L=$(make -pn PLAT=pandory 2>/dev/null | sed -n 's/^LDFLAGS := //p')
    $CC -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard $L -o "$M/ssb64" $(find $B -name '*.o' ! -name gfx_soft.o | sort) "$M/gfx_soft.o" "$PDX/libraries_from_pandoradx/libSDL2-2.0.so.0" \
        -Wl,-rpath-link,"$PDX/libraries_from_pandoradx" -Wl,--allow-shlib-undefined -lpthread -lrt -lm || return 1
    $P "$M/ssb64" "$D" 600 $3 SSB64_TQDELAY=3 > "$M/out.txt" 2>&1 && { echo "FAIL mutant $1: not noticed"; return 1; }
    echo "mutant $1: caught ($(grep -c '^FAIL' "$M/out.txt") scenes differ)"
}
$P $B/ssb64 "$D" 600 0,2,6,8,opening,menus,onep SSB64_TQDELAY=3 & P1=$!
mutant sprites '/^    const Vtx2D \*q = (const Vtx2D \*)buf_vbo;$/{n;s/tq_flush();//}' 2,6 & P2=$!
mutant plain_rows 's/^    tq_flush(); \/\* these rows are drawn here and now \*\//    /' 2,6,opening,onep & P3=$!
for p in $P1 $P2 $P3; do wait $p || R=1; done
[ $R = 0 ] && echo "queue ok" || echo "queue FAILED"; exit $R

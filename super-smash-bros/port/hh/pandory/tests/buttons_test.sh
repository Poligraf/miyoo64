#!/bin/sh
# buttons_test.py on the real build, then on three broken ones, which must fail. Needs: make PLAT=pandory cabinet-test
# With DATA=<folder with romdata.bin> (made by the game's first start from your ROM): also fight_test.py, the real game, on the
# probe build (make PLAT=pandory PROBE=1) and on two broken ones.
. "$(dirname "$0")/qemu.sh"
export PDX; cd "$PORT" || exit 1
CC="$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-gcc"; B=build/pandory
A="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -fno-PIC"
mutant() { # name sed-expression [game]
    M="$T/mutant-$1"; mkdir -p "$M"
    sed "$2" hh/pandory/pandory_input.c > "$M/pandory_input.c"
    cmp -s "$M/pandory_input.c" hh/pandory/pandory_input.c && { echo "FAIL mutant $1: nothing was changed"; return 1; }
    $CC $A -O2 -std=gnu11 -fsigned-char -DPANDORY=1 -DMIYOO=1 -DHANDHELD=1 -DTARGET_HANDHELD=1 -DTARGET_MIYOO=1 -DPORT=1 -DHANDHELD_PORT=1 -Ihh/pandory -Ihh -Ikit/platform -Ihh/gfx \
        -Ihh/include -I"${SDL2_INC:-$PDX/ports/.cache/inc207}" -c "$M/pandory_input.c" -o "$M/pandory_input.o" || return 1
    L=$(make -pn PLAT=pandory 2>/dev/null | sed -n 's/^LDFLAGS := //p' | sed 's/\$(BUILD)/build\/pandory/g')
    if [ -n "$3" ]; then
        $CC $A $L -o "$M/ssb64" $(find $B-probe -name '*.o' ! -name pandory_input.o ! -name 'cabinet_*' | sort) "$M/pandory_input.o" \
            "$PDX/libraries_from_pandoradx/libSDL2-2.0.so.0" -Wl,-rpath-link,"$PDX/libraries_from_pandoradx" -Wl,--allow-shlib-undefined -lpthread -lrt -lm || return 1
        python3 -I hh/pandory/tests/fight_test.py "$M/ssb64" "$DATA" > "$M/out.txt" 2>&1
        n=$(grep -c "^FAIL" "$M/out.txt"); [ "$n" -gt 0 ] && [ "$n" -lt 12 ] && echo "mutant $1 in the fight: caught ($n checks fail)" || { echo "FAIL mutant $1 in the fight: $n checks fail"; return 1; }
        return 0
    fi
    $CC $A $L -o "$M/cabinet_test" $(find $B/decomp $B/hh $B/kit -name '*.o' ! -path '*/hh/main.o' ! -name pandory_input.o | sort) "$M/pandory_input.o" $B/cabinet_test.o $B/cabinet_stamp.o \
        "$PDX/libraries_from_pandoradx/libSDL2-2.0.so.0" -Wl,-rpath-link,"$PDX/libraries_from_pandoradx" -Wl,--allow-shlib-undefined -lpthread -lrt -lm || return 1
    python3 -I hh/pandory/tests/buttons_test.py "$M/cabinet_test" > "$M/out.txt" 2>&1
    n=$(grep -c "^FAIL" "$M/out.txt"); [ "$n" -gt 0 ] && echo "mutant $1: caught ($n checks fail)" || { echo "FAIL mutant $1: not noticed"; return 1; }
}
R=0
python3 -I hh/pandory/tests/buttons_test.py $B/cabinet_test || R=1
mutant swapped 's/SDL_SCANCODE_B, 0, P_2/SDL_SCANCODE_B, 0, P_4/' & P1=$!
mutant unmapped 's/{ SDL_SCANCODE_O, 1, P_5 }, //' & P2=$!
mutant noquit 's/sStartFor\[p\] >= QUIT_HOLD/0/' & P3=$!
for p in $P1 $P2 $P3; do wait $p || R=1; done
if [ -n "$DATA" ]; then
    python3 -I hh/pandory/tests/fight_test.py $B-probe/ssb64 "$DATA" & P1=$!
    mutant swapped 's/SDL_SCANCODE_B, 0, P_2/SDL_SCANCODE_B, 0, P_4/' game & P2=$!
    mutant unmapped 's/{ SDL_SCANCODE_O, 1, P_5 }, //' game & P3=$!
    for p in $P1 $P2 $P3; do wait $p || R=1; done
fi
[ $R = 0 ] && echo "buttons_test ok" || echo "buttons_test FAILED"; exit $R

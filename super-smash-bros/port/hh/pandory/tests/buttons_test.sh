#!/bin/sh
# buttons_test.py on the real build, then on three broken ones, which must fail. Needs: make PLAT=pandory cabinet-test
. "$(dirname "$0")/qemu.sh"
export PDX; cd "$PORT" || exit 1
CC="$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-gcc"; B=build/pandory
A="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -fno-PIC"
mutant() { # name sed-expression
    M="$T/mutant-$1"; mkdir -p "$M"
    sed "$2" hh/pandory/pandory_input.c > "$M/pandory_input.c"
    cmp -s "$M/pandory_input.c" hh/pandory/pandory_input.c && { echo "FAIL mutant $1: nothing was changed"; return 1; }
    $CC $A -O2 -std=gnu11 -fsigned-char -DPANDORY=1 -DMIYOO=1 -DHANDHELD=1 -DTARGET_HANDHELD=1 -DTARGET_MIYOO=1 -DPORT=1 -DHANDHELD_PORT=1 -Ihh/pandory -Ihh -Ikit/platform -Ihh/gfx \
        -Ihh/include -I"${SDL2_INC:-$PDX/ports/.cache/inc207}" -c "$M/pandory_input.c" -o "$M/pandory_input.o" || return 1
    L=$(make -pn PLAT=pandory 2>/dev/null | sed -n 's/^LDFLAGS := //p' | sed 's/\$(BUILD)/build\/pandory/g')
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
[ $R = 0 ] && echo "buttons_test ok" || echo "buttons_test FAILED"; exit $R

#!/bin/sh
# vblank_test.c on this PC, for the cabinet under qemu, and a broken one (a tick that misses its refresh skips one), which must fail
. "$(dirname "$0")/qemu.sh"
cd "$PORT/hh/pandory/tests" || exit 1
CC="$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf-gcc"; R=0
gcc -D_GNU_SOURCE -std=gnu11 -O1 -I.. vblank_test.c -o "$T/vblank_pc" -lm && "$CC" -D_GNU_SOURCE -std=gnu11 -O2 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -I.. vblank_test.c -o "$T/vblank_box" -lm || exit 1
mkdir -p "$T/vm/tests"; sed 's/^    tick++;$/    tick = now + 1;/' ../pandory_vblank.c > "$T/vm/pandory_vblank.c"; cp ../pandory.h "$T/vm/"; cp vblank_test.c "$T/vm/tests/"
cmp -s ../pandory_vblank.c "$T/vm/pandory_vblank.c" && { echo "no mutant made"; exit 1; }
gcc -D_GNU_SOURCE -std=gnu11 -O1 -I"$T/vm" "$T/vm/tests/vblank_test.c" -o "$T/vblank_mutant" -lm || exit 1
timeout 30 "$T/vblank_pc" > "$T/v1" 2>&1 & A=$!; box 30 "$T/vblank_box" > "$T/v2" 2>&1 & B=$!; timeout 30 "$T/vblank_mutant" > "$T/v3" 2>&1 & C=$!
wait $A || R=1; wait $B || R=1; wait $C && { echo "FAIL: the mutant was not noticed"; R=1; }
sed 's/^/pc:  /' "$T/v1"; sed 's/^/box: /' "$T/v2"; echo "mutant: $(grep -c FAIL "$T/v3") checks fail"
exit $R

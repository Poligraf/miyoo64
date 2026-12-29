#!/bin/sh
# The screen thread on the PC's SDL2 under ThreadSanitizer, then 50 starts and stops. (The game itself is 32-bit only, which
# ThreadSanitizer does not do; its other threads are compared by picture: see README.md.)
. "$(dirname "$0")/qemu.sh"
cd "$PORT/hh/pandory/tests" || exit 1
F="-std=gnu11 -DPANDORY=1 -DMIYOO=1 -DHANDHELD=1 -I.. -I../.. -I../../../kit/platform -I../../gfx panel_test.c ../pandory_panel.c"
gcc -O1 -g -fsanitize=thread $F -o "$T/panel_tsan" -lSDL2 -lpthread || exit 1
gcc -O1 -g -fsanitize=address,undefined $F -o "$T/panel_asan" -lSDL2 -lpthread || exit 1
export SDL_VIDEODRIVER=dummy ASAN_OPTIONS=detect_leaks=0
R=0
timeout 50 "$T/panel_tsan" threads 3000 > "$T/tsan.txt" 2>&1 || R=1
grep -q "panel done" "$T/tsan.txt" || R=1
if grep -q "WARNING: ThreadSanitizer" "$T/tsan.txt"; then R=1; grep -A12 "WARNING: Thread" "$T/tsan.txt" | head -40; fi
i=0; while [ $i -lt 50 ]; do timeout 20 "$T/panel_asan" threads 20 > "$T/asan.txt" 2>&1 || { R=1; tail -5 "$T/asan.txt"; break; }; i=$((i + 1)); done
[ $R = 0 ] && echo "threads ok (3000 pictures, $i starts and stops)" || echo "threads FAILED"; exit $R

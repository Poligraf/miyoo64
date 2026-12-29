#!/bin/sh
# The screen thread on the PC's SDL2 and the two drawing helpers under ThreadSanitizer, then 50 starts and stops of the screen. (The
# game itself is 32-bit only, which ThreadSanitizer does not do: what its threads draw is compared by picture, see README.md.)
. "$(dirname "$0")/qemu.sh"
cd "$PORT/hh/pandory/tests" || exit 1
F="-std=gnu11 -DPANDORY=1 -DMIYOO=1 -DHANDHELD=1 -I.. -I../.. -I../../../kit/platform -I../../gfx panel_test.c ../pandory_panel.c"
gcc -O1 -g -fsanitize=thread $F -o "$T/panel_tsan" -lSDL2 -lpthread || exit 1
gcc -O1 -g -fsanitize=address,undefined $F -o "$T/panel_asan" -lSDL2 -lpthread || exit 1
K="-std=gnu11 -w -DPANDORY=1 -DMIYOO=1 -I../.. -I../../../kit/platform worker_test.c ../../../kit/platform/miyoo_worker.c -lpthread"
gcc -O1 -g -fsanitize=thread $K -o "$T/worker_tsan" && gcc -O1 -g -fsanitize=thread -DMUTANT $K -o "$T/worker_mutant" && gcc -O2 $K -o "$T/worker_fast" || exit 1
export SDL_VIDEODRIVER=dummy ASAN_OPTIONS=detect_leaks=0
R=0
# side by side; each writes its own file, and a word at the end only if it is right
( timeout 50 "$T/panel_tsan" threads 3000 > "$T/tsan.txt" 2>&1 && grep -q "panel done" "$T/tsan.txt" && ! grep -q "WARNING: Thread" "$T/tsan.txt" ) & A=$!
( timeout 50 "$T/worker_tsan" 20000 > "$T/worker.txt" 2>&1 && ! grep -q "WARNING: Thread" "$T/worker.txt" ) & B=$!
( timeout 50 "$T/worker_fast" 300000 > "$T/worker2.txt" 2>&1 ) & C=$!
( timeout 50 taskset -c 0 "$T/worker_fast" 300 > "$T/worker3.txt" 2>&1 ) & D=$!      # starved: all on one core
( timeout 50 "$T/worker_mutant" 300 > "$T/worker4.txt" 2>&1; grep -q "WARNING: ThreadSanitizer\|FAIL" "$T/worker4.txt" ) & E=$!
( i=0; while [ $i -lt 50 ]; do timeout 20 "$T/panel_asan" threads 20 > "$T/asan.txt" 2>&1 || exit 1; i=$((i + 1)); done ) & F=$!
bad() { R=1; echo "FAIL: $1"; grep -A12 "WARNING: Thread\|FAIL\|ERROR" "$2" | head -30; }
wait $A || bad "the screen thread under ThreadSanitizer" "$T/tsan.txt"
wait $B || bad "the helpers under ThreadSanitizer" "$T/worker.txt"
wait $C || bad "the helpers at full speed" "$T/worker2.txt"
wait $D || bad "the helpers on one core" "$T/worker3.txt"
wait $E || bad "helpers without a wait were not noticed" "$T/worker4.txt"
wait $F || bad "50 starts and stops of the screen" "$T/asan.txt"
[ $R = 0 ] && echo "threads ok (the screen: 3000 pictures, 50 starts and stops; the helpers: 20000 rounds, 300000 at full speed, on one core, mutant caught)" || echo "threads FAILED"
exit $R

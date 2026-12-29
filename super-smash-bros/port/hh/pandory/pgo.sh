#!/bin/sh
# The build the package uses: GCC plays real fights under qemu and compiles the game for what it did. About two minutes.
#   sh pgo.sh <folder with romdata.bin>      build/pandory-pgo-use/ssb64
# romdata.bin is what the game's first start makes from your ROM. The counts (*.gcda) say how often code ran, nothing of the ROM;
# they stay in build/. HEAVY=1: more runs on the slowest stages. OPT=-O3 for another optimization level (OUT names the result's folder).
PORT=$(cd "$(dirname "$0")/../.." && pwd); T=$PORT/build/pgo; export PORT T; . "$PORT/hh/pandory/tests/qemu.sh"; export PDX
DATA=$(cd "$1" && pwd) && [ -f "$DATA/romdata.bin" ] || { echo "usage: $0 <folder with romdata.bin>"; exit 1; }
cd "$PORT" || exit 1; J=${JOBS:-$(nproc)}; G=build/pandory-pgo-gen; U=build/pandory-pgo-use
SDL2_INC=${SDL2_INC:-$PDX/ports/.cache/inc207}; M="make PLAT=pandory PDX_ROOT=$PDX SDL2_INC=$SDL2_INC -j$J"
mkdir -p "$T"
$M PGO=gen > "$T/gen.log" 2>&1 || { grep -E "error|undefined" "$T/gen.log" | head; exit 1; }
if [ -z "$KEEP_COUNTS" ]; then
find $G -name '*.gcda' -delete
one() { # name env...: one core (the counters are not safe on two)
    N=$1; shift; D="$T/run-$N"; rm -rf "$D"; mkdir -p "$D"; ln -s "$DATA/romdata.bin" "$D/romdata.bin"
    env SSB64_DATA="$D" SSB64_FREERUN=1 SSB64_TESTCLOCK=1 SSB64_PIN=0 SSB64_THREADS=1 "$@" sh -c '. "$0"; box 100 build/pandory-pgo-gen/ssb64' "$PORT/hh/pandory/tests/qemu.sh" > "$T/$N.log" 2>&1
    grep -q "exit after" "$T/$N.log" || { echo "FAIL: $N did not finish"; tail -3 "$T/$N.log"; return 1; }
}
P=""; for S in 0 1 2 3 4 5 6 7 8; do one stage$S SSB64_BENCH=$S SSB64_FRAMES=1500 SSB64_RENDER_EVERY=4 & P="$P $!"; done
if [ -n "$HEAVY" ]; then # the stages that run closest to the budget, longer and with other fighters (Kongo Jungle, Dream Land, Mushroom Kingdom)
    for S in 2 6 8; do one heavy$S SSB64_BENCH=$S SSB64_FRAMES=3500 SSB64_RENDER_EVERY=3 SSB64_BENCH_FIGHTERS=1,9,4,7 & P="$P $!"; done
    one heavy2b SSB64_BENCH=2 SSB64_FRAMES=3500 SSB64_RENDER_EVERY=3 SSB64_BENCH_FIGHTERS=3,5,8,10 & P="$P $!"
fi
one opening SSB64_FRAMES=4000 SSB64_RENDER_EVERY=8 & P="$P $!"
one menus SSB64_FRAMES=2400 SSB64_RENDER_EVERY=6 SSB64_AUTO=1 & P="$P $!"
R=0; for p in $P; do wait $p || R=1; done; [ $R = 0 ] || exit 1
fi
echo "counts: $(find $G -name '*.gcda' | wc -l) files"
rm -rf $U; (cd $G && find . -name '*.gcda' | cpio -pdm --quiet "$PORT/$U")
$M PGO=use OPT="${OPT:--O2}" > "$T/use.log" 2>&1 || { grep -E "error|undefined" "$T/use.log" | head; exit 1; }
[ -n "$OUT" ] && { rm -rf "$OUT"; cp -r $U "$OUT"; U=$OUT; }
ls -l $U/ssb64

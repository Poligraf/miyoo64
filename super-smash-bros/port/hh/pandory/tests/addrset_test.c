/* addrset_test.c: ../../addrset.c's removal for the cabinet on random sets and maps, small and crowded or large, against a plain
 * list of what must be left: the same keys and values, every key reachable, nothing else in the table, the used-slot bits in step.
 * The original removal (compiled a second time without PANDORY, its names changed) runs beside it: it can lose a key when a run of
 * used slots goes over the table's end (its re-seat puts keys back from slot 0 on, before the run's start at the end has moved);
 * the count of rounds where it does is printed.   gcc -I../.. addrset_test.c && ./a.out ; with -DMUTANT it must fail. */
#include <stdio.h>
#include <stdlib.h>
#define PANDORY 1
#include "../../addrset.c"
#undef PANDORY
#define addrset_remove_range ref_remove_range
#define addrset_full_warning ref_full_warning
#include "../../addrset.c"
#undef addrset_remove_range
void port_log(const char *f, ...) { (void)f; }
static uint32_t rnd(void) { static uint32_t x = 2463534242u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
#define CAPMAX 8192
#define SPANMAX (12 * CAPMAX)
#define BASE 0x41000000u
static uintptr_t ka[CAPMAX], kb[CAPMAX]; static uint32_t va[CAPMAX], vb[CAPMAX], oa[CAPMAX / 32], ob[CAPMAX / 32];
static uint32_t want[SPANMAX]; static unsigned char in[SPANMAX];   /* the list: by key - BASE */
static const char *wrong(AddrSet *s, uint32_t span, uint32_t count) {
    uint32_t i, slot, seen = 0;
    if (s->count != count) return "the count";
    for (i = 0; i < span; i++) {
        const int f = addrset_find(s, BASE + i, &slot);
        if (f != in[i]) return f ? "a key that should be gone" : "a key is lost";
        if (f && s->vals[slot] != want[i]) return "a value";
    }
    for (i = 0; i < s->cap; i++) { seen += s->keys[i] != 0; if (!s->keys[i] != !(s->occ[i >> 5] >> (i & 31) & 1)) return "a used-slot bit"; }
    return seen != count ? "the table holds more" : NULL;
}
int main(void) {
    long bad = 0, gone = 0, orig = 0; int round;
    for (round = 0; round < 6000 && bad < 5; round++) {
        const uint32_t cap = 32u << (rnd() % (round % 50 ? 4 : 9)), top = cap - cap / 8, n = rnd() % (top + 1), span = 2 * (n + 1 + rnd() % (4 * cap));
        AddrSet a = { cap, 0, ka, va, "a", oa }, b = { cap, 0, kb, vb, "b", ob };
        uint32_t i, r, count = 0; int lost = 0;
        addrset_clear(&a); addrset_clear(&b); memset(in, 0, span);
        for (r = 0; r < 4; r++) {
            uint32_t lo, hi; const char *w;
            for (i = 0; i < n && count < top; i++) {
                const uint32_t k = rnd() % span & ~1u, v = rnd();
                addrmap_set(&a, BASE + k, v); if (!lost) addrmap_set(&b, BASE + k, v);
                count += !in[k]; in[k] = 1; want[k] = v;
            }
            lo = rnd() % span; hi = lo + rnd() % (span / (1 + rnd() % 8) + 1);
            addrset_remove_range(&a, BASE + lo, BASE + hi); if (!lost) ref_remove_range(&b, BASE + lo, BASE + hi);
            for (i = lo; i < hi && i < span; i++) if (in[i]) { in[i] = 0; count--; gone++; }
#ifdef MUTANT
            if (count) { for (i = 0; !ka[i]; i++) ; ka[i] = 0; addrset_occ_clr(&a, i); }
#endif
            if ((w = wrong(&a, span, count))) { bad++; printf("FAIL round %d: %s\n", round, w); break; }
            if (!lost && wrong(&b, span, count)) { lost = 1; orig++; }
        }
    }
    printf("%s: %d rounds, %ld keys removed; the original loses a key in %ld rounds\n", bad ? "addrset FAILED" : "addrset ok", round, gone, orig);
    return bad != 0;
}

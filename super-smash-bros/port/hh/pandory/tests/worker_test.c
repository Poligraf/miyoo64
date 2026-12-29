/* worker_test.c: the two drawing helpers (../../../kit/platform/miyoo_worker.c) as the renderer uses them: rows of a picture shared
 * out, each reading what the caller set up and the row counts added after the wait, thousands of times, some jobs slow and some
 * gaps long enough for the helpers and the caller to go to sleep. For ThreadSanitizer (thread_test.sh). MUTANT: no wait. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "miyoo_worker.h"
#define W 64
#define H 48
static uint32_t pic[H][W], want[H][W];
static int seed;
typedef struct { int y, step, slow; unsigned n; } Job;
static void rows(void *a) {
    Job *j = a; int x, y;
    if (j->slow) usleep((useconds_t)j->slow);
    for (y = j->y; y < H; y += j->step) for (x = 0; x < W; x++) { pic[y][x] = (uint32_t)(seed * 31 + y * 131 + x); j->n++; }
}
int main(int argc, char **argv) {
    const int rounds = argc > 1 ? atoi(argv[1]) : 20000; int r, i, x, y, bad = 0;
    if (!miyoo_worker_start() || miyoo_worker_count() != 2) { printf("FAIL: %d helpers\n", miyoo_worker_count()); return 1; }
    for (r = 0; r < rounds && bad < 3; r++) {
        Job j[3]; unsigned n;
        const int help = r % 3 == 2 ? 1 : 2;
        seed = r;
        for (i = 0; i <= help; i++) { j[i].y = i; j[i].step = help + 1; j[i].n = 0; j[i].slow = r % 997 == 0 ? 4000 : r % 101 == i ? 50 : 0; }
        for (i = 0; i < help; i++) miyoo_worker_run_on(i, rows, &j[i + 1]);
        rows(&j[0]); n = j[0].n;
#ifndef MUTANT
        for (i = 0; i < help; i++) miyoo_worker_wait_on(i);
#endif
        for (i = 0; i < help; i++) n += j[i + 1].n;
        for (y = 0; y < H; y++) for (x = 0; x < W; x++) want[y][x] = (uint32_t)(r * 31 + y * 131 + x);
        if (n != W * H || memcmp(pic, want, sizeof pic)) { bad++; printf("FAIL round %d: %u pixels\n", r, n); }
        if (r % 1500 == 0) usleep(5000); /* the helpers go to sleep */
    }
    printf("%s: %d rounds\n", bad ? "helpers FAILED" : "helpers ok", r);
    return bad != 0;
}

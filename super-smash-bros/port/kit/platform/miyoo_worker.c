/* miyoo_worker: the Mini's second core (see miyoo_worker.h). */
#if defined(MIYOO)
#define _GNU_SOURCE
#include "miyoo_worker.h"
/* The port's savestate.h (every handheld port has one next to its platform files): SAVESTATE_EXCLUDE,
 * and in the kit ports hh_game.h's HH_ENV. A state load rewrites the save-state region; the handoff's
 * counters and flags must never be rolled back under a live worker (it would then wait for a job that
 * already came, or the caller for a worker that never started: a state saved with the worker on and
 * loaded with it off, or before it started). Found by the GoldenEye port, 2026-10-09. */
#if defined(__has_include)
#if __has_include("savestate.h")
#include "savestate.h"
#endif
#endif
#ifndef SAVESTATE_EXCLUDE
#define SAVESTATE_EXCLUDE
#endif
#include <linux/futex.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

/* The A/B switch's name: the port's own prefix (-DMIYOO_WORKER_ENV='"MK64_THREADS"'), else HH_ENV's. */
#ifndef MIYOO_WORKER_ENV
#if defined(HH_ENV)
#define MIYOO_WORKER_ENV HH_ENV("THREADS")
#else
#define MIYOO_WORKER_ENV "MIYOO_THREADS"
#endif
#endif

/* How long each side spins before sleeping, by the clock (read every 256 spins: a vDSO read is ~130 ns).
 * Big triangles come every ~100-200 us while a frame draws, so the worker keeps spinning through a
 * frame's drawing and sleeps only across the game logic between frames; a futex wake per split (tens of
 * us on the device) would eat the gain (GoldenEye, 2026-10-09). The caller's wait is usually short:
 * both shares end together. */
#define WORKER_SPIN_NS 2000000LL
#define CALLER_SPIN_NS 2000000LL

/* One helper thread, or two (PANDORY: four cores; miyoo_worker_run_on). Each has its own handoff, in its own cache lines. */
#if defined(PANDORY)
#define HELPERS 2
#else
#define HELPERS 1
#endif
typedef struct {
    void (*volatile fn)(void *);
    void *volatile arg;
    volatile int seq;           /* jobs handed over */
    volatile int workerAsleep;  /* the worker is (about to be) in futex_wait on seq */
    char pad0[64];
    volatile int done;          /* jobs finished */
    volatile int callerAsleep;  /* the caller is (about to be) in futex_wait on done */
    char pad1[64];
} Helper;
static Helper sHelper[HELPERS] SAVESTATE_EXCLUDE;
static volatile int sReady SAVESTATE_EXCLUDE = -1;  /* helpers running; -1: not started yet */
static unsigned sJobs SAVESTATE_EXCLUDE, sSleeps SAVESTATE_EXCLUDE;
static unsigned long long sSpins SAVESTATE_EXCLUDE;

static inline void cpu_relax(void) {
#if defined(__arm__) || defined(__aarch64__)
    __asm__ __volatile__("yield" ::: "memory");
#else
    __asm__ __volatile__("" ::: "memory");
#endif
}
static inline int ld(volatile int *p) { return __atomic_load_n(p, __ATOMIC_SEQ_CST); }
static inline void st(volatile int *p, int v) { __atomic_store_n(p, v, __ATOMIC_SEQ_CST); }
static void fwait(volatile int *addr, int val) { syscall(SYS_futex, (int *) addr, FUTEX_WAIT_PRIVATE, val, NULL, NULL, 0); }
static void fwake(volatile int *addr) { syscall(SYS_futex, (int *) addr, FUTEX_WAKE_PRIVATE, 1, NULL, NULL, 0); }
static long long now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
/* Spin until *p != v or about `ns` have passed; returns the spins. */
static unsigned spin_while_eq(volatile int *p, int v, long long ns) {
    unsigned n = 0;
    long long end = 0;
    while (ld(p) == v) {
        cpu_relax();
        if ((++n & 255) == 0) {
            const long long t = now_ns();
            if (!end) end = t + ns;
            else if (t >= end) break;
        }
    }
    return n;
}

void miyoo_worker_pin_self(int cpu) {
    cpu_set_t set;
#if defined(PANDORY) /* SSB64_PIN=0: the system chooses the cores */
    { const char *e = getenv("SSB64_PIN"); if (e && e[0] == '0') return; }
#endif
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    sched_setaffinity(0, sizeof(set), &set);
}

#if defined(PANDORY) /* four cores: 0 is left to the interrupts, the sound and the picture threads */
#define GAME_CORE (sysconf(_SC_NPROCESSORS_ONLN) >= 4 ? 2 : 0)
#define WORKER_CORE(i) (sysconf(_SC_NPROCESSORS_ONLN) >= 4 ? ((i) ? 1 : 3) : 1)
#else
#define GAME_CORE 0
#define WORKER_CORE(i) 1
#endif
static void *worker_main(void *which) {
    Helper *const h = (Helper *) which;
    miyoo_worker_pin_self(WORKER_CORE((int) (h - sHelper)));
    int seen = 0;
    for (;;) {
        spin_while_eq(&h->seq, seen, WORKER_SPIN_NS);
        while (ld(&h->seq) == seen) {   /* idle: sleep until the next run (Dekker with run's store) */
            st(&h->workerAsleep, 1);
            if (ld(&h->seq) == seen) fwait(&h->seq, seen);
            st(&h->workerAsleep, 0);
        }
        seen = ld(&h->seq);
        h->fn(h->arg);
        st(&h->done, seen);
        if (ld(&h->callerAsleep)) fwake(&h->done);
    }
    return NULL;
}

/* <GAME>_THREADS: how many cores draw, the caller's with them (1: no helper). */
int miyoo_worker_start(void) {
    if (sReady >= 0) return sReady > 0;
    sReady = 0;
    const char *e = getenv(MIYOO_WORKER_ENV);
    const long cores = sysconf(_SC_NPROCESSORS_ONLN);
    int want = cores >= 4 ? HELPERS : 1, n = 0;
    if (e && e[0] == '1') { fprintf(stderr, "worker: off (%s=1), %ld cores online\n", MIYOO_WORKER_ENV, cores); return 0; }
    if (e && e[0] == '2') want = 1;
    if (cores < 2) { fprintf(stderr, "worker: off, %ld core online\n", cores); return 0; }
    pthread_t t;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 256 * 1024);
    while (n < want && pthread_create(&t, &a, worker_main, &sHelper[n]) == 0) { pthread_detach(t); n++; }
    pthread_attr_destroy(&a);
    if (n == 0) { fprintf(stderr, "worker: off, pthread_create failed\n"); return 0; }
    miyoo_worker_pin_self(GAME_CORE);  /* the caller (the game thread) on one core, each helper on another */
    sReady = n;
    fprintf(stderr, "worker: on, %ld cores online, %d draw (game thread on core %d, first helper on core %d)\n", cores, n + 1, GAME_CORE, WORKER_CORE(0));
    return 1;
}

int miyoo_worker_ready(void) { return sReady > 0; }
int miyoo_worker_count(void) { return sReady > 0 ? sReady : 0; }

void miyoo_worker_run_on(int i, void (*fn)(void *), void *arg) {
    if (i >= sReady) { fn(arg); return; }  /* no such helper: the job runs here, and wait returns at once */
    Helper *const h = &sHelper[i];
    h->fn = fn;
    h->arg = arg;
    st(&h->seq, ld(&h->seq) + 1);
    if (ld(&h->workerAsleep)) fwake(&h->seq);
    sJobs++;
}
void miyoo_worker_run(void (*fn)(void *), void *arg) { miyoo_worker_run_on(0, fn, arg); }

void miyoo_worker_wait_on(int i) {
    if (i >= sReady) return;
    Helper *const h = &sHelper[i];
    const int want = ld(&h->seq);
    if (ld(&h->done) == want) return;
    /* done only moves up to want: spin while it still holds the value before */
    sSpins += spin_while_eq(&h->done, want - 1, CALLER_SPIN_NS);
    if (ld(&h->done) == want) return;
    sSleeps++;
    while (ld(&h->done) != want) {
        st(&h->callerAsleep, 1);
        const int d = ld(&h->done);
        if (d != want) fwait(&h->done, d);
        st(&h->callerAsleep, 0);
    }
}
void miyoo_worker_wait(void) { miyoo_worker_wait_on(0); }

void miyoo_worker_stats(unsigned *jobs, unsigned *sleeps, unsigned long long *spins) {
    if (jobs) *jobs = sJobs;
    if (sleeps) *sleeps = sSleeps;
    if (spins) *spins = sSpins;
    sJobs = sSleeps = 0;
    sSpins = 0;
}
#endif

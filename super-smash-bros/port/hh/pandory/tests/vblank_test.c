/* vblank_test.c: the ticks on a pretend display of 59.52 Hz (the cabinet's), with ../pandory_vblank.c included and its ioctl
 * replaced. On time, each tick starts within 2 ms of its own refresh and none is left out; a slow tick is caught up; after a
 * stop of 300 ms it goes on from there; a display that fails hands back to the timer. MUTANT: see vblank_test.sh. */
#define PANDORY 1
#include <math.h>
#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
static int fake_ioctl(int fd, unsigned long req, ...);
static int fail_after = -1;
#define ioctl fake_ioctl
#define open(p, f) (((void)(p)), dup(1))
#include "../pandory_vblank.c"
#undef ioctl
#undef open
#define V (1e6 / 59.52)
static int fake_ioctl(int fd, unsigned long req, ...) {
    va_list a; Vbl *v; double now = mono_us(), c = floor(now / V), k, at;
    va_start(a, req); v = va_arg(a, Vbl *); va_end(a);
    (void)fd;
    if (req != (unsigned long)WAIT_VBL || (fail_after >= 0 && fail_after-- == 0)) { errno = EINVAL; return -1; }
    k = v->request.type ? c + v->request.sequence : v->request.sequence;
    if (k < c) k = c;
    at = k * V;
    if (at > now) usleep((useconds_t)(at - now));
    v->reply.sequence = (unsigned)k; v->reply.sec = (long)(at / 1e6); v->reply.usec = (long)fmod(at, 1e6);
    return 0;
}
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL: " __VA_ARGS__); puts(""); } } while (0)
int main(void) {
    uint32_t late; int i, n = 0; double t0, off, worst = 0; unsigned s0, s1; double at;
    CHECK(pandory_tick_wait(&late), "the display is not used");
    vbl(0, 0, &s0, &at); t0 = mono_us();
    for (i = 0; i < 240; i++) {                          /* 0.5 to 14 ms of work */
        usleep(500 + (i * 7919) % 13500);
        CHECK(pandory_tick_wait(&late), "given up at %d", i);
        off = fmod(mono_us(), V); if (off > worst) worst = off;
        if (off > 2000) n++;
    }
    vbl(0, 0, &s1, &at);
    CHECK(s1 - s0 == 240, "240 ticks took %u refreshes", s1 - s0);
    CHECK(n <= 6, "%d ticks started over 2 ms after the refresh (worst %.1f ms)", n, worst / 1000);   /* (this PC is not idle) */
    printf("240 ticks in %.0f ms, %d over 2 ms late, worst %.1f ms\n", (mono_us() - t0) / 1000, n, worst / 1000);
    vbl(0, 0, &s0, &at); usleep(40000);                  /* a tick of 40 ms: the next ones start at once until it is made up */
    CHECK(pandory_tick_wait(&late) && late > 15000, "after a slow tick: late %u", late);
    for (i = 0; i < 9; i++) pandory_tick_wait(&late);
    vbl(0, 0, &s1, &at);
    CHECK(s1 - s0 == 10 && late < 2000, "10 ticks with a slow one took %u refreshes, late %u", s1 - s0, late);
    usleep(300000);                                      /* a load */
    CHECK(pandory_tick_wait(&late) && late < 2000, "after a stop: late %u", late);
    vbl(0, 0, &s0, &at); for (i = 0; i < 10; i++) pandory_tick_wait(&late); vbl(0, 0, &s1, &at);
    CHECK(s1 - s0 == 10, "after a stop 10 ticks took %u refreshes", s1 - s0);
    fail_after = 1;
    CHECK(!pandory_tick_wait(&late) && !pandory_tick_wait(&late), "a failing display is still used");
    puts(bad ? "vblank FAILED" : "vblank ok");
    return bad != 0;
}

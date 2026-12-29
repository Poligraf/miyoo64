/* pandory_vblank.c: the game's ticks on the display's refresh. The device's SDL shows a picture without waiting for the screen,
 * and the screen runs at 59.5 Hz: a loop on a 60 Hz timer slides past it and loses or repeats a picture now and then. The
 * kernel can be asked directly (DRM_IOCTL_WAIT_VBLANK needs no ownership of the display). The sound follows by itself: the game
 * mixes to keep its queue full (hh_audio_aim_frames). SSB64_VBLANK=0: the loop's own clock, as before. */
#if defined(PANDORY)
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include "pandory.h"

typedef union {                     /* union drm_wait_vblank */
    struct { unsigned type, sequence; unsigned long signal; } request;
    struct { unsigned type, sequence; long sec, usec; } reply;
} Vbl;
#define WAIT_VBL _IOWR('d', 0x3a, Vbl)
static int sFd = -1;

static double mono_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e6 + ts.tv_nsec / 1e3;
}

/* absolute: wait for the refresh numbered `seq`; else for `seq` refreshes from now (0: the last one). 0: failed. */
static int vbl(int absolute, unsigned seq, unsigned *got, double *at_us) {
    Vbl v;
    int r;
    do {
        memset(&v, 0, sizeof(v));
        v.request.type = absolute ? 0 : 1;
        v.request.sequence = seq;
        r = ioctl(sFd, WAIT_VBL, &v);
    } while (r < 0 && (errno == EINTR || errno == EAGAIN));
    if (r < 0) return 0;
    *got = v.reply.sequence;
    *at_us = v.reply.sec * 1e6 + v.reply.usec;
    return 1;
}

static int give_up(const char *why) {
    fprintf(stderr, "display: %s (%s): the timer paces\n", why, strerror(errno));
    if (sFd >= 0) close(sFd);
    sFd = -1;
    return 0;
}

static double sPeriod;
static int vbl_open(void) {
    const char *e = getenv("SSB64_VBLANK");
    unsigned a = 0, b = 0;
    double ta = 0, tb = 0, ago;
    if (e && e[0] == '0') { fprintf(stderr, "display: SSB64_VBLANK=0: the timer paces\n"); return 0; }
    errno = 0;
    sFd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (sFd < 0) return give_up("no /dev/dri/card0");
    if (!vbl(0, 1, &a, &ta) || !vbl(0, 30, &b, &tb) || a == b) return give_up("no refresh to wait for");
    sPeriod = (tb - ta) / (b - a);
    ago = mono_us() - tb;           /* the stamps must be this clock's */
    if (sPeriod < 16000 || sPeriod > 17500 || ago < -1000 || ago > 50000) return give_up("a refresh that is not 60 Hz");
    fprintf(stderr, "display: %.2f Hz, the game's ticks follow it\n", 1e6 / sPeriod);
    return 1;
}

int pandory_tick_wait(uint32_t *late_us) {
    static int on = -1, started;
    static unsigned tick;           /* the refresh the running tick belongs to */
    unsigned now;
    double at;
    if (on < 0) on = vbl_open();
    if (!on) return 0;
    if (!vbl(0, 0, &now, &at)) { on = give_up("the refresh was lost"); return 0; }
    *late_us = 0;
    if (!started || (int)(now - tick) > 6 || (int)(now - tick) < -1) { /* the first, or after a load or a menu */
        started = 1;
        tick = now;
    }
    tick++;
    if ((int)(now - tick) < 0) {
        if (!vbl(1, tick, &now, &at)) { on = give_up("the refresh was lost"); return 0; }
        return 1;
    }
    *late_us = (uint32_t)((now - tick) * sPeriod + (mono_us() - at));
    return 1;
}
#endif

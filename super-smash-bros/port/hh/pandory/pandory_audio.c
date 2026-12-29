/* pandory_audio.c: the game's own volume. The cabinet's mixer can stand at its maximum when a game starts from the scripts
 * folder and the knob does not reach it, so the mix is turned down here: SSB64_VOLUME (percent, default 10), or what the menu's
 * VOLUME was last set to (<data>/volume.cfg). */
#if defined(PANDORY)
#include <stdio.h>
#include <stdlib.h>
#include "pandory.h"

extern const char *port_save_path(const char *name);
static volatile int sVol = -1;
static int sChanged;
static const int kStep[] = { 0, 2, 5, 10, 15, 20, 30, 40, 50, 60, 80, 100 };
#define NSTEP ((int)(sizeof(kStep) / sizeof(kStep[0])))

int pandory_volume(void) {
    if (sVol < 0) {
        const char *e = getenv("SSB64_VOLUME");
        FILE *f = fopen(port_save_path("volume.cfg"), "r");
        int v = e && e[0] ? atoi(e) : 10;
        if (f) { int n; if (fscanf(f, "%d", &n) == 1) v = n; fclose(f); }
        sVol = v < 0 ? 0 : v > 100 ? 100 : v;
    }
    return sVol;
}
void pandory_volume_step(int dir) {
    const int v = pandory_volume();
    int i;
    if (dir > 0) { for (i = 0; i < NSTEP; i++) if (kStep[i] > v) { sVol = kStep[i]; sChanged = 1; return; } }
    else for (i = NSTEP - 1; i >= 0; i--) if (kStep[i] < v) { sVol = kStep[i]; sChanged = 1; return; }
}
void pandory_volume_save(void) {
    FILE *f;
    if (!sChanged) return;
    sChanged = 0;
    if ((f = fopen(port_save_path("volume.cfg"), "w")) != NULL) { fprintf(f, "%d\n", sVol); fclose(f); }
}
void pandory_volume_apply(int16_t *s, int n) {
    const int g = (sVol < 0 ? 10 : sVol) * 32768 / 100;
    int i;
    if (g >= 32768) return;
    for (i = 0; i < n; i++) s[i] = (int16_t)((s[i] * g) >> 15);
}
#endif

/* pandory_audio.c: opening the sound card, and the game's own volume. The cabinet's card "internal" (AUDIODEV, set by the
 * launcher) follows its volume knob, so the game plays at its full level; VOLUME in the menu turns it down (<data>/volume.cfg),
 * SSB64_VOLUME=<percent> sets the first value. */
#if defined(PANDORY)
#include <stdio.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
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
        int v = e && e[0] ? atoi(e) : 100;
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
    const int g = (sVol < 0 ? 100 : sVol) * 32768 / 100;
    int i;
    if (g >= 32768) return;
    for (i = 0; i < n; i++) s[i] = (int16_t)((s[i] * g) >> 15);
}

/* SDL_OpenAudio, for a card another program may still hold for a moment (the menu's sound): five tries, then the other choice
 * (no AUDIODEV: SDL's default). Every failure is logged. */
int pandory_open_audio(SDL_AudioSpec *want, SDL_AudioSpec *have) {
    int round, i;
    for (round = 0; round < 2; round++) {
        const char *dev = getenv("AUDIODEV");
        for (i = 0; i < 5; i++) {
            if (SDL_OpenAudio(want, have) == 0) {
                fprintf(stderr, "audio: opened, device %s, %d Hz, %d channels, %d frames a buffer (%s)\n", dev ? dev : "default",
                        have ? have->freq : want->freq, have ? have->channels : want->channels, have ? have->samples : want->samples,
                        SDL_GetCurrentAudioDriver());
                return 0;
            }
            fprintf(stderr, "audio: device %s, try %d: %s\n", dev ? dev : "default", i + 1, SDL_GetError());
            SDL_Delay(200);
        }
        if (!dev) break;
        unsetenv("AUDIODEV");
    }
    return -1;
}
#endif

/* pandory_input.c: the cabinet's buttons (keyboard keys) as two N64 pads and as the menus' keys.
 *
 *              player 1              player 2                       in the game
 *   stick      the arrows            PageUp PageDown Home End       the stick, full
 *   button 1   A                     K                              N64 A: attack; menus: choose
 *   button 2   B                     L                              N64 B: special; menus: back
 *   button 3   C                     M                              N64 C: jump
 *   button 4   D                     N                              N64 Z: shield
 *   button 5   E                     O                              N64 R: grab
 *   button 6   F                     P                              held: half stick (walk, tilts)
 *   Start      1                     2                              N64 Start; with button 6 held N64 L (taunt)
 *   Select     I or 5                9 or 6                         the menu, as 1 and 2 pressed together
 * Start held, then button 4: quits, as EXIT GAME does (the next start offers to go on).
 * Button 6 held, button 3 gives C-right, C-down, C-left in turn: a jump all the same in a fight, the other colours on the
 * character select. */
#if defined(PANDORY)
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pandory.h"
#include "pandory_startkey.h"
#include "hh_input.h"
#include "miyoo_panel.h"
#include "miyoo_remap.h"

#define QUIT_HOLD 15 /* a quarter of a second: a hurried shield as Start goes down is not a quit */
enum { P_UP, P_DOWN, P_LEFT, P_RIGHT, P_1, P_2, P_3, P_4, P_5, P_6, P_START, P_SELECT, P_N };
static const struct { SDL_Scancode sc; unsigned char player, b; } kKeys[] = {
    { SDL_SCANCODE_UP, 0, P_UP }, { SDL_SCANCODE_DOWN, 0, P_DOWN }, { SDL_SCANCODE_LEFT, 0, P_LEFT }, { SDL_SCANCODE_RIGHT, 0, P_RIGHT },
    { SDL_SCANCODE_A, 0, P_1 }, { SDL_SCANCODE_B, 0, P_2 }, { SDL_SCANCODE_C, 0, P_3 },
    { SDL_SCANCODE_D, 0, P_4 }, { SDL_SCANCODE_E, 0, P_5 }, { SDL_SCANCODE_F, 0, P_6 },
    { SDL_SCANCODE_1, 0, P_START }, { SDL_SCANCODE_I, 0, P_SELECT }, { SDL_SCANCODE_5, 0, P_SELECT },
    { SDL_SCANCODE_PAGEUP, 1, P_UP }, { SDL_SCANCODE_PAGEDOWN, 1, P_DOWN }, { SDL_SCANCODE_HOME, 1, P_LEFT }, { SDL_SCANCODE_END, 1, P_RIGHT },
    { SDL_SCANCODE_K, 1, P_1 }, { SDL_SCANCODE_L, 1, P_2 }, { SDL_SCANCODE_M, 1, P_3 },
    { SDL_SCANCODE_N, 1, P_4 }, { SDL_SCANCODE_O, 1, P_5 }, { SDL_SCANCODE_P, 1, P_6 },
    { SDL_SCANCODE_2, 1, P_START }, { SDL_SCANCODE_9, 1, P_SELECT }, { SDL_SCANCODE_6, 1, P_SELECT },
};
/* the menus' key for each (the six buttons as the handheld's A B X Y L1 R1; Start: see poll) */
static const int kSym[P_N] = { MIYOO_KEY_UP, MIYOO_KEY_DOWN, MIYOO_KEY_LEFT, MIYOO_KEY_RIGHT, MIYOO_KEY_A, MIYOO_KEY_B, MIYOO_KEY_X,
                               MIYOO_KEY_Y, MIYOO_KEY_L1, MIYOO_KEY_R1, MIYOO_KEY_START, MIYOO_KEY_MENU };

static unsigned char sHeld[2][P_N], sTap[2][P_N], sDead[2][P_N]; /* down now; went down since the last read; ignored until let go */
static StartKey sStart[2];
static int sChord;   /* 1 and 2 opened or closed the menu: nothing more from them until both are up */
static int sStartFor[2]; /* reads Start has been down for */
static int sCTurn[2], sCOut[2], sCWas[2];

static void sym_event(SDL_Event *ev, int sym, int down) {
    memset(ev, 0, sizeof(*ev));
    ev->type = down ? SDL_KEYDOWN : SDL_KEYUP;
    ev->key.state = down ? SDL_PRESSED : SDL_RELEASED;
    ev->key.keysym.sym = sym;
}

/* SSB64_TESTKEYS="<read>:<scancode>+,<read>:<scancode>-,..." (tests under qemu): key events as SDL gives them, by the count
 * of polls that found the queue empty */
static void test_keys(void) {
    static const char *s;
    static int init, n;
    if (!init) { init = 1; s = getenv("SSB64_TESTKEYS"); }
    if (!s) return;
    n++;
    while (s && *s) {
        int at = 0, sc = 0;
        char d = 0;
        SDL_Event e;
        if (sscanf(s, "%d:%d%c", &at, &sc, &d) != 3 || at > n) return;
        memset(&e, 0, sizeof(e));
        e.type = d == '+' ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.scancode = (SDL_Scancode)sc;
        SDL_PushEvent(&e);
        s = strchr(s, ',');
        if (s) s++;
    }
}

int pandory_poll_event(SDL_Event *ev, int menu) {
    static int logged;
    while (SDL_PollEvent(ev)) {
        size_t i;
        int down, p, b;
        if (ev->type != SDL_KEYDOWN && ev->type != SDL_KEYUP) return 1;
        if (ev->key.keysym.scancode == SDL_SCANCODE_UNKNOWN) return 1; /* the port's own (a menu key it pushed) */
        if (ev->key.repeat) continue;
        down = ev->type == SDL_KEYDOWN;
        for (i = 0; i < sizeof(kKeys) / sizeof(kKeys[0]); i++) if (kKeys[i].sc == ev->key.keysym.scancode) break;
        if (down && logged < 24) {
            logged++;
            fprintf(stderr, "key: scancode %d (%s)%s\n", (int)ev->key.keysym.scancode, SDL_GetScancodeName(ev->key.keysym.scancode),
                    i < sizeof(kKeys) / sizeof(kKeys[0]) ? ", the game's" : "");
        }
        if (i == sizeof(kKeys) / sizeof(kKeys[0])) {
            if (ev->key.keysym.scancode == SDL_SCANCODE_ESCAPE) { sym_event(ev, MIYOO_KEY_MENU, down); return 1; }
            continue;
        }
        p = kKeys[i].player; b = kKeys[i].b;
        sHeld[p][b] = (unsigned char)down;
        if (down) sTap[p][b] = 1; else sDead[p][b] = 0;
        if (b == P_START) {
            const int chord = down && sHeld[!p][P_START] && !sChord, was = sChord;
            if (chord) { sChord = 1; sk_cancel(&sStart[0]); sk_cancel(&sStart[1]); sTap[0][P_START] = sTap[1][P_START] = 0; }
            if (sChord && !sHeld[0][P_START] && !sHeld[1][P_START]) sChord = 0;
            if (chord) { sym_event(ev, MIYOO_KEY_MENU, 1); return 1; }
            /* in a menu Start chooses as it is let go, so that the first of 1+2 chooses nothing */
            if (menu && !down && !was && !sDead[p][b]) { sym_event(ev, MIYOO_KEY_START, 1); return 1; }
            continue;
        }
        if (b == P_SELECT || menu) { sym_event(ev, kSym[b], down); return 1; }
    }
    test_keys();
    return 0;
}

/* the first-start and no-ROM screens; stopped from outside (SIGTERM), they get SDL_QUIT */
int pandory_wait_event(SDL_Event *ev) {
    extern int port_exit_asked(void);
    while (!pandory_poll_event(ev, 1)) {
        if (port_exit_asked()) { memset(ev, 0, sizeof(*ev)); ev->type = SDL_QUIT; return 1; }
        SDL_Delay(15);
    }
    return 1;
}

void pandory_input_reset(void) {
    memcpy(sDead, sHeld, sizeof(sDead));
    memset(sTap, 0, sizeof(sTap));
    sk_cancel(&sStart[0]); sk_cancel(&sStart[1]);
}

/* MENU > CONTROLS: a pressed button as the one it stands in for */
static int acts_as(int b) {
    if (b >= P_1 && b <= P_6) {
        const int sym = miyoo_remap_key(kSym[b]);
        int i;
        for (i = P_1; i <= P_6; i++) if (kSym[i] == sym) return i;
    }
    return b;
}

void pandory_pad(int p, HhPad *pad) {
    int k[P_N] = { 0 }, b, mag, x = 0, y = 0, start;
    uint16_t n = 0;
    extern void savestate_request_exit_save(void);
    sStartFor[p] = sHeld[p][P_START] && !sDead[p][P_START] && !sChord ? sStartFor[p] + 1 : 0;
    if (sStartFor[p] >= QUIT_HOLD && sTap[p][P_4]) { /* the button itself, whatever MENU > CONTROLS made of it */
        fprintf(stderr, "keys: Start + button 4: quit\n");
        sDead[p][P_4] = 1;
        savestate_request_exit_save();
    }
    for (b = 0; b < P_N; b++) {
        if (b != P_START && (sHeld[p][b] || sTap[p][b]) && !sDead[p][b]) k[acts_as(b)] = 1;
    }
    start = sk_step(&sStart[p], sHeld[p][P_START] || sTap[p][P_START]);
    memset(sTap[p], 0, sizeof(sTap[p]));
    mag = k[P_6] ? 40 : 80; /* as input.c's: 40 walks and tilts, never runs or smashes */
    if (k[P_UP]) y += mag;
    if (k[P_DOWN]) y -= mag;
    if (k[P_LEFT]) x -= mag;
    if (k[P_RIGHT]) x += mag;
    if (k[P_1]) n |= 0x8000;
    if (k[P_2]) n |= 0x4000;
    if (k[P_3]) {
        static const uint16_t turn[3] = { 0x0001, 0x0004, 0x0002 }; /* C-right, C-down, C-left */
        if (!sCWas[p]) sCOut[p] = k[P_6] ? turn[sCTurn[p]++ % 3] : 0x0008;
        n |= (uint16_t)sCOut[p];
    }
    sCWas[p] = k[P_3];
    if (k[P_4]) n |= 0x2000;
    if (k[P_5]) n |= 0x0010;
    if (start) n |= k[P_6] ? 0x0020 : 0x1000;
    pad->button = n;
    pad->stick_x = (int8_t)x;
    pad->stick_y = (int8_t)y;
}
#endif

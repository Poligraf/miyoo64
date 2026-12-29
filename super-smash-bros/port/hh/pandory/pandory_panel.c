/* pandory_panel.c: the kit's panel (miyoo_panel.h) on the Pandory DX: SDL 2.0.7, the GPU scales the 320x240 picture and the
 * 640x480 menus to the screen.
 *
 * The device shows nothing after a GL context has been released and taken again between frames; one hand-over at the start
 * works. So the main thread makes the window and the renderer, gives the context up once, and the picture thread below takes
 * it and keeps it: only that thread uploads, draws and presents, whichever thread hands a picture over. */
#if defined(PANDORY)
#include <SDL2/SDL.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "hh_game.h"
#include "handheld_menu.h"
#include "miyoo_panel.h"

#define MAXW 640
#define MAXH 480
static SDL_Window *sWin;
static SDL_Renderer *sRen;
static SDL_GLContext sGl;
static SDL_Surface *sMark;          /* what miyoo_panel_open returns: "the screen is open", never drawn on */
static SDL_mutex *sLock;
static SDL_cond *sCond;
static uint32_t sPic[MAXW * MAXH];  /* the picture handed over */
static int sPicW, sPicH;
static unsigned sAsked, sShown;     /* pictures to show, shown */
static int sState;                  /* the thread: 0 starting, 1 runs, 2 failed */
static int sQuit;
static SDL_Thread *sThread;

static void draw(SDL_Texture **tex) {
    const int t = sPicW > 320;      /* the game's and the menus' sizes, a texture each */
    static int tw[2], th[2];
    int ow = 640, oh = 480;
    SDL_Rect r;
    if (!tex[t] || tw[t] != sPicW || th[t] != sPicH) {
        if (tex[t]) SDL_DestroyTexture(tex[t]);
        tex[t] = SDL_CreateTexture(sRen, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, sPicW, sPicH);
        tw[t] = sPicW; th[t] = sPicH;
        if (!tex[t]) { fprintf(stderr, "screen: no texture: %s\n", SDL_GetError()); return; }
        SDL_SetTextureBlendMode(tex[t], SDL_BLENDMODE_NONE);
    }
    SDL_UpdateTexture(tex[t], NULL, sPic, sPicW * 4);
    SDL_GetRendererOutputSize(sRen, &ow, &oh);
    r.w = ow; r.h = oh;             /* 4:3, centred */
    if (ow * 3 > oh * 4) r.w = oh * 4 / 3; else r.h = ow * 3 / 4;
    r.x = (ow - r.w) / 2; r.y = (oh - r.h) / 2;
    SDL_RenderClear(sRen);
    SDL_RenderCopy(sRen, tex[t], NULL, &r);
}

static int picture_thread(void *arg) {
    SDL_Texture *tex[2] = { NULL, NULL };
    const int ok = !sGl || SDL_GL_MakeCurrent(sWin, sGl) == 0;
    (void)arg;
    if (!ok) fprintf(stderr, "screen: the picture thread got no GL context: %s\n", SDL_GetError());
    SDL_LockMutex(sLock);
    sState = ok ? 1 : 2;
    SDL_CondBroadcast(sCond);
    while (ok) {
        unsigned n;
        while (sShown == sAsked && !sQuit) SDL_CondWait(sCond, sLock);
        if (sQuit) break;
        n = sAsked;
        draw(tex);
        SDL_UnlockMutex(sLock);     /* the present waits for the screen: never with the lock */
        SDL_RenderPresent(sRen);
        SDL_LockMutex(sLock);
        sShown = n;
        SDL_CondBroadcast(sCond);
    }
    SDL_UnlockMutex(sLock);
    if (ok) { SDL_DestroyRenderer(sRen); sRen = NULL; } /* its textures and the GL context with it, on the thread that has them */
    return 0;
}

/* SDL_Quit (SDL/SDL.h maps it here): the window must not go while the picture thread has the GL context. */
void pandory_quit(void) {
    if (sThread) {
        SDL_LockMutex(sLock);
        sQuit = 1;
        SDL_CondBroadcast(sCond);
        SDL_UnlockMutex(sLock);
        SDL_WaitThread(sThread, NULL);
        sThread = NULL;
        sMark = NULL;               /* nothing is shown any more */
        SDL_DestroyWindow(sWin);
        sWin = NULL;
        fprintf(stderr, "screen: closed\n");
    }
    SDL_Quit();
}

SDL_Surface *miyoo_panel_open(void) {
    SDL_RendererInfo info;
    SDL_DisplayMode m;
    const char *e = getenv("SSB64_VSYNC");
    const int vs = !(e && e[0] == '0');
    int i;
    if (sMark) return sMark;
    memset(&info, 0, sizeof(info));
    memset(&m, 0, sizeof(m));
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_GetCurrentDisplayMode(0, &m);
    for (i = 0; i < 2 && !sRen; i++) {  /* the GPU, else software (tests without a screen) */
        sWin = SDL_CreateWindow("Super Smash Bros.", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 640, 480,
                                SDL_WINDOW_FULLSCREEN_DESKTOP | (i ? 0 : SDL_WINDOW_OPENGL));
        if (!sWin) { fprintf(stderr, "screen: no window%s: %s\n", i ? "" : " with OpenGL", SDL_GetError()); continue; }
        sRen = SDL_CreateRenderer(sWin, -1, i ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED | (vs ? SDL_RENDERER_PRESENTVSYNC : 0));
        if (!sRen) { fprintf(stderr, "screen: no renderer: %s\n", SDL_GetError()); SDL_DestroyWindow(sWin); sWin = NULL; }
    }
    if (!sRen) return NULL;
    SDL_GetRendererInfo(sRen, &info);
    fprintf(stderr, "Renderer: %s (%s%s), screen %dx%d at %d Hz (%s)\n", info.name ? info.name : "?",
            info.flags & SDL_RENDERER_ACCELERATED ? "accelerated" : "software", info.flags & SDL_RENDERER_PRESENTVSYNC ? ", vsync" : "",
            m.w, m.h, m.refresh_rate, SDL_GetCurrentVideoDriver());
    SDL_SetRenderDrawColor(sRen, 0, 0, 0, 255);
    sGl = i == 1 ? SDL_GL_GetCurrentContext() : NULL;
    if (sGl) SDL_GL_MakeCurrent(sWin, NULL); /* the one hand-over */
    sLock = SDL_CreateMutex();
    sCond = SDL_CreateCond();
    if (!sLock || !sCond || !(sThread = (SDL_CreateThread)(picture_thread, "picture", NULL))) { fprintf(stderr, "screen: no picture thread: %s\n", SDL_GetError()); return NULL; }
    SDL_LockMutex(sLock);
    while (!sState) SDL_CondWait(sCond, sLock);
    SDL_UnlockMutex(sLock);
    if (sState != 1) return NULL;
    sMark = SDL_CreateRGBSurface(0, 8, 8, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
    return sMark;
}
SDL_Surface *miyoo_panel_surface(void) { return sMark; }
int miyoo_panel_rotated(void) { return 0; }

static void hand_over(const uint32_t *src, int w, int h, int pitch) {
    int y;
    if (!sMark || !src || w <= 0 || h <= 0 || w > MAXW || h > MAXH) return;
    SDL_LockMutex(sLock);
    while (sShown != sAsked) SDL_CondWait(sCond, sLock); /* the one before is still being drawn */
    for (y = 0; y < h; y++) memcpy(sPic + y * w, (const uint8_t *)src + y * pitch, (size_t)w * 4);
    sPicW = w; sPicH = h;
    SDL_UnlockMutex(sLock);
}

void miyoo_panel_present32(uint32_t *src, int w, int h) {
    static SDL_Surface *wrap;       /* src as a surface, for the notice (SAVED SLOT 1, ...) */
    if (!wrap || wrap->pixels != src || wrap->w != w || wrap->h != h) {
        if (wrap) SDL_FreeSurface(wrap);
        wrap = SDL_CreateRGBSurfaceFrom(src, w, h, 32, w * 4, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
    }
    if (wrap) miyoo_menu_overlay(wrap);
    hand_over(src, w, h, w * 4);
}
/* shows the picture handed over; returns once it is up */
void miyoo_panel_flip(void) {
    unsigned want;
    if (!sMark) return;
    SDL_LockMutex(sLock);
    want = ++sAsked;
    SDL_CondBroadcast(sCond);
    while ((int)(sShown - want) < 0) SDL_CondWait(sCond, sLock);
    SDL_UnlockMutex(sLock);
}
void miyoo_panel_show_full(SDL_Surface *s) {
    if (!s || s->format->BitsPerPixel != 32) return;
    hand_over((const uint32_t *)s->pixels, s->w, s->h, s->pitch);
    miyoo_panel_flip();
}
/* the menus draw 640x480 over the doubled picture */
int miyoo_panel_backdrop_size(int *w, int *h) { (void)w; (void)h; return 0; }
int miyoo_panel_backdrop(uint32_t *dst, int w, int h, int pitch) { (void)dst; (void)w; (void)h; (void)pitch; return 0; }
void miyoo_panel_area(int w, int h, int *ox, int *oy, int *pw, int *ph) { (void)w; (void)h; *ox = *oy = 0; *pw = 640; *ph = 480; }

const char *miyoo_exe_dir(void) {
    static char dir[480];
    if (!dir[0]) {
        const ssize_t n = readlink("/proc/self/exe", dir, sizeof(dir) - 1);
        char *slash;
        dir[n > 0 ? n : 0] = 0;
        slash = strrchr(dir, '/');
        if (n <= 0 || !slash) snprintf(dir, sizeof(dir), "."); else *slash = 0;
    }
    return dir;
}
const char *miyoo_data_dir(void) {
    static char dir[512];
    if (!dir[0]) {
        const char *e = getenv(HH_ENV("DATA"));
        if (e && e[0]) snprintf(dir, sizeof(dir), "%s", e); else snprintf(dir, sizeof(dir), "%s/data", miyoo_exe_dir());
        mkdir(dir, 0777);
    }
    return dir;
}
const char *const miyoo_rom_roots[] = { "/media/usb0", "/media/sdcard", NULL };

static volatile sig_atomic_t *sTermFlag;
static void term_handler(int sig) { (void)sig; if (sTermFlag) *sTermFlag = 1; }
void miyoo_term_install(volatile sig_atomic_t *flag) {
    sTermFlag = flag;
    signal(SIGTERM, term_handler);
    signal(SIGHUP, term_handler);
}
#endif

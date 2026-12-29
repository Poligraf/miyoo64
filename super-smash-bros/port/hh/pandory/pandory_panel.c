/* pandory_panel.c: the kit's panel (miyoo_panel.h) on the Pandory DX: SDL 2.0.7, the GPU scales the 320x240 picture and the
 * 640x480 menus to the screen; nothing is resized on the CPU.
 *
 * The device shows nothing more once a GL context has been released, so the context never changes hands: the picture thread
 * below makes the window and the renderer, and only it uploads, draws, presents and closes them, whichever thread hands a
 * picture over.
 * SSB64_SCALE=integer|fit|stretch overrides the size on the screen. Tests: SSB64_WINDOW=<w>x<h> (a window of that size in place
 * of the full screen), SSB64_SHOT=<file.ppm> (what is on the window after each present; not with the device's GPU). */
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
static SDL_Rect sDst;               /* where the picture goes on the screen */
static int sWhole;                  /* the game's pixels are whole blocks there */
static SDL_Surface *sMark;          /* what miyoo_panel_open returns: "the screen is open", never drawn on */
static SDL_mutex *sLock;
static SDL_cond *sCond;
static uint32_t sPic[MAXW * MAXH];  /* the picture handed over */
static int sPicW, sPicH;
static unsigned sAsked, sShown;     /* pictures to show, shown */
static int sState;                  /* the thread: 0 starting, 1 runs, 2 failed */
static int sQuit;
static SDL_Thread *sThread;

/* SSB64_SCALE=integer: every pixel of the game a whole block, so with the N64's thin black border around it */
int pandory_whole_pixels(void) {
    static int on = -1;
    if (on < 0) { const char *e = getenv("SSB64_SCALE"); on = e && !strcmp(e, "integer"); }
    return on;
}

/* The game's 320x240 on a w x h screen: the largest whole factor; where that leaves the picture under 60% of the height, as
 * large as it goes at 4:3. The menus (640x480, drawn over the doubled picture) take the same place. */
static void place(int w, int h) {
    const char *e = getenv("SSB64_SCALE");
    const int n = w / 320 < h / 240 ? w / 320 : h / 240;
    char how[48];
    int fit = n < 1 || n * 240 * 10 < h * 6;
    if (e && !strcmp(e, "fit")) fit = 1;
    if (e && !strcmp(e, "integer") && n >= 1) fit = 0;
    sWhole = 0;
    if (e && !strcmp(e, "stretch")) {
        sDst.w = w; sDst.h = h;
        snprintf(how, sizeof(how), "stretched");
    } else if (fit) {
        if (w * 3 > h * 4) { sDst.h = h; sDst.w = h * 4 / 3; } else { sDst.w = w; sDst.h = w * 3 / 4; }
        snprintf(how, sizeof(how), sDst.h < 240 ? "not supported: shrunk to %.2fx" : "fit %.2fx", sDst.h / 240.0);
    } else {
        sDst.w = n * 320; sDst.h = n * 240;
        snprintf(how, sizeof(how), "integer %dx", n);
    }
    if (sDst.w % 320 == 0 && sDst.h % 240 == 0) sWhole = 1;
    sDst.x = (w - sDst.w) / 2; sDst.y = (h - sDst.h) / 2;
    fprintf(stderr, "display: %dx%d, game 320x240, %s (%dx%d)%s\n", w, h, how, sDst.w, sDst.h,
            pandory_whole_pixels() ? "" : ", filled by the 300x220 inside the N64's black border");
}

/* tests: the window's pixels as an image */
static void shot(const char *path) {
    static uint32_t px[1280 * 1024];
    int w = 0, h = 0, i;
    FILE *f;
    SDL_GetRendererOutputSize(sRen, &w, &h);
    if (w <= 0 || h <= 0 || w * h > (int)(sizeof(px) / sizeof(px[0]))) return;
    if (SDL_RenderReadPixels(sRen, NULL, SDL_PIXELFORMAT_ARGB8888, px, w * 4) != 0) return;
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < w * h; i++) { putc(px[i] >> 16 & 255, f); putc(px[i] >> 8 & 255, f); putc(px[i] & 255, f); }
    fclose(f);
}

static void draw(SDL_Texture **tex) {
    const int t = sPicW > 320 ? 2 : sPicW == 320; /* the N64's frame without its border, all of it, the menus: a texture each */
    static int tw[3], th[3];
    if (!tex[t] || tw[t] != sPicW || th[t] != sPicH) {
        if (tex[t]) SDL_DestroyTexture(tex[t]);
        /* SDL 2.0.7 takes a texture's filter when it is made: the game sharp (at 640x480 its 300x220 become 2 or 3 pixels each),
         * smooth only where the picture does not go in whole steps; the menus smooth unless whole */
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, sWhole && (t < 2 || (sDst.w % sPicW == 0 && sDst.h % sPicH == 0)) ? "0" : "1");
        tex[t] = SDL_CreateTexture(sRen, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, sPicW, sPicH);
        tw[t] = sPicW; th[t] = sPicH;
        if (!tex[t]) { fprintf(stderr, "screen: no texture: %s\n", SDL_GetError()); return; }
        SDL_SetTextureBlendMode(tex[t], SDL_BLENDMODE_NONE);
    }
    SDL_UpdateTexture(tex[t], NULL, sPic, sPicW * 4);
    SDL_RenderClear(sRen);
    SDL_RenderCopy(sRen, tex[t], NULL, &sDst);
}

/* the window and the renderer, on the picture thread */
static int open_screen(void) {
    SDL_RendererInfo info;
    SDL_DisplayMode m;
    const char *e = getenv("SSB64_VSYNC"), *win = getenv("SSB64_WINDOW");
    const int vs = !(e && e[0] == '0');
    int i, w = 640, h = 480, full = SDL_WINDOW_FULLSCREEN_DESKTOP;
    if (win && sscanf(win, "%dx%d", &w, &h) == 2) full = 0;
    memset(&info, 0, sizeof(info));
    memset(&m, 0, sizeof(m));
    SDL_GetCurrentDisplayMode(0, &m);
    for (i = 0; i < 2 && !sRen; i++) {  /* the GPU, else software (tests without a screen) */
        sWin = SDL_CreateWindow("Super Smash Bros.", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h, full | (i ? 0 : SDL_WINDOW_OPENGL));
        if (!sWin) { fprintf(stderr, "screen: no window%s: %s\n", i ? "" : " with OpenGL", SDL_GetError()); continue; }
        sRen = SDL_CreateRenderer(sWin, -1, i ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED | (vs ? SDL_RENDERER_PRESENTVSYNC : 0));
        if (!sRen) { fprintf(stderr, "screen: no renderer: %s\n", SDL_GetError()); SDL_DestroyWindow(sWin); sWin = NULL; }
    }
    if (!sRen) return 0;
    SDL_GetRendererInfo(sRen, &info);
    fprintf(stderr, "Renderer: %s (%s%s), screen %dx%d at %d Hz (%s)\n", info.name ? info.name : "?",
            info.flags & SDL_RENDERER_ACCELERATED ? "accelerated" : "software", info.flags & SDL_RENDERER_PRESENTVSYNC ? ", vsync" : "",
            m.w, m.h, m.refresh_rate, SDL_GetCurrentVideoDriver());
    w = 640; h = 480;
    SDL_GetRendererOutputSize(sRen, &w, &h);
    place(w, h);
    SDL_SetRenderDrawColor(sRen, 0, 0, 0, 255);
    return 1;
}

static int picture_thread(void *arg) {
    SDL_Texture *tex[3] = { NULL, NULL, NULL };
    const char *ppm = getenv("SSB64_SHOT");
    const int ok = open_screen();
    (void)arg;
    SDL_LockMutex(sLock);
    sState = ok ? 1 : 2;
    SDL_CondBroadcast(sCond);
    while (ok) {
        unsigned n;
        while (sShown == sAsked && !sQuit) SDL_CondWait(sCond, sLock);
        if (sQuit) break;
        n = sAsked;
        draw(tex);
        SDL_UnlockMutex(sLock);     /* the present may wait for the screen: never with the lock */
        if (ppm) shot(ppm);
        SDL_RenderPresent(sRen);
        SDL_LockMutex(sLock);
        sShown = n;
        SDL_CondBroadcast(sCond);
    }
    SDL_UnlockMutex(sLock);
    if (sRen) { SDL_DestroyRenderer(sRen); sRen = NULL; } /* its textures and the GL context with it */
    if (sWin) { SDL_DestroyWindow(sWin); sWin = NULL; }
    return 0;
}

/* SDL_Quit (SDL/SDL.h maps it here): the window goes on the picture thread, before SDL does. */
void pandory_quit(void) {
    if (sThread) {
        SDL_LockMutex(sLock);
        sQuit = 1;
        SDL_CondBroadcast(sCond);
        SDL_UnlockMutex(sLock);
        SDL_WaitThread(sThread, NULL);
        sThread = NULL;
        sMark = NULL;               /* nothing is shown any more */
        fprintf(stderr, "screen: closed\n");
    }
    SDL_Quit();
}

SDL_Surface *miyoo_panel_open(void) {
    if (sMark) return sMark;
    if (!sLock) sLock = SDL_CreateMutex();
    if (!sCond) sCond = SDL_CreateCond();
    if (!sLock || !sCond) return NULL;
    sState = 0; sQuit = 0; sAsked = sShown = 0;
    sThread = (SDL_CreateThread)(picture_thread, "picture", NULL);
    if (!sThread) { fprintf(stderr, "screen: no picture thread: %s\n", SDL_GetError()); return NULL; }
    SDL_LockMutex(sLock);
    while (!sState) SDL_CondWait(sCond, sLock);
    SDL_UnlockMutex(sLock);
    if (sState != 1) { SDL_WaitThread(sThread, NULL); sThread = NULL; return NULL; }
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

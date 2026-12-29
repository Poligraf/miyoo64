/* panel_test.c: the port's screen code (../pandory_panel.c) without the game.
 *   picture        one 320x240 test picture (scaling_test.sh looks at what is on the window)
 *   threads <n>    pictures from one thread and menu screens from another, under the game's present lock, then closed; for
 *                  ThreadSanitizer (thread_test.sh builds this for the PC) */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "miyoo_panel.h"
#include "../pandory.h"
void miyoo_menu_overlay(SDL_Surface *s) { (void)s; }
static uint32_t pic[320 * 240], menu[640 * 480];
static SDL_mutex *lock;
static int frames;
static int game(void *a) {
    int i;
    (void)a;
    for (i = 0; i < frames; i++) {
        SDL_LockMutex(lock);
        pic[i % (320 * 240)] = 0xFF000000u | (uint32_t)i;
        miyoo_panel_present32(pic, 320, 240);
        miyoo_panel_flip();
        SDL_UnlockMutex(lock);
    }
    return 0;
}
int main(int argc, char **argv) {
    int x, y;
    if (SDL_Init(SDL_INIT_VIDEO) != 0 || !miyoo_panel_open()) { printf("FAIL: no screen: %s\n", SDL_GetError()); return 1; }
    for (y = 0; y < 240; y++) for (x = 0; x < 320; x++)
        pic[y * 320 + x] = 0xFF000000u | (uint32_t)((x * 7 + y * 3) & 255) << 16 | (uint32_t)((x ^ y) & 255) << 8 | (uint32_t)((y * 5 + 40) & 255);
    if (argc > 2 && !strcmp(argv[1], "threads")) {
        SDL_Surface *s = SDL_CreateRGBSurfaceFrom(menu, 640, 480, 32, 640 * 4, 0xFF0000, 0xFF00, 0xFF, 0);
        SDL_Thread *t;
        int i;
        frames = atoi(argv[2]);
        lock = SDL_CreateMutex();
        t = SDL_CreateThread(game, "game", NULL);
        for (i = 0; i < frames / 10; i++) {
            SDL_LockMutex(lock);
            menu[i] = 0xFFFFFFFFu;
            miyoo_panel_show_full(s);
            SDL_UnlockMutex(lock);
            SDL_Delay(1);
        }
        SDL_WaitThread(t, NULL);
    } else {
        miyoo_panel_present32(pic, 320, 240);
        miyoo_panel_flip();
    }
    pandory_quit();
    puts("panel done");
    return 0;
}

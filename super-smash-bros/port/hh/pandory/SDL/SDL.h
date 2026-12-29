/* SDL/SDL.h for the Pandory DX build (PLAT=pandory): the handheld layer is written for SDL 1.2, the cabinet has SDL 2.0.7.
 * SDL 2 itself, the few SDL 1.2 names that layer uses, and the cabinet's keys as that layer's keys (pandory_input.c). */
#ifndef PANDORY_SDL12_NAMES_H
#define PANDORY_SDL12_NAMES_H
#include <SDL2/SDL.h>
#include "pandory.h"

/* the handheld's key numbers (miyoo_panel.h MIYOO_KEY_*); Space, Return and Escape are the same in both */
#define SDLK_UP 273
#define SDLK_DOWN 274
#define SDLK_RIGHT 275
#define SDLK_LEFT 276
#define SDLK_LCTRL 306

/* the menus' events: both players' keys, already translated */
#define SDL_PollEvent(e) pandory_poll_event(e, 1)
#define SDL_WaitEvent(e) pandory_wait_event(e)
extern void pandory_quit(void);
#define SDL_Quit pandory_quit
#define SDL_CreateThread(fn, data) (SDL_CreateThread)(fn, "present", data)
#endif

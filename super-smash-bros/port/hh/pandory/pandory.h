/* pandory.h: the Pandory DX cabinet (RK3128, SDL 2.0.7, 640x480): keys, both players' pads, the screen. */
#ifndef PANDORY_H
#define PANDORY_H
#include <stdint.h>

union SDL_Event;
struct SDL_AudioSpec;
struct HhPad;

/* The next event, with the cabinet's keys as the handheld's (menu = 1: a menu reads it, both players' keys drive it; 0: the
 * game does, and only the menu key and quit matter to it: the pads come from pandory_pad). 0: none. */
int pandory_poll_event(union SDL_Event *ev, int menu);
int pandory_wait_event(union SDL_Event *ev);
/* A menu closed: whatever is still held does nothing in the game until it is let go. */
void pandory_input_reset(void);
/* The game's controller read: player 0 or 1. Once a tick for each. */
void pandory_pad(int player, struct HhPad *pad);

/* SDL_Quit, with the screen closed by the thread that draws on it. */
void pandory_quit(void);

/* The end of a tick: waits for the display's next refresh (pandory_vblank.c). 1: the next tick starts now, *late_us after its
 * refresh. 0: the refresh cannot be used, the loop's own clock paces. */
int pandory_tick_wait(uint32_t *late_us);

/* SDL_OpenAudio with tries and a second choice of card. 0: open. */
int pandory_open_audio(struct SDL_AudioSpec *want, struct SDL_AudioSpec *have);
/* The game's own volume, 0..100 % (pandory_audio.c: 100, or <data>/volume.cfg once it was changed in the menu). */
int pandory_volume(void);
void pandory_volume_step(int dir);
void pandory_volume_save(void);
void pandory_volume_apply(int16_t *s, int n);
#endif

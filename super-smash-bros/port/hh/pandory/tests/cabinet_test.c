/* cabinet_test.c: the cabinet's keys through the real code (event queue, pads, menu, exit save), under qemu with SDL's dummy
 * video driver. Links every object of the game except main.o (make PLAT=pandory cabinet-test). Prints each change of the pads. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "gfx_rendering_api.h"
#include "gfx_window_manager_api.h"
#include "hh_input.h"
#include "savestate.h"
#include "romdata.h"
extern const char *port_save_path(const char *name);
#include "../pandory.h"
extern struct GfxWindowManagerAPI gfx_sdl;
extern struct GfxRenderingAPI gfx_soft_api;
void gfx_init(struct GfxWindowManagerAPI *wapi, struct GfxRenderingAPI *rapi, const char *name, bool fullscreen);
static int sTick, sExit;
void port_request_exit(void) { sExit = 1; printf("%4d exit asked\n", sTick); }
int port_exit_asked(void) { return sExit; }
int port_get_frame_count(void) { return sTick; }
void port_sim_load_stall(int n) { (void)n; }
void port_submit_display_list(void *dl) { (void)dl; }
int port_get_last_dl_defer_n(void) { return 1; }
int main(void) {
    HhPad was[2], p[2];
    const char *e = getenv("TEST_TICKS");
    const int n = e ? atoi(e) : 200;
    memset(was, 0, sizeof(was));
    setenv("SSB64_SLEEPSAVE", "0", 0); /* as main.c */
    gfx_init(&gfx_sdl, &gfx_soft_api, "test", false);
    if (getenv("TEST_RESUME")) { /* the auto save of the run before, in this process (needs romdata.bin; an all-zero one does) */
        char err[256];
        if (romdata_init(port_save_path(""), err, sizeof(err)) != 0) printf("romdata: %s\n", err);
        printf("fixed address: %d\n", romdata_at_fixed_address());
        savestate_boot_prompt();
    }
    for (sTick = 1; sTick <= n && !sExit; sTick++) {
        const uint32_t t0 = port_time_us();
        int i;
        savestate_check();
        gfx_sdl.handle_events();
        if (port_time_us() - t0 > 200000) printf("%4d menu was open\n", sTick);
        hh_input_read(&p[0]); pandory_pad(1, &p[1]);
        for (i = 0; i < 2; i++)
            if (memcmp(&p[i], &was[i], sizeof(p[i]))) { printf("%4d P%d %04x %4d %4d\n", sTick, i + 1, p[i].button, p[i].stick_x, p[i].stick_y); was[i] = p[i]; }
    }
    printf("end %d, volume %d\n", sTick, pandory_volume());
    port_exit(0);
    return 0;
}

# Super Smash Bros. on the Pandory DX

The Miyoo build of `super-smash-bros/` with this folder in place of its screen, keys, clock and sound card. Linaro GCC 6.3.1, the
cabinet's own SDL 2.0.7. What a player needs is in `dist/README.txt`.

## Build

Needs [pandorydx-toolchain](https://github.com/Poligraf/pandorydx-toolchain) in `/opt/pandorydx` (else `PDX=<path>`) and the SDL 2.0.7
headers as `$PDX/ports/.cache/inc207/SDL2/SDL.h` (else `SDL2_INC=<folder holding SDL2/>`). No ROM.

    sh build.sh                       # port/build/pandory/ssb64
    sh pgo.sh <folder>                # the packaged build, about 2 minutes: port/build/pandory-pgo-use/ssb64
    BIN=../../build/pandory-pgo-use/ssb64 sh package.sh <output folder>    # ssb64.zip

`pgo.sh` lets GCC watch real fights under `qemu-arm-static` and needs a folder with `romdata.bin`, which the game's first start makes
from your own ROM (`SSB64_ROM=<rom> SSB64_DATA=<folder>`). It draws the same pictures as the plain build, byte for byte.

## Files

| | |
|---|---|
| `pandory_panel.c` | the screen: one thread makes the window, draws and shows; the GPU scales 320x240 by whole numbers |
| `pandory_vblank.c` | the game's 60 ticks a second on the display's own refresh (59.5 Hz) |
| `pandory_input.c`, `pandory_startkey.h` | the cabinet's keys as two N64 pads and as the menus' keys; 1+2; Start + button 4 |
| `pandory_audio.c` | opening the sound card (tries again), the menu's volume |
| `SDL/SDL.h` | the kit's SDL 1.2 calls on SDL 2.0.7 |
| `dist/` | launcher, player's README, licences |

Threads: the game (logic, setting triangles up, core 2), its two helpers (cores 3 and 1: they draw the queued triangles, `tq` in
`hh/gfx/gfx_soft.c`, and bands of the stages' backdrops), the present thread (hands pictures over), the picture thread (GL), SDL's sound callback. The helpers draw the
same pixels as one core does: `tests/pictures_test.py <exe> <exe> <folder> 900 0,1,2,3,4,5,6,7,8 SSB64_THREADS=1`.

## Tests

All run on a PC; the ones marked * need `romdata.bin`.

    sh tests/buttons_test.sh          # make PLAT=pandory cabinet-test first; every key, menu, quit, under qemu, and broken builds
    DATA=<folder> sh tests/buttons_test.sh     # * also in a real two-player fight (make PLAT=pandory PROBE=1)
    sh tests/scaling_test.sh          # every screen size, pixel by pixel; MUTANT=1: must fail
    sh tests/thread_test.sh           # the screen thread under ThreadSanitizer, 50 starts and stops
    sh tests/queue_test.sh <exe before> <folder>   # * the triangle queue with dawdling helpers, and two broken builds
    sh tests/vblank_test.sh           # the pacing on a pretend display
    sh tests/launcher_test.sh         # the launcher on a pretend card, without a ROM
    (cd tests && gcc -w -I../../.. addrset_test.c -o ../../../build/addrset_test && ../../../build/addrset_test)   # address tables
    python3 -I tests/pictures_test.py <exe A> <exe B> <folder> [ticks] [stages] [SSB64_THREADS=1]    # * same pictures and sound

`SSB64_TESTKEYS="<tick>:<scancode>+,<tick>:<scancode>-"` presses keys; `SSB64_BENCH=<stage 0-8>` starts a fight of four computer players.

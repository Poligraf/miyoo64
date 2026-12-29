# Super Smash Bros. on the Pandory DX

    make -C port PLAT=pandory PDX_ROOT=<toolchain and device libraries> SDL2_INC=<folder holding SDL2/>
    make -C port PLAT=pandory cabinet-test      # hh/pandory/tests: keys and menu, under qemu

`build/pandory/ssb64`, stripped, is `pandory/ssb64/SmashBros`; the rest of the zip is in `dist/`. Controls and files: `dist/README.txt`.

- `SDL/SDL.h`: the SDL 1.2 calls of the kit on SDL 2.0.7. `pandory_panel.c`: the screen; one GL hand-over at the start.
- `pandory_input.c`, `pandory_startkey.h`: keys, both pads, 1+2. `pandory_audio.c`: volume.
- Tests: `SSB64_TESTKEYS="<poll>:<scancode>+,<poll>:<scancode>-"` presses keys; `SSB64_MENU_TEST=<dir>` writes the menus as images.

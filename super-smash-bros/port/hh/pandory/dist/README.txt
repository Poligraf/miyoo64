SUPER SMASH BROS. (N64) FOR THE PANDORY DX
==========================================
A native build of the game from its decompiled source, for one or two players.
This is a FIRST TEST BUILD: it has not been run on a cabinet yet.
No game data is included. You need your own ROM.

INSTALL
1. Copy the folders "pandory" and "roms_pandory" to the root of your card.
2. Put your ROM in  pandory/ssb64/  and name it  rom.z64
   It must be Super Smash Bros. (USA), 16 MB, not zipped.
   .z64, .v64 and .n64 all work, and so does another name.
   SHA-1 of the .z64: e2929e10fccc0aa84e5776227e798abc07cedabf
   The Japanese, European and Australian versions do not work.
3. Start "ssb64" from the scripts list.
The first start reads the ROM and writes data/romdata.bin (14 MB). Later
starts are quicker and do not need the ROM.

CONTROLS (both players)
  Stick           move; tap up to jump, push hard for smash attacks
  A   attack      (menus: choose)
  B   special     (menus: back)
  C   jump
  D   shield      (shield + stick: roll or dodge)
  E   grab / throw
  F   hold: half stick, for walking and tilt attacks
  F + Start       taunt
  F + C           character select: next costume colour (in a fight: jump)
  Start           start / pause
  1 + 2 together  the port's menu (Select does the same)
The two Start keys act a tenth of a second late, so that pressing both opens
the menu without pausing the game first.

THE MENU (1 + 2)
  RESUME, SAVE STATE, LOAD STATE, CONTROLS, VOLUME (left / right), EXIT GAME
  Stick to move, A chooses, B goes back, either player. EXIT GAME asks for a
  second A. CONTROLS changes the buttons for both players at once.
  EXIT GAME keeps your place: the next start asks RESUME or NEW GAME.

VOLUME
Starts at 10 percent, because the cabinet's own mixer can be at its maximum.
Change it under VOLUME in the menu; it is remembered.

FILES THE GAME MAKES
  ssb64.log        the log of the last start. If something is wrong, send it.
                   An empty file named "nolog" next to it stops it.
  data/            romdata.bin, your saves and save states, volume and
                   controls settings, console.log
Delete data/ to start from nothing (your saves go too).
Save states only work with the build that made them. After an update the old
ones are refused; the game's own save (unlocks, records) carries on.

SWITCHES (add before ./"$BIN_NAME" in roms_pandory/scripts/ssb64.sh)
  SSB64_VSYNC=0    do not wait for the screen
  SSB64_VOLUME=20  first volume, until it is changed in the menu

SPEED
The game itself runs at 60 steps a second. If the cabinet cannot draw every
picture it skips some and the game keeps its speed. Lines starting with PERF
in the log say how many were drawn.

CREDITS AND LICENCES
Handheld port and renderer: the Miyoo64 project (MIT). Decompilation:
VetriTheRetri/ssb-decomp-re and JRickey's port fork (no licence stated by
its authors). Parts from BattleShip and Starship (MIT). See licenses/.
Super Smash Bros. is Nintendo's / HAL Laboratory's; this is not theirs.
Built with Linaro GCC 6.3.1 for ARMv7 against the cabinet's SDL 2.0.7.

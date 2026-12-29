SUPER SMASH BROS. (N64) FOR THE PANDORY DX
==========================================
A native build of the game from its decompiled source, for one or two players.
Upstream: https://github.com/mr-finster/miyoo64 (super-smash-bros)
No game data is included. You need your own ROM.

INSTALL
1. Copy the folders "pandory" and "roms_pandory" to the root of your card.
2. Put your ROM in  pandory/ssb64/  and name it  rom.z64
   It must be Super Smash Bros. (USA), 16 MB, not zipped.
   .z64, .v64 and .n64 all work, and so does another name. Taken are:
     the cartridge   SHA-1 e2929e10fccc0aa84e5776227e798abc07cedabf
     the hotel one   SHA-1 a0aea7d219443209c6580a501601d3151c58d3ac (LodgeNet)
   The Japanese, European and Australian versions do not work.
3. Start "ssb64" from the scripts list.
The first start reads the ROM and writes data/romdata.bin (14 MB). Do not
switch off while the bar moves. Later starts do not need the ROM.

CONTROLS (both players)
  Stick           move; tap up to jump, push hard for smash attacks
  1 (A / K)   attack      (menus: choose)    1-6: the six buttons
  2 (B / L)   special     (menus: back)
  3 (C / M)   jump
  4 (D / N)   shield      (shield + stick: roll or dodge)
  5 (E / O)   grab / throw
  6 (F / P)   hold: half stick, for walking and tilt attacks
  6 + Start       taunt
  6 + 3           character select: next costume colour (in a fight: jump)
  Start           start / pause
  Start + 4       hold Start and press button 4: quit
  both Starts     together: the port's menu (Select does the same)
  1 + 2 + 4 + 5   while paused: end this fight (the game's own A+B+Z+R)
The Start buttons act a tenth of a second late, so that pressing both opens
the menu without pausing the game first.

THE MENU (both Starts)
  RESUME, SAVE STATE, LOAD STATE, CONTROLS, VOLUME (left / right), EXIT GAME
  Stick to move, 1 chooses, 2 goes back, either player. EXIT GAME asks for a
  second press. CONTROLS changes the buttons for both players at once.
  EXIT GAME and Start + 4 keep your place: the next start asks RESUME or NEW.

VOLUME
The cabinet's volume knob. VOLUME in the menu turns the game itself down; it
is remembered.

SCREEN
640x480 and 1280x720 (960x720 in the middle), filled by the game's picture
without the thin black border the N64 has around it. 1024x600 and 336x240
show it smaller, in whole steps. 384x224 is not supported (the picture would
have to shrink).

FILES THE GAME MAKES
  ssb64.log   only while an empty file named "debug" is in this folder: the log
              of the last start, with timing lines. If something is wrong, make
              that file, play until it happens again, and send the log.
  data/       romdata.bin, your saves and save states, volume and controls
Delete data/ to start from nothing (your saves go too).
Save states only work with the build that made them. After an update the old
ones are refused; the game's own save (unlocks, records) carries on.

SWITCHES (add before ./"$BIN_NAME" in roms_pandory/scripts/ssb64.sh)
  SSB64_SCALE=integer  every pixel exactly 2x2 (3x3), with the N64's border
  SSB64_SCALE=fit      as large as it goes, not in whole steps (or: stretch)
  SSB64_VBLANK=0       pace by a timer and not by the screen's refresh
  SSB64_FRAMESKIP=0    never leave a picture out (the game then runs slower when
                       the cabinet cannot keep up); 1-6: that many in a row at most.
                       The default is 3.
  SSB64_THREADS=1      draw on one processor core (2: two; as it is: three)
  SSB64_VOLUME=50      first volume, until it is changed in the menu

SPEED
The game itself runs at the screen's 60 steps a second. If the cabinet cannot
draw every picture it skips some (never more than 3 in a row) and the game
keeps its speed. Lines starting
with PERF in the log say how many were drawn.

CREDITS AND LICENCES
Handheld port and renderer: the Miyoo64 project (MIT). Decompilation:
VetriTheRetri/ssb-decomp-re and JRickey's port fork (no licence stated by
its authors). Parts from BattleShip and Starship (MIT). See licenses/.
Super Smash Bros. is Nintendo's / HAL Laboratory's; this is not theirs.
Built with Linaro GCC 6.3.1 for ARMv7 against the cabinet's SDL 2.0.7.

# Taito's F2 system

Taito's F2 (1989 to 1993): a 68000 at 12 MHz with 64 KB of work RAM, two layers of 8 x 8 tiles and one of text, sprites
that zoom, and a Z80 with a YM2610 for sound. The picture is 320 x 224 at 60.06 Hz. Boards of the family differ in their
chips; what is here is Gun Frontier's (1990), whose monitor stands on its side (`rotate = 270`).

`hardware = taitof2` in `game.cfg`. The build defines `SPELUNK_TAITOF2` and `SPELUNK_CAVE68K` (what the 68000 boards
share), and `Board` is `TaitoF2` (`machine/board.h`).

## What is where

| Piece | File |
|---|---|
| The board: memory map, the TC0510NIO (controls and switches), the frame and its interrupts, the chips' waits on the CPU, the state | machine/taitof2.h, taitof2.cpp |
| The picture: the TC0100SCN's layers, the TC0200OBJ's sprites, the TC0360PRI's priorities and blending, the TC0260DAR's colours | machine/taitof2_video.cpp |
| The sound: the Z80, the YM2610 (ymfm), the TC0140SYT between the two CPUs | machine/taitof2_sound.h, taitof2_sound.cpp |
| The 68000 and the Z80, interpreted and translated (as the other 68000 boards') | machine/m68k.*, machine/z80.*, tools/translate68k.sh, tools/translatez80.sh |
| The set: the program's pairs of ROMs, tiles, sprites, samples | runtime/romset_taitof2.cpp |
| What the game program does for this board | port/hw_taitof2.h |
| No window: runs, screenshots, hashes, RAM dumps, WAV, made-up play | port/headless_taitof2.cpp |

The memory map, the switches and the layers' places are MAME's (`src/mame/taito/taito_f2.cpp`, BSD-3,
`THIRD_PARTY_NOTICES.md`).

## The frame, and the board's slowdown

When things happen is taken from [MiSTer-devel's F2 core](https://github.com/MiSTer-devel/Arcade-TaitoF2_MiSTer) (Martin
Donlon; read for its facts, no code copied), not from MAME:

- The frame is 262 lines of 424 pixels at 6.6715 MHz: 60.056 Hz, 199,813.5 of the 68000's cycles.
- As the vertical blank starts, the 68000 has its level 5 interrupt and the sprite chip takes the bus of its RAM to work
  out where each sprite goes. It is done 614 microseconds on (about 7,370 cycles; MAME gives the second interrupt 500
  cycles after the first), and the 68000 has its level 6. A touch of the sprites' RAM before then waits for it.
- The sprite chip then reads its list, an entry every 19 microseconds, and the sprites it read are shown in the next
  frame. A game that writes its list late in the frame has some of it shown a frame later than the rest, as on the board.
- The layers are drawn as the beam passes, from what their RAM and registers hold then.
- The 68000 waits for the layers' RAM (one turn every 8 pixels), the sprites' (once a pixel, but for the first 36 of each
  256 ticks, as the chip reads an entry) and the palette's (a write, one cycle); CLR and Scc wait twice, as they
  read what they are about to write; its work RAM and its program do not make it
  wait.
- What zooming a sprite tile's rows leaves of the count goes on into the next tile drawn, whatever it is: a zoomed sprite
  can stand a line higher or lower for what was drawn before it.

This was compared with the core run in Verilator (its program ROM's own waits taken out, as they are the MiSTer's memory's
and not the board's), from power on into the first stage, with the same presses:

- The 68000's accesses to the layers' RAM, the sprites' and the palette, logged with the cycle each began and ended, in 21
  frames of the start-up and 19 of a busy fight: about 95 in 100 wait exactly as long here, and nearly all the rest one
  cycle more or less.
- The picture, every 50 frames from power on (the self-test, the title, the take-off, the first stage): the same, pixel for
  pixel, to the 1,250th; and to the 1,500th with the core's random number (0x107B2C) put in each frame. The game steps that
  number each time round the loop it waits for the next frame in, so it follows the cycles left over to the last few, which
  is less than the two clocks of a real board promise from one power-on to the next. Enemies go by it from the 1,269th.
- Work RAM at the end of each frame, with that number put in: the same to the 1,456th but for the tasks' stacks and timers.
- **Slowdown**, with a bomb let off at the 1,400th frame: the stage stands still in 61 of the next hundred frames on both, and
  in 51 of the hundred after. Each frame's work ends within about 60 cycles of the core's in most (350 in the worst looked
  at) of 199,813. At the 1,457th the runs part: the core has its sprites written less than 200 cycles before the blank, and
  here they are just late. At the 1,800th the stage is one line apart.

Later in the game, two players and the sound have not been compared with it.

The sound chip's own timing (its busy time, its FM channels' levels) is ymfm's and has not been compared with a board.
Not done: turning the picture over (the cabinet switch for a table), and the service mode's screens have not been looked at.

## Gun Frontier

`gunfront` (Gun & Frontier, World). `games/gunfront/src/gunfront.h` says how each place was found.

- **Free play:** the credits are 0x100093; Start puts one in.
- **Board settings:** the DIP switches, as MAME names them.
- **Start at stage** (six): the word 0x107B24, put there as the take-off that begins every game ends (0x0145BA), with the
  least rank the game gives that stage. The take-off is the same for every stage.
  7 there is the ending's: a game begun at it flies over what was left in the layers and stops on a white screen.
- **Straight to the boss:** bit 1 of 0x107B3D, set as a boss comes on. The third stage's battleship is part of the ground
  and sets nothing: it is on from distance 0x14A0 (0x10AEDC). The last stage is a boss from its beginning.
- **Out of harm:** what the hit test left on the ship is forgotten as the game goes to look at it, in the stages (0x01A884)
  and in the last stage's duel, which has its own code (0x01B60A). The ship does not blink.
- **Bombs never run out** keeps one whole bomb (a game begins with only parts of one); **Ships never run out** the ship
  after the one flown.
- **Hit boxes:** the hit test's own records (0x10833E on, 16 bytes each: a place, and how far it reaches each way). The
  ship is one point.

### Japhei's options

From Japhei's Gun Frontier PC, each off unless chosen (`games/gunfront/src/japhei.cpp`, in the menu under Game): **Respawn
in place** (the game's own way with a boss on, taken always; after the last ship the stage goes on for 600 frames, in which
Start carries on there), **Full power**, **Damage to enemies** (up to 8 times), **Faster shots** and **More from items**.

## Adding a game

Other F2 games need what their boards have besides this one's: the TC0280GRD or TC0430GRW (a turning layer), the
TC0480SCP (four layers), a second TC0100SCN, sprites whose codes are extended or banked, and their own memory maps.
`machine/taitof2.cpp` has one map today; the core named above has every board's.

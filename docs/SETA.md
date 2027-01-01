# Seta's 68000 board

Seta's older arcade hardware (1987 to 1995): a 68000 at 16 MHz with 64 KB of work RAM, two layers of 16 x 16 tiles (the
X1-012), a sprite chip (the X1-001 and X1-002) and the X1-010's sixteen voices, with no sound CPU. The picture is 384 dots
wide, 240 or 224 lines high, at 57.44 Hz. Boards of the family differ in their memory maps, interrupts and tiles; what is
here is Daioh's (Athena, 1993) and Mad Shark's (Allumer, 1993), whose monitors stand on their sides (`rotate = 270`). The
SSV, Seta's later board, is another ([SSV.md](SSV.md)).

`hardware = seta` in `game.cfg`, and `board = daioh` or `madshark` for the map. The build defines `SPELUNK_SETA` and
`SPELUNK_CAVE68K` (what the 68000 boards share), and `Board` is `Seta` (`machine/board.h`). `screen_height = 224` makes the
picture Mad Shark's.

## What is where

| Piece | File |
|---|---|
| The board: the two memory maps, controls and switches, the frame and its interrupts, Mad Shark's 8254 timer, the state | machine/seta.h, seta.cpp |
| The picture: the layers, the X1-001's columns and sprites, the colours | machine/seta_video.cpp |
| The sound: the X1-010, samples and waves | machine/seta_sound.h, seta_sound.cpp |
| The 68000, interpreted and translated (as the other 68000 boards') | machine/m68k.*, tools/translate68k.sh |
| The set: the program's pair of ROMs, tiles, sprites, samples | runtime/romset_seta.cpp |
| What the game program does for this board | port/hw_seta.h |
| No window: runs, screenshots, hashes, RAM dumps, WAV, made-up play | port/headless_seta.cpp |

The memory maps, the switches and the chips' formats are MAME's (`src/mame/seta/seta.cpp`, `x1_001.cpp`, `x1_012.cpp`,
`src/devices/sound/x1_010.cpp`, BSD-3, `THIRD_PARTY_NOTICES.md`). Mad Shark's tiles have 6 bits a pixel, from two ROMs
(`tiles`, `tiles_low`); its sprite ROM's halves are the other way round from Daioh's, which the loader sees to.

## The frame

When things happen is taken from [Arcade-Seta_MiSTer](https://github.com/ppriest/Arcade-Seta_MiSTer) (Paul Priest; read for
its facts, no code copied), not from MAME:

- The frame is 272 lines of 512 dots at 8 MHz: 57.4449 Hz, 278,528 of the 68000's cycles. A board with the same chips was
  measured at it (Caliber 50, by Guru), and Daioh's at 57.42.
- The layers' memory and registers are taken as the vertical blank starts (line 248, Mad Shark's 240), and the sprites'
  list 5 lines before the count of lines wraps, about 19 lines into the blank. A list written in the first lines of the
  blank, as Mad Shark writes its, is in the very next picture.
- Daioh has its interrupts at line 240 (level 1) and line 112 (level 2, in which it writes its sprites and scroll), each
  over as the 68000 takes it. Mad Shark has line 240 (level 2) and its timer (level 4, its music's), each held until the
  game says it has it.
- The timer's interrupt comes when the count ends, also where the game started the count a moment before (the CPU's run is ended
  there: M68K::StopAt), and the 68000 stops exactly at one due soon after a step of the frame, translated code too.
- The program's memory, the work RAM and the chips are given no waits of their own.

**Not compared with the core running, or with a board.** The core is not checked against a board either, as its README
says, and what waits it has are its own memory's. The 68000's own times are those measured on fx68k (docs/SLOWDOWN.md).

Not done: turning the picture over (the cabinet switch for a table) is not offered; the service mode's screens have not been
looked at.

The games look for the test switch only as they start, Mad Shark after its RAM check, and it is a DIP switch. So F2 and the
menu's Test menu start the board again with it on for 20 seconds, and Reset game leaves. The settings are on the launcher (the
game's page, Board).

## The games

`games/<id>/src/<id>.h` says how each place was found. In both:

- **Free play:** the attract show looks for the coin itself, so Start puts one in and is pressed again for the player until
  the game has taken it.
- **Board settings:** the DIP switches, as MAME names them, and each board's jumper.
- **Hit boxes:** the records the game's own hit tests read, the player's shots and the enemies that are only shot at
  included. They are drawn with the picture made from them: Mad Shark's a frame on, Daioh's three.
- **Touch movement 1:1**, **Ships** and **Bombs never run out**.

### Daioh

`daioh`. Six buttons on its panel: a shot and a bomb of each of three kinds. The toolkit's games have four: the shots are
the first three, and the fourth is the bomb of the shot last held (hold a shot and press it for both together, as the
panel's pairs do). The jumper for the Japanese panel, one shot and one bomb with the kinds taken up as items, is the
setting **Buttons** on the Board page. The phone's Auto shot holds one of the three, its top button going to the next
(`touch_auto_shot_top = Switch Laser|Missile`), and Fingers only the same from a touch beside the picture; with the
Japanese panel its shots and its bomb are the panel's two (`Game::touchButtons`).

- **Start at stage** (fourteen: seven, and the same again, harder): the word 0x10754A, put there at a game's start
  (0x00ADFA).
- **Straight to the boss:** how far the stage has gone by (0x1075CE), against the place its script plays the boss's tune.
  The seventh stage is a boss from its beginning.
- **Out of harm:** what may touch a ship is not tested against them (0x00A6E2).
- Its input shows four frames after it is read, on the board as here: the program makes its list a frame ahead and turns
  to it in the middle of the next. Run-ahead takes frames off that.

### Mad Shark

`madshark`. Two buttons.

- **Start at round** (seven): the word 0x205E9A, put there at a game's start (0x00602A).
- **Straight to the boss:** how far the ground has gone by (0x201D08), against the place its script plays the boss's tune.
- **Out of harm:** the makers' own switch (0x201CAC), which the program sets as the board starts. Its companion, a choice of
  weapon with a third button the board does not have, is left alone: the third button is not wired.

### Respawn in place, by Japhei

On the Mods tab, off unless chosen (`games/madshark/src/respawn.cpp`, `games/daioh/src/respawn.cpp`): a ship lost, or a game
continued, goes on where it is and not from the last checkpoint. It is Japhei's, from their own ports of the two games. Both
games have the way for it already, for two players; Japhei's places in the program send a player alone that way too. In Mad
Shark the new ship also comes in as far across as the last one was. The attract show's demonstration is as the board has it.

## Adding a game

Most of the family's other games have maps, interrupts, tile sizes or colour lookups of their own: `Map` in `machine/seta.h`
has the two there are, and `machine/seta.cpp` reads and writes by it. MAME's `seta.cpp` has the others'.

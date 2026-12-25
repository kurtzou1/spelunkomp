# Seibu's board with the COP

The board of Raiden II (Seibu Kaihatsu, 1993) and Raiden DX (1994): one NEC V30 at 16 MHz, 128 KB of RAM, Seibu's "COP", which does the game's
sums and copies its memory, the SEI252's sprites, three scrolling layers of 16 x 16 tiles and a text layer of 8 x 8 ones, and
a Z80 at 3.58 MHz with a Yamaha YM2151 and two OKI M6295s for sound. The picture is 320 x 240 at 55.49 Hz, on a monitor on
its side.

It is a hardware family of its own: `hardware = seibucop` and `board = seibucop` in game.cfg. The build defines
`SPELUNK_SEIBUCOP`, and `Board` is `SeibuCop` (machine/board.h). **There is no translated code**: the V30 is interpreted
(machine/v30.*, [SEIBUV30.md](SEIBUV30.md)), so a game here has no work/ folder and no translator step. The games are
Raiden II (`raiden2`, MAME's set 1, the one Fabtek sold) and Raiden DX (`raidendx`, the one sold in the UK).

## What is where

| Piece | File |
|---|---|
| The V30, shared with the two-V30 board | machine/v30.h, v30.cpp, v30_times.h |
| The board: the memory map, the registers, the controls, the frame and its interrupt | machine/seibucop.* |
| The COP: what each command, copy and sort does | machine/seibucop_ops.cpp |
| The picture, drawn a line at a time | machine/seibucop_video.cpp |
| The sound side, shared with the two-V30 board (`Kind::Ym2151`) | machine/seibuv30_sound.* |
| The set, and the sprites' unscrambling | runtime/romset_seibucop.cpp |
| What the game program does, and the runner with no window, shared with the two-V30 board | port/hw_seibuv30.h, port/headless_seibuv30.cpp |

## The COP

The game writes up to seven addresses to registers 0 to 6 (04A0 to 04AC the high words, 04C0 to 04CC the low) and a command to
0500: the thing at register 0 moved, aimed, turned, or its box tested against the one of register 1. Copies are begun at
06FC (the layers and the colours to the picture, a fade of the colours), sorts at 06FE, and a word written to 06DE puts a
thing's sprite in the list if it is on the screen. machine/seibucop_ops.cpp says what each does. In 20,000 frames of play and
through every stage, no command came that it does not have.

The angles are worked out in whole numbers, and not with the machine's arctangent, so two players online (on different
systems) get the same. The sines and square roots are the machine's: the results are cut to whole numbers, and no sine of these
256 angles lies near enough to one for a last place to matter, but at the four quarter turns, where they are exact.

## Raiden DX's board

It is the same board with a few things moved, and `seibucop_dx = 1` in game.cfg says so (`SeibuCop::dx`):

- 2 MB of program, in four ROMs that each have a byte of every four. 30000 to FFFFF is always there; 20000 to 2FFFF is one of
  sixteen banks of the first ROMs' second megabyte, chosen by the top four bits of register 0470, whose bits 4 and 5 choose the
  front layer's tiles.
- Raiden II's own bank register (06CA) is not used, and 04D0 to 04D7 are plain memory.
- The picture's registers at 0610 and at 0620 change places.
- A third button (bit 6 of each player's controls): a faster shot, for as long as it is held.

## The clocks, and what is not known of the speed

- The V30's clocks are the chip's ([SEIBUV30.md](SEIBUV30.md)), at 16 MHz. Its RAM and ROM are taken to add no waits.
- The frame is 288,354 of them: the board's syncs were measured at 55.4859 Hz and 15.5586 kHz (the times MAME's raiden2.cpp
  gives).
- **How long the COP takes is not known, and here it takes no time.** Nothing published has it from a board: MAME gives it
  none, and the FPGA cores of August 2026 (MiSTer-devel's and spacestate1's Arcade-Raiden2_MiSTer) stop the CPU while it works,
  but for as long as their own logic needs, which neither says is the board's.
- So this is the board's speed at its quickest. In play the game waits for the next frame for 56 to 71% of its time (Raiden II's
  parts 3 and 8, Raiden DX's 3, made-up play), and is hardly ever late. A board that slows down in a busy scene would do so
  where this does not.
  A recording of a board, with its controls or its attract show, is what would settle it.

### The V30 against the FPGA core

2026-12-24: the CPU board of MiSTer-devel's Arcade-Raiden2_MiSTer (August 2026) run in Verilator beside the port, with the same
program, controls and random numbers (`tools/reference/raiden2`; its V30 is the one of [SEIBUV30.md](SEIBUV30.md)). The time its COP
takes was left out, as it is the core's own: 5,800 clocks in a usual frame, 13,300 at most, of 288,354.

- Three scenes of 2,200 frames from power-on, 1,500 of them made-up play (Raiden II's parts 3 and 8, Raiden DX's 3): the sprites
  are handed over in the same frames, and within 29 clocks of the core's. Both miss the same ones.
- So the V30 keeps the core's time on these games too, and what the COP takes is the one thing not known here.
- What is shown was the same until 483 frames on (Raiden II) and beyond, then came apart: the core's COP has its sines from a
  table, so the last bits of an object's speed differ from the port's, which are worked out as MAME does. Which is the chip's is
  not known.
- The core takes some interrupts twice, as Raiden's does; that was put right in the copy that was run.

## The features

`games/raiden2/src/raiden2.h` and `games/raidendx/src/raidendx.h` have each address and how it was found. These are Raiden II's;
what Raiden DX has otherwise is after them.

- **Free play**: the board's own, its coinage switches read as set.
- **Straight to the title**: `title_frame = 1040`.
- **The board's settings**: difficulty, lives, extra lives and demonstration sound, on its switches.
- **Start at stage** (8) and **Straight to the boss**: the part of the game is put in after a new game's routine puts 0 in. The
  boss is its tune (sound command 801A), read in the Z80's record of the third music channel.
- **Out of harm**: the game has a test of its own for a ship that nothing can hurt but that can still pick things up; the
  ship's usual test is passed on to it.
- **Bombs and ships never run out**, **Hit boxes** (the lists the game gives the COP; a bullet is a single dot) and the score by
  stage.
- **Scores kept**: every ranking (one player's and two's; in Raiden DX, those of each mission) from one launch to the next
  (`score_table`, runtime/score_table.h).
- **Side art**: the title and the two fighters, without the text layer (`layers`: port/hw_seibuv30.h's LayerArt).
- **Touch movement 1:1** (Android).

Raiden DX:

- **Straight to the title**: `title_frame = 340`.
- **The board's settings**: difficulty, lives and demonstration sound. Switches 5 and 6 of SW2, Raiden II's extra lives, are "not
  used" in the manual, and only move an extra life from 90,000,000 points to 93,000,000, so they are left out.
- **Start at stage** (15): mission Alpha, Bravo's five stages, Charlie's eight and Charlie's extra stage. Alpha is one long level
  and is offered from its beginning alone: its colours come from the level's own course, and are wrong when it is begun further on.
- **Straight to the boss**: the boss's tune is 1A (the extra stage's 16). Alpha's boss comes 12 minutes in, so the way there may take
  42,000 frames (`Facts::bossTrip` of runtime/shmup.h), and about a minute; the others take 8,000 to 12,000.

## What is not done

- The COP's times, above.
- The SEI252's limit on the sprites of a line is not known, and there is none here.
- Which colours are half seen through is MAME's list, found by eye: no ROM has it.
- The sound chips' levels against each other are MAME's.
- The other sets of Raiden II and of Raiden DX are not taken.

## Checks

    ./build/raiden2/spelunk-headless --game games/raiden2/game.cfg --roms ../cv1k-roms --frames 3000 --shot 1040:a.png
    ... --system 850:5:4 --system 900:5:0x10     (a coin, then Start 1)
    ... --features free_play,start_stage=3,out_of_harm --boxes --system 850:5:0x10 --auto 7:1000
    ... --hash-log FILE                          (two runs' logs must match)
    SPELUNK_WATCH=9ED0-9F0D ...                  (each write to player 1's record)
    GAME=raiden2 PRESS=4700 tools/lag.sh ROMS    (at its usual frame the ship is lost)
    GAME=raidendx PRESS=6700 tools/lag.sh ROMS   (and SET=6600 tools/check_tools.sh: before that it asks for the mission)

The runner says at its end how many sprite lists the game gave (one a frame when it keeps up) and how many commands the COP
did not know. Headless, on a Mac mini M4: 600 to 850 frames a second in play (the board's 55).

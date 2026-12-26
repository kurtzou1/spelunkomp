# Seibu's two-V30 board

The board of Raiden (Seibu Kaihatsu, 1990): two NEC V30s at 10 MHz, a Z80 at 3.58 MHz with a Yamaha YM3812 and an OKI
M6295 for sound, two scrolling layers of 16 x 16 tiles, a text layer of 8 x 8 ones and 16 x 16 sprites. The picture is
256 x 224 at 59.64 Hz, on a monitor on its side.

It is a hardware family of its own: `hardware = seibuv30` and `board = seibuv30` in game.cfg. The build defines
`SPELUNK_SEIBUV30`, and `Board` is `SeibuV30` (machine/board.h). **There is no translated code**: the V30s are interpreted
(machine/v30.*), so a game here has no work/ folder and no translator step. The one game is Raiden (`raiden`, MAME's
World set 1).

## What is where

| Piece | File |
|---|---|
| The V30 (an interpreter), with its queue and bus | machine/v30.h, v30.cpp; its clocks, v30_times.h |
| The board: the two CPUs' memory maps, the switches and controls, the frame and its interrupts | machine/seibuv30.* |
| The picture: the layers, the text and the sprites, drawn a line at a time | machine/seibuv30_video.cpp |
| The sound side: the Z80 and its scrambled program, the link to the main CPU, the coins, the YM3812, the OKI | machine/seibuv30_sound.* |
| The set | runtime/romset_seibuv30.cpp |
| What the game program does for this board | port/hw_seibuv30.h |
| No window: runs, screenshots, hashes, RAM dumps, WAV, watches | port/headless_seibuv30.cpp |
| The V30 against recordings of the chip | tools/v30test |

## The clocks

Every instruction takes the clocks a real V30 takes, with its queue of six bytes and its bus: `tools/v30test/run.sh FOLDER`
runs the core against nuV30's recordings of a uPD70116C-8 (167,800 of them, 341 forms). Of those, 99.72% leave the registers,
flags and memory the chip does, 98.75% take exactly its clocks, and 99.16% have every read and write begin on its clock.
What differs: the bit field instructions (EXT, INS), the packed decimal strings (0F 20, 22, 26), PREPARE with a level, and an
interrupt that comes in the middle of some instructions.

The two CPUs share 4 KB of RAM. The main one runs, and the sub one is brought up to the moment of each access the main one
makes there, so each sees the other's writes in their order. A repeated string instruction is stopped at that moment too
and gone on with afterwards: the game copies its lists of objects through that RAM, one CPU a few lines behind the other,
and a copy run whole would overtake the one it follows (the collisions are then tested against old places: found with
the hit boxes). `run.sh FOLDER -p` runs the recordings with every repeat stopped at every word: the same results and clocks.

The frame is 262 lines of 640 CPU clocks (59.64 Hz), with 38 blank; both CPUs have their interrupt as the blank begins, and the
sprites are copied for the picture then. That one copy, and not two, is what puts the game's ground objects on the
ground: the places the game gives them agree with the layers' in 97% of the frames measured, and in half with a frame
more or less.

## Measured against the FPGA core

2026-12-24: the two CPU boards of rmonic79's Arcade-Raiden_MiSTer (v1.8, commit 28cd62a) run in Verilator with the same program
and the same controls as the port, and the RAM of both kept each frame. Its V30 is Martin Donlon's `ucore`, made from the
chip's microcode and checked against real ones. `tools/reference/raiden`: `build.sh` makes it, `sim.cpp` says how it is run,
`compare.py` compares.

- **The CPUs keep time with the core's.** In stage 1 (1,900 frames from power-on, 1,200 of them made-up play), each of the 864
  orders the main CPU gives the sub one is the same, and within 42 clocks of the core's (a frame is 167,680).
- **Frames the game skips.** Neither side ever runs out of time: the main CPU is done after 49 to 64% of a frame (stages 1, 3, 5
  and 8), 79% at most. But the program locks its frame's work out for moments (0428) while it changes its lists, and an
  interrupt that lands in one skips that frame. Which frames depends on the last few clocks, so from the first one on the two sides
  are apart, in stages 3, 5 and 8 here. How often is what compares: the core 10 in 5,200 frames (0.19%), the port 83 in
  51,960 (0.16%). At the changes of a screen, too, a load can begin a frame earlier or later.
- **What it found.** The port's V30 had no clocks for most registers of INC, DEC, PUSH, POP and MOV of an immediate, as the
  recordings hold one register of each: MOV of a word took 12 for 4. Put right, and `tests/v30_times_test.cpp` watches for it.
  It moved the time the main CPU is done by about 1% of a frame.
- **Changed in the core** (in the copy `build.sh` makes): its bus adapter now and then misses the V30's interrupt acknowledge, and
  takes the same interrupt twice.
- **Not measured:** a board. The core's RAM adds no waits either, so whether the real one's does is still not known. The sound
  link was the port's own on both sides, and the picture was not compared.

## The features

`games/raiden/src/raiden.h` has each address and how it was found.

- **Free play**: the board's own, its coinage switches read as set. The attract show says PUSH 1P START.
- **Straight to the title**: `title_frame = 420`.
- **The board's settings**: difficulty, lives, extra lives, continue and demonstration sound, on its switches.
- **Start at stage** (8) and **Straight to the boss**: the part of the game is put in as a new game's routine puts 0 in. The
  sixth stage begins in space: the landing on the carrier before it is the end of the fifth. The boss is its tune
  (sound command 8415), read in the Z80's record of the third music channel.
- **Out of harm**: the sub CPU's two tests of a ship passed over; what it picks up is another test.
- **Bombs and ships never run out**, **Hit boxes** (the sub CPU's lists as it tests them, every other frame) and the
  score by stage.
- **Scores kept**: the two rankings (one player's and two's) from one launch to the next (`score_table`, runtime/score_table.h).
- **Side art**: the title, and the Hall of Aces' fighter without the ranking over it (`layers`: port/hw_seibuv30.h's LayerArt).
- **Touch movement 1:1** (Android).

## What is not done

- No recording of a board has been compared for the slowdown (only the FPGA core, above): the RAM is taken to add no waits.
- The sound chips' levels against each other are MAME's.
- The other sets (Raiden's other regions, whose programs are scrambled differently) are not taken.
- Raiden II and Raiden DX are on a later board (one V30 and Seibu's COP): [SEIBUCOP.md](SEIBUCOP.md).

## Checks

    ./build/raiden/spelunk-headless --game games/raiden/game.cfg --roms ../cv1k-roms --frames 3000 --shot 420:a.png
    ... --system 700:5:4 --system 760:5:0x10     (a coin, then Start 1)
    ... --features free_play,start_stage=3,out_of_harm --boxes --system 760:5:0x10 --press 900:9000:0x10
    ... --hash-log FILE                          (two runs' logs must match)
    SPELUNK_WATCH=0B83-0BA8 ...                  (each write to player 1's record)

Headless, interpreted, on a Mac mini M4: 700 to 1,000 frames a second in play (the board's 60).

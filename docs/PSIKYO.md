# Psikyo's 68EC020 boards

The boards of Psikyo's first games (1993 to 1996): a 68EC020 at 16 MHz with 128 KB of work RAM, two layers of 16 x 16
tiles, up to 768 sprites of 1 x 1 to 8 x 8 tiles that shrink to about half, and a Z80 with a Yamaha chip for sound. The
frame is 59.92 Hz, 320 x 224, on a monitor on its side (`rotate = 270`) but for Tengai's.

`hardware = psikyo` in game.cfg, and `board` says which of the three:

| `board` | Games | Z80 | Sound chip | Apart from that |
|---|---|---|---|---|
| `sh201b` | Samurai Aces (1993) | 4 MHz | YM2610 at 8 MHz | coins at C00008; no tile banks |
| `sh302c` | Gunbird (1994) | 8 MHz | YM2610 at 8 MHz | a tile bank bit in each layer's control word |
| `sh404` | Strikers 1945 (1995), Tengai (1996) | 8 MHz | YMF278B at 33.87 MHz | a PIC holds the tile banks, and a table Strikers 1945 asks it for |

Strikers 1945 is here in two programs: the World one (`s1945`) and the Japanese one (`s1945j`). Their work RAM is the same;
some of the code, and what the PIC answers, is not. The Japanese one has no use for the region jumpers, and its code for a
continue takes another way from the fifth stage on (00631A; read, not played). The pilots' pictures after the first loop,
and what chooses them (the word at FE2BE8: 0 with the medals, 1 without, 2 after a continue), are the same in both.

(Battle K-Road, on SH302C too, is a fighting game: not here.)

The build defines `SPELUNK_CAVE68K` (what every 68000 board here shares), `SPELUNK_PSIKYO` and `SPELUNK_M68020`, and
`Board` is `Psikyo` (machine/board.h).

## What is where

| Piece | File |
|---|---|
| The 68EC020: the 68000's core with `is020` set, its own instructions, operands and times | machine/m68k.*, machine/m68k_020.cpp |
| The same for translated code: the decoder's extra forms, the same table of times | tools/m68k/m68k020.py |
| The memory map, the ports, the PIC's answers, the frame and its interrupt | machine/psikyo.* |
| The layers and sprites (the software model) | machine/psikyo_video.cpp |
| The Z80, its latch and the YM2610 or YMF278B | machine/psikyo_sound.* |
| The set, with the DIP switches | runtime/romset_psikyo.cpp |
| What the game program does for this board | port/hw_psikyo.h |
| No window: runs, pictures, hashes, recordings for the translator, WAV | port/headless_psikyo.cpp |

The PIC is not run: what it answers is written out, as MAME has it.

## The test menu

The games look for the test switch once, after the RAM check at power-on, and it is a DIP switch: SW2's eighth (bit 7 of
C00005; Samurai Aces at 06B984, Gunbird at 015DFA). The JAMMA edge's test line is not what opens it. So F2 and the menu's Test
menu start the board again with that switch on for five seconds, and Reset game leaves. The menu has only checks (monitor,
I/O, sound): the settings are the DIP switches, on the launcher (the game's page, Board).

## Is it the board's speed?

Not measured. The 68EC020's times are the MC68020 User's Manual's cache-case tables: every instruction is taken to be in
the CPU's 256-byte cache, with memory that answers with no wait. What an instruction cache miss, the overlap of one
instruction with the next and the board's memory cost is not modelled, so in a busy scene the port may be quicker than a
board. There is no FPGA core of these boards to compare with, and no board has been filmed yet.

## Compared with MAME

Each game's attract show was run in MAME 0.289 and in the port, and the same frames compared. Most are the same pixel
for pixel, but a scene can begin a frame or so sooner or later than in MAME, which then shows in what blinks or is
random after it. MAME is a reference here for what the board draws, not for its speed.

## The training features

Each game has its own (games/<id>/src); its header has every place and how it was found.

- **Start at stage**: any stage of both loops (7 each in Samurai Aces, Gunbird and Tengai, 8 in Strikers 1945). The
  games shuffle their first three or four stages at the start of a game, so "Stage 2" is the second the game plays,
  whichever that is.
- **Straight to the boss**: the trip ends at the boss's tune (Gunbird, Strikers 1945), at a boss in the game's list of
  enemies (Samurai Aces) or at a boss's own hit boxes (Tengai). Gunbird and Strikers 1945 keep what they heard in a byte
  of work RAM the game leaves alone, so a saved state or a rollback keeps it.
- **Out of harm, Bombs and Ships never run out**: the game's own hit test told no, or its count of safe frames held;
  its bombs and its ships.
- **Hit boxes**: what the games' own tests compare: the ship, the enemies' bullets, the enemies that hurt the ship by
  touch, those only the shots hurt (ground targets), and the player's shots.

## The checks

- `m68k-test`: 27 of its cases are the 68EC020's.
- `GAME=gunbird tools/check68k.sh ROMS 5000 --auto 1` (and the other three): translated code against the interpreter, a
  block at a time, then frame by frame.

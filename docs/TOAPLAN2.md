# Toaplan's second board

The board of Toaplan's later games (from Truxton II, 1992), which Raizing (Eighting) built its own shooting games on
too, from Mahou Daisakusen in 1993: a 68000 at 16 MHz with 64 KB of work RAM, the GP9001 video chip (three tile
layers of 16 x 16 tiles and up to 256 sprites, 2,048 colours), and on Raizing's boards a text layer of 8 x 8 tiles
and a Z80 for sound with a YM2151 and an OKI MSM6295. Its frame, as the Raizing FPGA core makes it, is 263 lines of
432 pixels at 6.75 MHz (64 microseconds a line): 59.41 Hz.

The toolkit's fourth hardware, and its first not from Cave: `hardware = toaplan2` in game.cfg, with `board =` for the
game's memory map (`bgaregga`, `sstriker`, `kingdmgp`, `batrider`, `bbakraid`, `batsugun`, `vfive`, `truxton2`, `fixeight`, `dogyuun`). The build defines `SPELUNK_CAVE68K` (everything that is the 68000's is
shared) and `SPELUNK_TOAPLAN2`, and `Board` is `Toaplan2` (machine/board.h). The game program's loop
(port/main.cpp) gets what is the board's own from port/hw_toaplan2.h. Issue #240 is the plan: Battle Garegga first,
then Armed Police Batrider and Battle Bakraid, then Mahou Daisakusen, Shippu Mahou Daisakusen and Truxton II, the
games whose sound is on a V25 (Batsugun, Dogyuun, V-Five, Fix Eight) after them.

## What is where

| Piece | File |
|---|---|
| The board: memory map, inputs and DIP switches, interrupts, the frame, the line counter | machine/toaplan2.* |
| The GP9001: its memory and registers through the indirect port, sprites, layers, priorities, the text layer, the picture (the software model) | machine/gp9001.* |
| The sound side: the Z80, its latch from the 68000, the YM2151, the OKI paged as an NMK112 pages it (Sorcer Striker's and Kingdom Grandprix's: no latch, the YM2151 at 3.375 MHz, the OKI at 1 MHz) | machine/cave_z80.* (`Kind::Garegga`, `Kind::Mahoudai`), machine/okim6295.*, third_party/ymfm* |
| Batsugun's board: its memory map, the second GP9001 and the two chips' pictures mixed; V-Five's (one GP9001, 10 MHz) and Dogyuun's (two GP9001s, first over second, 12.5 MHz, scrambled V25) | machine/toaplan2_batsugun.cpp |
| Truxton II's board: its memory map, RAM text tile graphics, and direct YM2151 + OKI | machine/toaplan2_truxton2.cpp |
| FixEight's board: its memory map, RAM text tile graphics, scrambled V25 (`ts001turbo`), and 93C46 EEPROM | machine/toaplan2_fixeight.cpp |
| The NEC V25 (Batsugun's and V-Five's sound CPU): the V20's instructions, its internal RAM and registers, its clock divider, the secure mode's scrambled opcodes | machine/v25.*, machine/toaplan_v25.h (MAME's tables: third_party/toaplan_v25_tables.h), tools/v25test |
| The set: program halves, tiles (four planes from four ROMs), text, sound | runtime/romset_toaplan2.cpp |
| The picture on the GPU: the GP9001's sprites, tile layers and text layer drawn by the GPU (Batsugun's and Dogyuun's two chips mixed before the palette), turned and stretched | port/gpu_gp9001.*, port/shaders/sprites_gp9001.*, port/shaders/compose_gp9001.frag, port/shaders/palette_gp9001.frag, port/shaders/screen_tp2.frag |
| No window: runs, screenshots, hashes, entries, DIP switches (`--dips A:B:C`) | port/headless_toaplan2.cpp |

## Battle Garegga

- **The 68000's code** translates as every 68000 game's does (tools/translate68k.sh, then tools/check68k.sh: the
  check passes over 7,000 frames of the recipe's play). Garegga calls through line 1010 and line 1111 exceptions
  (vectors 10 and 11): their handlers are places to start from, and the translator takes the exceptions directly.
- **The Z80's code** below 8000 is translated (tools/translatez80.sh); its bank, above, is interpreted (about 9% of
  its cycles). Hashes and sound are the same as with the Z80 interpreted.
- **Free play** puts a coin in for the player at Start (arcade::CoinAtStart): a credit written to its memory alone
  leaves the title at "insert coin".
- **The training features from the game's facts**, all five (docs/TRAINING.md has how each was found): Start at
  stage at all seven stages, Straight to the boss, Out of harm, Bombs and Ships never run out, Hit boxes. Its
  rankings are kept (`scores.bin`), and its side art is the title and the ship select.
- **The board's settings** are its DIP switches (`dip B:low-high` in game.cfg's board options: bank 0 is SW1, 1 SW2,
  2 SW3 and the region jumper). A new board's region is Japan.

## The board's timing, against the FPGA core

No real board's refresh rate or slowdown has been measured that we know of, so the reference is psomashekar's
Raizing_FPGA (its `garegga` core, which runs Garegga, Sorcer Striker and Kingdom Grandprix), simulated with Verilator
from its own Verilog, its 68000 (fx68k) and SDRAM included. The port has the core's timing:

- 263 lines a frame; the 68000's interrupt as the vertical blank starts (line 239, pixel 319); the line counter at 21C03C read from the beam, its vsync bit set on line 0 only and its hsync bit never
  (the core leaves the video's sync positions unconnected: an oversight of the core's, which Garegga's waits notice).
- A byte from the 68000 to the Z80 (600000) holds the 68000's bus cycle until the Z80 acknowledges it (its write to
  E00C): 1,500 cycles and more at times. Without that wait the port ran ahead of the core by that much in busy frames.

Garegga, from one input script (a coin, Start, the shot held, the stick moving, a bomb now and then; infinite lives,
the region Europe), RAM hashed every frame on both sides (2026-12-16):

- **Dropped frames** (vertical blanks in which the game's loop counter at 0x100028 did not move), frames 3,700 to
  20,600: 327 in the core, 327 in the port, every one the same frame.
- **RAM**: all 64 KB the same on all but 260 of the 20,600 frames; none of those stretches lasts more than 4 frames,
  and the state is the same again after each.

What the core does not have is the board's own wait states (its 68000 runs without them, as MAME's does): the
slowdown is the core's, to the frame, not yet a real board's.

The sprites' clock budget is a guess: 432 * 262 chip clocks a frame (8 a list entry, 32 an 8 x 8 piece), after which the
rest of the list is not drawn. `spelunk-headless` can override it and report what each frame hits with
`SPELUNK_GP9001_SPRITE_CLOCKS=N` (an unsigned 32-bit decimal or `0x` hex value): it draws with `N` clocks a frame on
both GP9001s where a board has two (Batsugun, Batsugunsp and Dogyuun) and prints each frame's counts.
`SPELUNK_GP9001_SPRITE_STATS=1` (only the value `1` turns it on) prints the same counts with the default budget. The
line has `frame`, `sprites` (entries that began), `truncated` (sprites cut short), `not_started` (enabled entries never
reached), `pieces_dropped` (8 x 8 pieces of started sprites not drawn), and `sprite_clocks` (clocks charged, of the
budget); on the two-chip boards a second line with `chip2` after `frame` gives the second chip's counts. Both variables
are off by default; unset, the picture, hashes and save states are unchanged.

## Sorcer Striker and Kingdom Grandprix

Raizing's first two games on the board (`board = sstriker`, `board = kingdmgp`; MAME's Mahou Daisakusen and Shippu
Mahou Daisakusen), as the Raizing FPGA core runs them, where it differs from Battle Garegga's. Their training
feature is Hit boxes (runtime/raizing_boxes.h: the two test hits the same way; docs/TRAINING.md has the places).

- **Sound**: no latch from the 68000; the two talk through the Z80's RAM alone. The Z80's interrupt is the YM2151's
  timers. The YM2151 runs at 3.375 MHz (27 / 32 of the Z80's clock: the sound side counts time in 27ths of a Z80 cycle)
  and the Z80 waits while it is busy, 64 of its clocks after each value written. The OKI runs at 1 MHz and sees its
  ROM whole; Kingdom Grandprix's is 512 KB, a 256 KB half picked by bit 4 of the coin counters' byte (21C01D).
- **The interrupt** is down as soon as the 68000 takes it (Garegga's waits for its register 0E or 0F write).
- **The video chip's status** at 30000C answers with the last word read from the chip's memory (the core's own status
  line, 1 while the interrupt waits, is behind it and never seen); the game waits on its bit 0.
- **Sorcer Striker's sprites** are drawn a priority higher, as the core draws them (15 wraps to 0).
- **The program** of Sorcer Striker is one 16-bit ROM, each word's low byte first; Kingdom Grandprix's is two halves.
- **The regions**: Sorcer Striker's jumpers start at Japan with the FBI logo off; Kingdom Grandprix's at Europe, as
  its text ROM is the English one (Japan's is Shippu Mahou Daisakusen's set).
- **The code**: both translate as Garegga's does (tools/check68k.sh passes over 7,000 frames; the Z80's below 8000).

## Armed Police Batrider

Raizing's 1998 game (`board = batrider`), as the Raizing FPGA core's own Batrider core runs it (cores/batrider), with
its USA program, the one the core's MRA loads (the MRA also patches the program to boot as the Special Version and to
start at the lowest rank: the port does not, nor does the sim it is compared with). Its board differs from Garegga's:

- **Work RAM at 200000**, 64 KB. The text layer, its line selects and scrolls and the palette are not the 68000's to
  write: the board copies them from the first 0x3400 bytes of work RAM when the game writes 500082 (each frame), and
  the 68000 is off the bus while it does (0x1A00 words, 3,381 of its cycles: M68K::accessWait, so translated code
  counts it too). The text layer's tiles are RAM as well, copied once at power on (500080).
- **The tiles in banks**: 16 banks of 32,768 8 x 8 tiles, eight of them chosen at 5000C0 to 5000CF; a tile number's
  top three bits say which of the eight. The core fetches with the banks as they are when it draws.
- **The video chip's registers in the other order** (400000 the scroll data, 4 the register, 8 and A the data, C the
  address); a read of the data does not move the address on, and any other read answers the last word read.
- **The sound side**: a Z80 at 5.33 MHz, the YM2151 and two OKIs (3.2 MHz), each OKI paged by the NMK112 with its
  table, all on the Z80's ports. The 68000 writes two latches (500020, 500022), each raising the Z80's NMI and holding
  the 68000 until the Z80 answers at port 46 (for 500020, only when the byte written is 55, as the core has it); the Z80
  writes two answers back and raises the 68000's interrupt (level 4) through port 44, which the 68000 clears at 500026.
  The blank's interrupt is level 2; any acknowledgement clears both. The mix is the core's: the YM2151 and each OKI's
  14 bits alike.
- **Against the FPGA core**: the core's Batrider core under Verilator over 12,000 frames of the recipe's play (coin,
  start, the course and team picked, stage 1 to 3 with the ship invulnerable): the port's work RAM is identical on
  11,727 frames; the 273 others are 244 short stretches that heal, the longest the six frames after power on and none
  after them over five. As for Sorcer Striker, the sim's frame n is the port's n-1, the port's input 2 frames earlier.
- **The checks**: tools/check68k.sh passes over 7,000 frames of the recipe's play (143 million blocks compared); the
  Z80's code below 8000 is translated. The block check now adds a board's own holds (the latch waits: M68K::boardHeld)
  to the translated block's time: without that, a block whose write the board held differed in its time, and the
block check stopped there.

- **The training features** (games/batrider/src): Start at stage at all seven (the script's first stage command, as
  Garegga's, moved on to the chosen stage's: the attract show's demonstration, which plays the same script, is left
  alone), Out of harm (the board's own invulnerability switch as the game reads it, 20F9FE, given back when the feature
  is turned off), Bombs never run out (held at 3: the game's most is 4), Ships never run out, Straight to the boss and Hit boxes. The game's
  lives are its team's pilots: a pilot lost is marked in the team's word and the next flies, and after the last the
  game is over. Ships never run out is a hook where a pilot is lost (02FA5E): when it was the team's last, the whole
  team flies again. Straight to the boss's cue is the name at the top of the picture (203E66): the game writes the
  boss's there as it arrives (CONFRICT where M.CITY was), so a boss is on while it is not the stage's own. The stage
  command begins each boss's part of the script as well, so Start at stage leaves it alone once the first round has
  begun (Facts::firstStageByte). The hit boxes are the game's own tests' (009398 on,
  Garegga's compare with records of its own sizes, runtime/batrider_boxes.h): the ship's boxes (the bullets meet any;
  an enemy's body only the first), the enemies', the bullets' and the three lists of player 1's shots.

## Battle Bakraid

Eighting's 1999 game (`board = bbakraid`), the Unlimited Version with its USA program, as the Raizing FPGA core's own
Bakraid core runs it (cores/bakraid). Its board is Batrider's (work RAM at 200000, the text layer and palette copied
from RAM, the tile banks) with:

- **Its own ports**: the Z80's answers at 500011 and 500013, the 68000's latches at 500015 and 500017, the EEPROM and
  the Z80's bus request at 500018 (read) and 50001F (write), the Z80's interrupt cleared at 50001C.
- **The interrupts on the next lines down**: the blank's is level 1, the Z80's level 2 (both at once, 3).
- **A YMZ280B for all its sound** (machine/ymz280b.h, Cave's chip), on the Z80's ports 80 and 81, its samples three
  ROMs of 4 MB. The Z80 (5.33 MHz) has 16 KB of RAM, its program unbanked to BFFF, and an interrupt every 12,000 of
  its cycles, held until it is taken.
- **The 68000 held until the Z80 answers**: a latch write raises the NMI; the 68000's bus cycle is held while neither
  answer has come since the latches were written, until the Z80 writes one (port 40 or 42), as the core's two
  acknowledge flags have it.
- **A 93C66 EEPROM**, 512 bytes, the game's settings and high scores (machine/eeprom93c46.h, now either size). It
  starts as the set's `eeprom-bbakraid-new.bin` (the core's MRA loads the same bytes) and is kept in the saves folder
  as eeprom.bin.

- **The training features** (games/bbakraid/src), as Batrider's from the same kind of code at other places: Start at
  stage at its eight maps (FOREST to EMPIRE: past the first two, the course's route and the player choose the order,
  so a map is begun with the round it has in the script's order), Out of harm (20F328), Bombs never run out, Ships never
  run out (the hook where a pilot is lost, 030970: the game flies the first pilot not lost, so the team is given
  back only when the last left is lost), Straight to the boss (the name shown, 203E72, as Batrider's) and Hit boxes (the four lists of player 1's shots).

The text layer's tiles are RAM here too. The game copies its font from ROM to RAM with each word's bytes swapped, so
the tiles read a word's low byte first; until this they read the high byte first, and Batrider's text was garbled
the same way.

- **Against the FPGA core**: the core's Bakraid core under Verilator over 12,000 frames of the recipe's play (coin,
  start, the course and team picked, the shot held and the ship moving, invulnerable): the port's work RAM is
  identical on 11,895 of the 11,999 frames compared, the last 6,299 without a break; the 104 others are 34 short
  stretches that heal: frames 2 to 26 and 35 after power on, then none over 16 frames. Those differ in a word or a few bytes the game is writing as
  the frame ends (a palette fill one word apart, part of the object list), a few instructions apart, and the next
  frames agree again. As for Batrider, the sim's frame n is the port's n-1, the port's input 2 frames earlier. The
  reference was changed twice from the core as it is, each to what a real board does:
  - **The EEPROM's wiring** (the sim's copy of JT9346.v): for the 8-bit chip, the core declares its data wires inside
    a generate branch, and under Verilator they connected to nothing, so the EEPROM loaded empty.
  - **The Z80 reading its ROM with no wait**: the core keeps the Z80's program in SDRAM, shared with the 68000's
    program and the samples, and its Z80 waited on about 9% of its clock cycles; booting, its RAM test ran 5 frames
    longer, and the 68000 waits for the Z80's answer, so the whole game ran 5 frames late. A real board's Z80 reads an
    EPROM and never waits: the sim reads it from block RAM.

  The hash leaves out the YMZ280B's sample checksums of the boot test (on the screen and in work RAM): the core's chip
  cannot read its ROM back (a read gives its status or 0); the real chip can, and the port's does.

## Batsugun

Toaplan's 1993 game (`board = batsugun`), its newer program (MAME's `batsugun`), the first of the games whose sound
is on a V25. No FPGA core of it can be a reference: the only one (the MiSTer Batsugun core) was written from MAME's
driver, as its notes say, so its timing is that driver's guess. The board's frame is the shared one above (the
Raizing core's 263 lines).

- **Two GP9001s**: the second at 500000 (the score bar is among its sprites), the first at
  300000, its blank's interrupt the 68000's (cleared by its register 0E or 0F). Their pictures are mixed per pixel as
  MAME's driver mixes them (the second's where the first's is clear, or where the first's palette bank is higher).
- **The V25 for sound** (machine/v25.*: the V20's instructions, checked against the SingleStepTests suite, all
  3,125,000 cases; the V25's internal RAM, registers and clock divider; its macro service, DMA and serial port are not
  made, and Batsugun uses none), on a 16 MHz crystal. The 68000 copies the V25's program into the 32 KB of RAM they
  share (210000, the odd bytes) and lets it run through bit 5 of 20001D. It plays the YM2151 (3.375 MHz) and an OKI
  (4 MHz, 132 to a sample), and passes the DIP switches to the 68000 through that RAM (21F004 to 21F008).
- **The training features** (games/batsugun/src): free play (a credit, then Start pressed again until the title takes
  it), Start at stage (stages 2 to 5: the stage word, 1013AA, set as a game begins from the player select, D2E0;
  stage 1's palettes, 2F580, faded in too, and the score bar, 1013F0, shown, which a game played that far has from
  stage 1), Straight to the boss (the stage's progress, 1013A0, reaching where the game brings its boss on, 88AA),
  Out of harm (the board's own invulnerability switch, SW2's bit 6, on as the game reads it each frame at 0844), Bombs
  never run out (101415; 101408 until 2026-12-18, which is the ship's box's reach: it never refilled them) and Ships never run out (10139B), and Hit boxes: the ships, the bullets (a point each), the
  enemies (bit 6: they hit the ship; bit 5: the shots hurt them) and the shots, as the game tests them (3A59E). The
  game's own stage select (the invulnerability switch on, player 2's buttons held) leaves both out.
- **Checked**: the translated program against the interpreter over 7,000 frames of the recipe's play (coin, start,
  the shot held and the ship moving, invulnerable); each stage's start and its boss reached, on pictures.
- **The Special Version** (games/batsugunsp, MAME's `batsugunsp`, 1994): the same board and ROMs but the program, which
  is another build of the same code. Its routines and tables moved (new game D644, a stage begins 89A4, the stage's
  palettes 89D6 and stage 1's list 2FA96, the boss table 8B12; the switches' copy is still 0844), each found by the
  original's bytes around it, found once in the Special program; its RAM is the original's, checked in play (the
  credits, ships, bombs, stage, mode and progress, and the hit boxes' lists). Its ship's box is smaller (its reaches
  0100, 0300, 0180, 0180 against the original's 0180, 0400, 0300, 0300). Checked as the original is: 7,000 frames,
  translated == interpreted.

## V-Five

Toaplan's 1993 game (`board = vfive`, MAME's `vfive`: the Japanese release of Grind Stormer), on its TP-027 board.
As with Batsugun there is no FPGA core to be a reference (none of the board exists that was not written from MAME's
driver), so the board is as MAME's vfive.cpp describes it, read as documentation.

- **Batsugun's board, smaller**: one GP9001 (nothing at 500000), 16 KB of work RAM, the V25's reset on bit 4 of
  20001D, and for sound a YM2151 alone (no OKI). The 68000 and the V25 run at 10 MHz (20 MHz halved), so the frame is
  168,320 of the 68000's cycles (`lineCycles`: 640 a line). The frame is the shared one, 263 lines; MAME's driver has
  262 and says that was measured on a board, which is not checked here.
- **The V25's secure mode** (machine/v25.*, `SetDecryption`): Toaplan's V25s ran their program with its opcodes
  scrambled. In the secure mode (where the chip starts, and where each interrupt and register bank switch puts it
  back) each byte fetched as an opcode or a prefix is looked up in the chip's table; operands and the second byte of
  a 0F instruction are not. BRKS (F1) enters the mode, BRKN (63) leaves it, as MAME's v25 has it. V-Five's table is
  MAME's `nitro` table (third_party/toaplan_v25_tables.h, as MAME publishes it).
- **The training features** (games/vfive/src): free play (a coin at Start: a credit alone does not wake the attract
  show; Start is pressed again until the title, after its wipe, takes the credit), Start at stage (stages 2 to 6: the
  stage word 100644 and the stage's scroll from the game's table at 42E4 set as a game begins at B9C, and 10064C set as
  the game has it after the first stage, so the stage begins as after a ship lost, from its own scenery and with its
  tune, not the first stage's fly-in), Straight to the boss (10211A, the scroll held for the boss at the table at 533E;
  stage 5's boss is after a section of its own, at its scroll's 13A8: 10212A's bit 14), Out of harm (the game's own
  invulnerability, 10214E, which SW2's bit 6 sets: set after the main loop has read the switch, at 5DE, so player 2's
  Start does not pause the game as the switch makes it), Bombs never run out (100659: 3, as each ship has) and Ships
  never run out (10063B), and Hit boxes: the ship, the bullets (a point each), the enemies (bit 14: they hit the ship;
  bit 13: the shots hurt them) and the shots, as the game tests them (1F532).
- **Checked**: the translated program against the interpreter over 7,000 frames of the recipe's play; each stage's
  start and its boss reached, on pictures; free play from the attract show and from the title.
- **Respawn in place** (games/vfive/src/respawn.cpp, by Japhei, from their port of Grind Stormer; the Mods tab, off
  unless chosen): a ship lost, or a game continued, goes on where it is instead of from the last checkpoint. Japhei's
  places in Grind Stormer's program, found again in V-Five's (the same code, moved; its RAM 6 bytes lower from 1005DC
  on). At a death's end (2C74), with ships left (10063A), the player's task is set up again (21E2) instead of the
  restart, the ship blinks out of harm for 128 frames (10060F) and "player down" (102122) is cleared; with none, the
  game over as ever. A continue (0DA2) takes GAME OVER, CONTINUE?, the count and CREDIT off (5898 at 1056 and 1182),
  sets the state to playing (1005DC: 4), lets the stage's task (100012 bit 6) go on and starts the player's (6038,
  task 2) and sets the ship up the same way. The music plays on: the sounds a death (2B48), the game over (0FBC) and the
  countdown (0CCA, 0CF6) stop are kept. A routine a step needs is called with its return at the instruction after the
  hook, hooked too (2C7C, 0DA6, 0DAA, 0DAE, 0DB4): reached only that way while the feature is on, and each asks what
  its first hook asked. The attract show's demonstration (state 5) is left alone. Two players take turns on this board
  (1005DE bit 6): with it on, each plays on until a game over not continued, and then the other's turn begins from
  their own last place, as on the board. Checked: off, the same work RAM as the board alone over a play with deaths
  and a continue; on, that play translated and interpreted alike, and block by block; the attract show alike on and
  off; from each stage's start 40,000 frames of dying and continuing (43 to 77 ships lost, 14 to 25 continues) with no
  trip back to a checkpoint (off: 20 to 27); two players; online, two copies alike through rollbacks.

## Truxton II

Toaplan's 1992 game (`board = truxton2`, MAME's `truxton2`: Tatsujin Oh), on its TP-024 board. As with Batsugun and
V-Five there is no FPGA core to be a reference, so the board is as MAME's truxton2.cpp describes it, read as
documentation.

- **No sound CPU**: the 68000 at 16 MHz drives the YM2151 (3.375 MHz) at 700015/700017 and the OKI MSM6295 (4 MHz,
  pin 7 low) at 700011 directly (`CaveZ80::Kind::Truxton2`). The 68000's program ROM (`tp024_1.bin`) is big-endian
  (`program_be = 1` in game.cfg).
- **One GP9001 and a RAM text layer**: the GP9001 is at 200000 (interrupt level 2, cleared by register 0E or 0F),
  palette at 300000, text tilemap/line-select/line-scroll at 400000, and 1,024 8 x 8 text tiles in 64 KB of RAM at
  500000 (two 4-bit pixels in each word's low byte; `textDx = 0x1D5`). The board's frame is the shared 263 lines
  (MAME's driver has 262).
- **The training features** (games/truxton2/src): free play (a coin at Start), Start at stage (all six stages, setting
  the new game's starting scroll `0xC(a5)` at 023096 to each stage's checkpoint from 000C7A: 0, 0x1C0000, 0x380000,
  0x540000, 0x700000, 0x8C0000), Straight to the boss (the scroll reaching each stage's boss range from the music table
  at 000C46), Out of harm (clearing the ship's hit bit at 0017D4 so SW2 bit 6's pause and infinite bombs side effects
  stay off), Bombs never run out (10042D: 3) and Ships never run out (100429: kept at 2), and Hit boxes: read at the
  game's own hit test (025792) for ships, enemy bullets, enemies (body vs ground), player shots, and bombs.
- **Respawn in place** (games/truxton2/src/respawn.cpp, by Japhei; the Mods tab, off unless chosen): a ship lost, or a
  game continued, goes on where it is instead of from the last checkpoint. The game has the way for it already, for
  two players: while the other flies, a ship lost is given back at once. Hooks send a player alone that way too
  (023212, 02328E), and a continue (02343E) by the same way in place of the restart (state 0C), with the countdown's
  text and what of it still waits to be drawn (1004DE, 1004B6, 100452) taken off, the score drawn again and the stage's
  tune asked for by the scroll (000C46). The attract show is left alone. Checked: off, the same work RAM as the board
  alone on every frame of a play with deaths and continues; on, that play translated and interpreted alike, and from
  each stage's start 30,000 to 45,000 frames of dying again and again with no trip back to a checkpoint (the scroll
  goes back only where the game's bosses loop it).
- **Checked**: the translated program against the interpreter over 7,000 frames of the recipe's play; attract show
  against MAME; all six stage starts and boss trips on pictures; free play from the title and attract show; hits
  explained by the boxes read at 025792.

## FixEight

Toaplan's 1992 run-and-gun (`board = fixeight`, MAME's `fixeight`, Europe), on its TP-026 board. As with Batsugun,
V-Five and Truxton II there is no FPGA core to be a reference, so the board is as MAME's fixeight.cpp describes it,
read as documentation.

- **One GP9001, RAM text tiles, and a scrambled V25**: 68000 at 16 MHz with 16 KB of work RAM, GP9001 at 300000 (VINT
  level 4), palette at 400000, text tilemap at 500000, 64 KB RAM text tile graphics at 600000 (`textDx = 0x1D5`, as
  Truxton II), line counter at 800000 (with horizontal-blank `hsync` enabled for its boot RAM check), and V25 reset on
  bit 3 of 700001. The V25 runs at 16 MHz with MAME's `ts001turbo` opcode table, driving YM2151 (3.375 MHz) at
  0000A/0000B, OKI MSM6295 (1 MHz, pin 7 high) at 0000C, and a 93C46 16-bit EEPROM (`fixeight.nv`, kept as `eeprom.bin`
  in saves) on port P0 (bits 4–6 CS/CLK/DI, bit 7 DO).
- **The training features** (games/fixeight/src): free play (a coin at Start), Start at stage (all seven stages, setting
  `10067E`/`100680` at new game 001EC8), Straight to the boss (starts at each stage's pre-boss checkpoint area in
  `10067C` and walks/shoots into the boss arena until `100686` reaches the boss trigger row from 009240), Out of harm
  (clearing the player hit bit at 0124EA and each frame), Bombs never run out (`100677`: 3) and Ships never run out
  (`100671`: kept at 2), and Hit boxes: read at the game's own hit test (011F2E) for players, enemy bullets, enemies,
  and player shots.
- **Checked**: the translated program against the interpreter over 7,000 frames of the recipe's play; attract show
  against MAME (notice screen 0/76,800 differing pixels); all seven stage starts and boss trips; hit boxes read at
  011F2E, free play, out of harm, and endless bombs/ships.

## Dogyuun

Toaplan's 1992 vertical shooter (`board = dogyuun`, MAME's `dogyuun`, Europe), on its TP-022 board. As with Batsugun,
V-Five, Truxton II and FixEight there is no FPGA core to be a reference, so the board is as MAME's dogyuun.cpp
describes it, read as documentation.

- **Two GP9001s and a 12.5 MHz scrambled V25**: shares Batsugun's memory map with 16 KB of work RAM, 68000 and V25 at
  12.5 MHz (`25 MHz / 2`: 800 cycles/line), V25 opcodes scrambled with MAME's `nitro` table, YM2151 (3.375 MHz) at
  00000/00001, OKI MSM6295 (`25 MHz / 24`, pin 7 high) at 00004, and DIP switches wired with PT = SW2, P0 = SW1, P1 =
  region jumpers. Both GP9001 tile ROM regions are 16-bit word-swapped (`tiles_swap = 1` in game.cfg), and the first
  GP9001 is drawn over the second (`vdp[0]` opaque pixels overwrite `vdp[1]`). Horizontal-blank `hsync` is enabled in
  the line counter at 700000.
- **The training features** (games/dogyuun/src): free play (a coin at Start), Start at stage (all ten stages, setting
  `100408` and clearing checkpoint `100406` at new game 0027FA before stage load at 001FCE), Straight to the boss
  (triggers when the boss theme `0x0002` is set in `10033E` from the stage event table at 02F6E6), Out of harm
  (clearing the player hit bit at 006A30 without SW2 bit 6's debug shortcuts), Bombs never run out (`102A6F`: held at
  `0x0C` bomb item) and Ships never run out (`1003E9`: kept at 3), and Hit boxes: read at the game's own hit test
  (00431E) for ships, enemy bullets, enemies/bosses/ground targets, player shots, and active bombs.
- **Respawn in place** (games/dogyuun/src/respawn.cpp, by Japhei, from their port of Dogyuun; the Mods tab, off unless
  chosen): a ship lost, or a game continued, goes on where it is instead of from the last checkpoint. The game has the
  way for it already, for two players, and Japhei's four places send a player alone (1003CB bit 6) that way too: a
  ship lost with ships left (0650: to 067E), the last one (06C0: on at 06C2, CONTINUE? over the game going on), the hit
  (7A04: to 32A6, the player's task ended without the fade and restart) and a continue taken (0D16: the middle text
  erased, 2E02, then the two players' resume at 0D22 instead of the restart at 0D50). One more here: when the countdown
  runs out, the two players' game over (076E: on at 0772), which ends the stage's tasks; without it a game started at
  once from the title after such a game over found them still running and stayed black. Each hook acts only where the
  board's branch would go the other way, so a two-player game is the board's, cycle for cycle; the attract show
  (1003C7 bit 7) is left alone. A held button runs the countdown five times as fast, as it does for two players.
  Checked: off, the same as the board alone frame by frame; on, translated and interpreted alike (check68k, 9,000
  frames with deaths and continues); a two-player game the same on and off; from stages 1, 4, 7 and 10, 30,000 frames
  of dying (63 to 75 ships lost, 21 to 24 continues) with no trip back to a checkpoint; a new game after a game over;
  online with the host's option on.
- **Checked**: the translated program against the interpreter over 7,000 frames of the recipe's play; attract show
  against MAME (notice and "presented by toaplan" screens 0/76,800 differing pixels); all ten stage starts and boss
  trips; hit boxes read at 00431E explaining a real bullet hit, free play, out of harm, and endless bombs/ships.

## Still to do

- The scene export and side art's layers, as the other boards have.
- The board's timing checked against a real board (above: it is the FPGA core's).
- V-Five's 262 lines (MAME's measure) against the shared 263, and Grind Stormer's two sets (`grindstm`, `grindstma`).
- Batsugun's older program (MAME's `batsuguna`), and Batsugun's sound timing
  against a real board (the V25's instruction timing is MAME's tables').
- Batrider's other courses (Training, Expert): Start at stage moves the first stage command wherever the game begins
  (the same in every course), but only the Normal course was played through.

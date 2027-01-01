# Adding a game

How a game is added to Spelunkomp as `games/<id>/`, and what a board that is not here yet needs. Written to be
followed step by step, by a person or an agent. The best examples are the games already here: pick the one on the
same board that is nearest yours and copy from it. `git log --stat -- games/<id>` shows what a game's first commits
touched.

Read [CONTRIBUTING.md](../CONTRIBUTING.md) first. Its rules hold without exception: nothing from a game goes in the
repository (no ROM data, keys, dumps, translated code, recordings), never point to where ROM sets can be found, no
emulator's code beyond what `THIRD_PARTY_NOTICES.md` lists, and nothing outside `games/` names one game's addresses.
You work from your own ROM set.

## The boards

A game's `hardware =` line in its `game.cfg` names its board. None (no line) is the CV1000.

| `hardware =` | Board | Read |
| --- | --- | --- |
| (none) | Cave CV1000 | [TOOLKIT.md](TOOLKIT.md), [SLOWDOWN.md](SLOWDOWN.md) |
| `cave68k` | Cave's 68000 board | [CAVE68K.md](CAVE68K.md) (it has its own "Adding a game of this hardware") |
| `pgm` | IGS PGM | [PGM.md](PGM.md) |
| `toaplan2` | Toaplan 2 (and Raizing's and Eighting's) | [TOAPLAN2.md](TOAPLAN2.md) |
| `psikyo` | Psikyo 68EC020 | [PSIKYO.md](PSIKYO.md) |
| `psikyosh` | Psikyo SH-2 | [PSIKYOSH.md](PSIKYOSH.md) |
| `seibuv30` | Seibu's two V30s | [SEIBUV30.md](SEIBUV30.md) |
| `seibucop` | Seibu's V30 and COP | [SEIBUCOP.md](SEIBUCOP.md) |
| `seibuspi` | Seibu SPI | [SEIBUSPI.md](SEIBUSPI.md) |
| `skns` | Kaneko Super Nova | [SKNS.md](SKNS.md) |
| `taitof2` | Taito F2 | [TAITOF2.md](TAITOF2.md) |
| `seta` | Seta 68000 | [SETA.md](SETA.md) |
| `linda` | Face LINDA | [LINDA.md](LINDA.md) |
| `ssv` | Seta SSV | [SSV.md](SSV.md) (it has its own "Adding a game") |

The board's document says what is where, what its games have, and what is not done. A new game on a board takes the
steps below; a game that needs more than its board has (a chip, a protection, a mode) changes the board's code in
`machine/`, which every game on that board then runs: check them all (step 8).

## What a game is made of

| File | What it holds |
| --- | --- |
| `games/<id>/game.cfg` | The ROM set (file names and checksums), the board and its settings, the screen, the buttons, the launcher's covers and the side art; where its level's timer is (`level_clock`, for the ghost: `runtime/level_clock.h`), how far its ship reaches from the middle of its hit box (`ship_size`: left, right, up, down in the board's pixels) |
| `games/<id>/game.toml` | The catalog entry (step 6) |
| `games/<id>/src/<id>.h` | The game's places in its program and RAM, each with a comment on how it was found |
| `games/<id>/src/game.cpp` | The game's facts for the training features, and its hit boxes (`runtime/shmup.h`) |
| `games/<id>/recipe.txt` | The presses the checks play the game with (68000 boards and the PGM; a few others) |

Nothing else of a game is committed. The translated code (`work/<id>/gen`) is made from your set and kept out of git.
`games/<id>/` is found by its `game.cfg`: `CMakeLists.txt` and the `Makefile` read every `games/*/game.cfg`, so a new
game needs no line in either.

Good models: `games/ddonpach` (Cave's 68000 board), `games/ddpdoj` (PGM, with side art and a score table),
`games/mushisam` (CV1000, with side art and board settings), `games/tengai` (Psikyo 68EC020: a small `game.cpp` and
a header with every place found), `games/sbomber` (Psikyo SH-2), `games/sengekis` (Kaneko Super Nova),
`games/twineag2` (Seta SSV).

## A game on a board that is here

1. **The set.** Put the player's set in a ROM folder, named for MAME's set (`<set>.zip`; the launcher's page for a game
   names the set and its version). Games that share files with a parent set say so with `rom_parent`
   (games/ddpdoj/game.cfg).

2. **`game.cfg`.** Copy the nearest game's and change it. Its first lines are the license and copyright lines every
   source file has (the audit fails without them). The keys every game has: `name`, `title`, `id` (the folder's name),
   `app_id`, `disclaimer`, `buttons` (the launcher's Controllers page), `rom_set`, `rom_name`, `released`, `added`
   (the day it goes into Spelunkomp, YYYY-MM-DD, for the launcher's Date added sort), `cover`
   (the file name of its flyer in libretro's MAME thumbnails, Named_Boxarts), `rotate` (degrees clockwise to stand a
   monitor on its side up) and `title_frame` (the frame of the board the title is up at: Start then goes straight to
   it). The files the loaders read are named as `file:crc` (some with `@offset`), found by checksum whatever the file
   is called; which keys a board reads (`program`, `sprites`, `tiles`, `sound`, `nand`, `bios` and the rest) is in its
   `runtime/romset*.cpp` and its document. A CV1000 game has `board = b` or `d`; a PGM game its `cipher` and
   `protection`; a Seta game its `ssv_*`, `dips` and `screen_width`. Keep every comment the model has.
   Versions and hacks of a game have a folder of their own: `version_of = <id>` (or `mod_of = <id>`) names the game
   they are of, and the series is `series = <name>`. An arrangement that is only features of a game's own program needs
   none: `with_1 = id | name | features | maker | added` in that game's game.cfg puts it in the launcher's Version list
   (Pink Sweets Japhei Label), with settings, saves and scores of its own.

3. **Free play, the title, the board's settings.** A game is put into free play by the board (the credit counter, a DIP
   switch or its settings memory; your board's document and a game on it show which). `title_frame` is found by
   running the headless runner and looking at pictures. The board's settings the test menu offers (difficulty, ships,
   extends) are `board_option_N = id | label | where | text | choice=value | ...` lines, numbered from 1 with none
   missing; `where` is `eeprom W:low-high` or `ram ADDRESS.b:low-high`. Find each by changing it in the test menu and
   reading the EEPROM or RAM back. The syntax and `board_checksum` are in [TOOLKIT.md](TOOLKIT.md) ("The board's
   settings and autofire"). A game whose ranking the game forgets at power off adds `score_table` and `score_high`;
   a CV1000 game with only today's ranking adds `todays_ranking` (the same section). `tools/ci_smoke.sh` fails if a
   declaration cannot be read or a game's program does not list all of them.

4. **Translate the code.** The first run is on the board's interpreter; the translators make C++ from your set, into
   `work/<id>/gen`:
   - CV1000: `GAME=<id> STATIC=4 FOUND=1 tools/translate.sh <set>.zip`; `tools/explore.sh` finds code the first
     translation missed.
   - 68000 boards (`cave68k`, `pgm`, `toaplan2`, `psikyo`, `taitof2`, `seta`, `linda`): `GAME=<id> tools/translate68k.sh <set>.zip`, with a number
     of rounds of made-up play as its second word to find more entries.
   - A Z80 sound driver (PGM and Taito F2 games, Cave games with `z80 =`): `GAME=<id> tools/translatez80.sh <set>.zip`.
   - Toaplan's boards with a V25 (`board =` batsugun, vfive, fixeight, dogyuun): `GAME=<id> tools/translatev25.sh ROMS`, after the 68000's.
   - A PGM game that runs an ARM program (DoDonPachi II): `GAME=<id> tools/translatearm.sh ROMS`, after the 68000's and the Z80's.
   - Seibu's V30 boards (`seibuv30`, `seibucop`): `GAME=<id> tools/translatev30.sh ROMS`, the V30s and the sound Z80 together. Where each
     stage's code is a segment of its own (Raiden DX), explore for longer: `... ROMS 2 20000`. Then check a run of 30,000 frames.
   - Seta's SSV board (`ssv`): `GAME=<id> tools/translatev60.sh ROMS`, the V60 and the ST010 together.
   - Seibu's SPI board (`seibuspi`): `GAME=<id> tools/translatei386.sh ROMS`, the 386 and the sound Z80 together.
   The other boards' documents say what theirs do.
   Then `make GAME=<id>` (`docs/BUILDING.md`). Without the translated code the program still runs, in the
   interpreters, which is what CI builds.

5. **The game's facts: `src/`.** A header in `namespace spelunk::<id>` holding every address with how it was found
   (a RAM dump, `SPELUNK_WATCH` on the word, the code that reads it), and `game.cpp` giving `ThisGame()`, built from
   `shmup::Facts` and `shmup::MakeGame` in `runtime/shmup.h` (`games/tengai/src/game.cpp` is a small one). What the
   facts give a game, each dropped from the menu where it is left out:
   - Start at stage and Straight to the boss
   - Out of harm, Bombs never run out, Ships never run out
   - Hit boxes, read as the game's own collision test reads them
   - the score by stage, for the stage records
   The boards' documents ([TRAINING.md](TRAINING.md) lists how each game's were found) say what the game must say where
   it truly lacks one; say so in a comment. Do not guess a box: read the game's test.

6. **The catalog entry: `games/<id>/game.toml`.** Schema in `recomp-common/launcher/catalog/README.md`; copy the
   nearest game's. Its words come from `recomp-common/launcher/catalog/vocab.toml`: `board` (one of `[board]`, the
   same as `hardware`, `cv1000` for none), `genre`, `subgenre`, `orientation`, `status`, and `features`, a list from
   `[feature]` there: `online`, `rollback`, `training`, `side-art`, `replays`, `hit-boxes`, `stages`, `crt`,
   `save-states` and the rest, naming what the port adds to this game (list only what it has). `title`, `released`
   and `series` must agree with `game.cfg`. Add a word to `vocab.toml` before using it. `make check-catalog` checks
   every entry against `vocab.toml` and `game.cfg`, and that every game has one.

7. **Side art.** Every game needs its title, `side_art_1 = Title | FRAME`: it is the Library's picture too (Pictures >
   Title screen), and the audit fails without it. Take a frame in the middle of the title's time on the screen. The rest
   is optional: `side_art_N = name | frame | part kept` lines and `side_art_press` in `game.cfg` make the
   pictures beside the game from the player's own set; the keys, the forms of the part kept (`vram`, `layers`, the
   features of a run of its own) and how to find the moments are in `port/side_art.h`'s header. Copy a game of the
   same board (`games/ddpdoj/game.cfg`, `games/mushisam/game.cfg`). Pictures are made at run time: none is committed.

8. **The checks.** Each takes the folder of your ROM sets; the scripts' first lines say the options. Set `GAME=<id>`
   for those that take one game.
   - `tools/check.sh ROMS` (CV1000), `tools/check68k.sh ROMS` (68000 boards and the PGM; with a `recipe.txt` that
     reaches play, the presses it plays with), `tools/checkz80.sh ROMS` (a Z80 driver): the translated code and the
     interpreter give the same state, and two runs are alike.
   - `tools/check_video.sh ROMS`: the GPU's picture against the software model's, pixel for pixel.
   - `tools/check_tools.sh ROMS`: the practice point and rewind put the game back exactly.
   - `tools/check_online.sh ROMS`: two copies in an online match stay the same.
   - `tools/lag.sh ROMS`: the frames from a press to the picture ([LAG.md](LAG.md)).
   - `tools/gate.sh ROMS [GAME...]`: the translation, picture and training tools checks for every game built.
   A change to a board is checked with every game on it, a change to the toolkit with every game. Say in the pull
   request which were run. `tools/affected_games.sh` prints the games a change touches.

9. **The files around it.**
   - `dat/spelunkomp.dat`, the ROM manager's list of every set, is made from the `game.cfg` files: `tools/romdat.py`
     (`--roms FOLDER` where the sets are). CI runs `tools/romdat.py --check`, which fails if it is out of date.
   - The README's table of boards and games, and `CHANGELOG.md` under Unreleased.
   - The README's picture of every title screen: `tools/make_titles.py`, with the new game's program and your sets.
   - The board's document: add the game, and what you found that the next game will want.
   - `THIRD_PARTY_NOTICES.md`, if you added another project's code (CONTRIBUTING.md, rule 4).

10. **Before you push.** `make check` (the audit, the copy of recomp-common, the catalog, the smoke test) needs no game
    is what CI runs first. The audit also refuses anything made from a game, key-like data,
    pictures other than the README's, and files over 512 KB.

## A board that is not here

A new board is a larger change. Start with a pull request that boots one game on the interpreter and says so; the
games and features follow. The pieces, as the existing boards have them (each board's document has its own table of
"What is where"):

- `machine/<board>.*`: the memory map, the ports, the frame and its interrupt, the video chip's software model
  (`<board>_video.cpp`), the sound; `runtime/romset_<board>.cpp`: the set's loader. A CPU the toolkit lacks is its own
  core in `machine/`, tested against recordings of the real chip where there are any (`tests/`, as `m68k_test`,
  `z80_test`).
- `machine/board.h`: the `using Board = ...` for the board's define.
- `CMakeLists.txt`: in `spelunk_board()`, an `if(hardware STREQUAL <name>)` that adds its defines and sources; the GPU
  source the program uses is chosen there too (the newer boards send the software model's picture to
  `port/gpu_toaplan2.cpp`).
- `port/headless_<board>.cpp`, the runner with no window that the checks and the translators use, and
  `port/hw_<board>.h`, what the game program does for the board.
- `runtime/game_config.cpp`: the board's keys, where it has defaults.
- The launcher: `launcher/src/description.cpp`'s `kBoards` (the Games page's label for it) and
  `recomp-common/launcher/catalog/vocab.toml`'s `[board]`, which belongs to recomp-common (below).
- `tools/affected_games.sh`: which files touch the board's games, so CI builds only those.
- `tools/check_gen.sh`: if it has no translated code, a line skipping it; otherwise the translator's command for it (`tools/translate_all.sh` runs the same one).
- The board's document `docs/<BOARD>.md` and a row in the README's table.

`recomp-common/` is a copy and is never changed here: a new `[board]` word goes to the recomp-common repository
first, then `tools/sync-common.sh` brings it in (`make check-common` fails on a changed copy).

The board is accurate before it is fast, and before any feature: the board's speed, slowdown and timing are the
default ([SLOWDOWN.md](SLOWDOWN.md)); a feature is opt-in. Where a hardware core or a board's schematics exist,
compare against them, and say in the board's document what was compared and what was not.

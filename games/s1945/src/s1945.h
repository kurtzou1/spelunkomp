// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Strikers 1945's places in its program and work RAM (machine/psikyo.h, board = sh404), with how each was found.
// (Found 2026-12-20 by RAM dumps of headless runs: ships lost, bombs used, stages played with the safe time held up,
// then what writes each word (SPELUNK_WATCH) and the code that reads it: program.bin disassembled with unidasm.)
#pragma once

#include <cstdint>

namespace spelunk::s1945 {

// The credits (a byte: how many there are)
constexpr uint32_t kCredits = 0xFE58A7;

// --- A game's beginning ---
// What the game is doing (a word, tested by the main loop's routine at 005BC4): 4 the attract show, 0x10 a ship being
// chosen
// (from the coin), 0x20 the choice made (Start), 2 a stage's start (its title and the ship coming in), 1 a stage
// played,
// 0x40 and 0x100 and 0x200 the stage's end and what follows. Found by watching the word's writes (all at 006030, one
// place) from the coin to the second stage: 4, 0x10, 0x20, 2, 1, then 2 and 1 again as the next stage began
constexpr uint32_t kMode = 0xFE2226;
constexpr uint32_t kModePlay = 1;
// Player 1's score: a long in points, +0x1C of the player's record (found 2026-12-21: the long that held the score shown)
// The stage being played (a word: 0 to 7 the first time round, 8 to 15 the second; found as the one word of RAM that
// was 0 through stage 1 and 1 from the stage's end: written at 003120 (a ship being chosen) and 006434 (the game
// begins) to 0, and one more at 005CCC as a stage is cleared; at 15 the game ends, 00658C). A new game's routine
// (006424) shuffles the order of the first four stages (their numbers 0 to 3 as the game has them, at FE223C) and of
// the second loop's first four (FE2244); 0 to 3 here are those in the order played, so "Stage 3" is the third stage the
// game gives, whichever of its pictures it is
constexpr uint32_t kStage = 0xFE2220;
constexpr int kStages = 8;
// A real game begins here: the routine that shuffles the stages (006424: called only as the choice of ship is made,
// from the main loop's mode 0x20 at 005E74) has just made the stage 0 (006434): the place after that
constexpr uint32_t kNewGame = 0x00643A;
// The stage begins here (002B76: the routine the mode 2 handler calls as a stage's title is done, 005D4E, for each
// stage, the first included; the mode is 1 after it)
constexpr uint32_t kStageBegins = 0x002B76;
// (and where it is done, 002B82, after its sound command: the music of the title and the stages before are over)
constexpr uint32_t kStageBegan = 0x002B82;

// --- Player 1's record: a record of 0x8C bytes from here (player 2's 0x8C after it), found by the dumps ---
constexpr uint32_t kPlayers = 0xFE1118, kPlayerSize = 0x8C;
constexpr uint32_t kScore1 = kPlayers + 0x1C; // (player 1's score: above)
// +0x3C: the ships, the one flown among them (a word: 3 for a new game, 3, 2, 1, 0 as ships were lost; the hit takes a
// ship at 00BBB2 when its countdown is out, and from 1 to 0 at once, 00A750, with the game's end)
constexpr uint32_t kShips = 0xFE1154;
constexpr uint32_t kBombs = 0xFE1159;      // +0x40: the bombs (a word: its low byte; 2 as a ship comes, 00BD60)
// +0x6A: the frames the ship is still out of harm for after it comes (a word, 0x12C, counted down); the hit routine,
// 00A5F6, ends at once while it is not 0 (00A638)
constexpr uint32_t kSafeFrames = 0xFE1182;
constexpr uint32_t kHitRoutine = 0x00A5F6;

// --- Touch movement 1:1 ---
// The ship's place: 16.16 longs at +0 (across the game's 224) and +4 (up its 320, the board's x), stepped by the stick
// at 00953E (the longs at +8 to +0x14 its steps) and its whole pixels kept within 10 to 213 across and 24 to 272 up
// (009740 on). The player steers it while the word at +0x3A has bits 0 and 4 but not 5, the demo's (00B95A: its stick
// read from the demo's moves), nor 6 (00B942), the word at kSteering has bit 0 (00B94E: not at a stage's end) and the
// word at +0x68 has not bit 6 (009542: the routine steps nothing then)
constexpr uint32_t kSteering = 0xFE2228;
constexpr uint16_t kShipFlown = 0x11, kShipNotSteered = 0x60, kShipHeld = 0x40;
constexpr int kEdgesAcross[2] = {10, 0xD5}, kEdgesUp[2] = {0x18, 0x110};
// The ship's first box about its place, from its whole pixels (words at +0x44 left, +0x46 top, +0x48 right, +0x4A
// bottom: 00BC9C on); the second, at +0x4C on, is narrower and taller about nearly the same middle
constexpr int kBoxFrom = 0x44;

// --- The music: the stage script's sound command ---
// A stage's script is run by the interpreter at 00F000 on: its operation 85 (0001A054 in the table at 00019F00) puts
// the
// word it reads on the sound queue (00F67C calls 018654 with it). Found by tracing 018654's calls over two stages
// (SPELUNK_TRACE_AT): the commands from there are 0x23 as stage 1 begins and 0x2A as its boss comes (5434 frames in),
// 0x22 and
// 0x2B for stage 2, 0x2E as a stage is cleared (006E2, from the main loop). The stages' own are 0x21 to 0x28 and the
// bosses' 0x2A,
// 0x2B and, for the eighth, 0x2C (found: the commands of a run from each stage on, 4 to 7, 8, 11, 12 and 15 too; 0x30
// only on
// the title); the places a stage script plays them are hooked, to know when a boss is on
constexpr uint32_t kSoundCommand = 0x00F67A; // move.w (A0),-(A7): A0 is the word of the script
// A byte of the board's own RAM the hooks keep: 1 from a boss's tune to the next stage's or the clear's. Nothing of the
// game's is there: 133 RAM dumps of runs from every stage never had a byte but 0 in FFEF09 to FFEF5C. The RAM is
// what save states, rollback and run-ahead hold, so the flag goes with them
constexpr uint32_t kBossMark = 0xFFEF30;
constexpr uint32_t kBossTuneFirst = 0x2A, kBossTuneLast = 0x2C;
constexpr uint32_t kStageTuneFirst = 0x20, kStageTuneLast = 0x29, kClearTune = 0x2E;

// --- What hits what (in the game's picture: x across its 224, y down its 320) ---
// The hit routine is called from two places (0016C6, 001748) only, each for a bullet against a ship (player 1's, player
// 2's):
// a bullet hits when its box (the position, a record's words at +0 and +4, with the offsets at +0x16, +0x18, +0x1A and
// +0x1C) and one of the ship's two boxes, the wide (+0x54, +0x56 to +0x58, +0x5A) and the tall (+0x5C, +0x5E to +0x60,
// +0x62), overlap, their far sides included (001674 on). The ship is flown while its +0x3A has bits 0x11 (001664).
// The bullets are 0x60 records of 0x20 bytes from here (the pool the hit routine's callers walked: the traces of 0016C4
// gave A0 = FE1390, FE13B0, FE14F0): a record is free while its word at +0x10 is negative (00157A)
constexpr uint32_t kBullets = 0xFE1350, kBulletSize = 0x20, kBulletCount = 0x60;
// The player's shots: 0x40 records of 0x60 bytes from here (the allocator at 010688 makes them, their pointers in a
// table
// at FE2C70, a count at FE2D70; the first record begins at FE2D74, so these offsets are 4 more than the game's own).
// A record is free while its word at +0x20 is FFFF (01137A). Position: longs at +8 (x) and +0xC (y), moved on in the
// frame's work by the speeds at +0x10 and +0x14; box: offsets at +0x24 (x0, y0, x1, y1), the screen box at +0x2C, which
// the shot test (0113A6 on) reads. Found by dumping the RAM while the ship fired and while it did not, from the
// enemy test's compare at 0113A6, and by drawing the boxes on pictures.
constexpr uint32_t kShots = 0xFE2D70, kShotSize = 0x60, kShotCount = 0x40;
// The enemies: the script tasks, 0x100 bytes each from FF8000 on (the script's own object, FE6BC0 holding the one being
// run; its script pointer is the long at +0x5C). Found as the shot test's other side: score is added (FE1134) by the
// script
// operation at 00F6F2, and the routine 011264, run for an enemy's task as its script asks, walks the shot pool
// above against the enemy's boxes (the compare at 0113A6 to 0113D2: the shot's box words at +0x28, +0x2A, +0x2C, +0x2E
// of
// a record from FE2D74 against the enemy's), then 01165E tests the ship's two boxes against the same boxes. A task:
//   +0x9C x, +0xA0 y (words); +0xD0 the long ROM pointer to its boxes table: 8-byte entries from +0x0E (x0, y0, x1, y1
// as
//   offsets, words); +0xDA the first entry's number and +0xD8 how many; +0xE2 the flags the routine tests: bit 0 the
// shots
//   hurt it (0011364), bit 1 it hurts the ship by touch (011664: the jump to 00A790). Both: an enemy's body. Bit 0
// alone:
//   what the shots hurt and the ship can fly through (the blue planes are such, and the guns).
// The box is the entry's offsets added to the position, held to x 4 to 0xDC and y 0 to 0x13C (0112C0 to 011336), and
// is in use when its x1 > x0 and y0 < y1 (01133A to 01134C). (Checked by drawing them on the pictures: they sit on the
// planes, the boss and the turrets.)
constexpr uint32_t kTasks = 0xFF8000, kTaskSize = 0x100, kTaskCount = 0x80;
// The routine the whole of a frame's work is done in (the sprites' list made, the bullets moved and tested): the boxes
// are read as it begins
constexpr uint32_t kHitTest = 0x000ACE;

// --- The charge (Auto shot's CHARGE: Game::touchCharged; found 2026-12-24 by RAM dumps every 4 frames of the shot held) ---
// Player 1's: bit 3 once the shot held is charged, let go then for the support planes' attack: after some 32 frames, 92 for
// one plane, 36 for two (counted in the word at 0xFE1150). 0 with no support plane: nothing to charge
constexpr uint32_t kChargeState = 0xFE1180;
constexpr uint16_t kCharged = 0x08;

} // namespace spelunk::s1945

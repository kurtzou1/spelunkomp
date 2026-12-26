// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Hotdog Storm (hotdogst, Marble / Ace International, 1996): what is where in its memory, with how each was found.
// (Found 2026-12-21 by RAM logs of headless runs, the interpreter's watch on the bytes that changed, and the code that
// reads each. Nothing here has been compared with MAME or a board.)
#pragma once

#include <cstdint>

namespace spelunk::hotdogst {

// The credits, a byte of work RAM (found 2026-12-12: three coins, the sole byte that went 0, 1, 2, 3)
constexpr uint32_t kCredits = 0x3010A9;

// --- What the game is doing ---
// The program's mode (a word: its number, with bit 15 set once the mode's first frame has set it up; 003532 is the
// table of each mode's two routines): 1 the title waiting for Start, 2 the attract show's demonstration, 3 a game
// (its continue too), 4 the attract show, 5 the game over
constexpr uint32_t kMode = 0x30119C;
constexpr uint32_t kModeGame = 0x8003;
// Player 1's score (a BCD long; found 2026-12-22 by RAM dumps of a game, as the picture showed it)
constexpr uint32_t kScore1 = 0x301180;

// --- A game's beginning and its stages ---
// Mode 3's first frame (0039AC) is a real game's beginning, and nothing else's: the stage set to 0 (here, just
// done) and the stage's own routine started with it (003A8C). The demonstration has its own (0038A6, mode 2), and a
// player joining or continuing does so inside mode 3
constexpr uint32_t kNewGame = 0x0039C2;
// The stage being played, from 0 (a word; 0039FA adds one as a stage's end is done with, and past the fifth the
// ending begins: 003A12). Every stage, the first too, is set up from it by the stage's first frame (008468)
constexpr uint32_t kStage = 0x301198;
// (the stages played in all, a word the rank reads (00AEDA): one more with each, as the stage)
constexpr uint32_t kStagesPlayed = 0x30119A;
constexpr uint32_t kBeginStage = 0x008468;
constexpr int kStages = 5;
// The stage's boss (a word, cleared with the stage's records at its start: 003AA6): 1 once the boss comes on, 2 as it
// is beaten (no hits then: 00A322), on to 5 as the stage's end is done with (0039CE)
constexpr uint32_t kBossStep = 0x30886C;

// --- The players ---
// Ships left, the one flown among them (words: the game ends when a ship lost takes the count to 0, 01213C)
constexpr uint32_t kShips1 = 0x3010EC;
// Bombs left (words, of which the low bytes are used here), and the board's setting a new ship's bombs are put back
// to (0x3010E6, from the DIP switches: 0004C8)
constexpr uint32_t kBombs1 = 0x3010F0;
constexpr uint32_t kBombsSet = 0x3010E6;

// Each player's ship (an object of 0x30 bytes, as every object: below) and the routine (a task, 0x30 bytes too) that
// flies it
constexpr uint32_t kShip1 = 0x30713A, kShip2 = 0x30716A;
constexpr uint32_t kShipTask1 = 0x3012EA, kShipTask2 = 0x30131A;
// A ship's object's first byte: bit 7 while it is drawn (flipped as the ship blinks: 00E548), bit 0 while it is out
// of harm (the hit test passes over it: 00A35A). Its second byte is set by a hit (00A56C)
constexpr uint8_t kShown = 0x80, kUnharmed = 0x01;
// The task's frames since the ship was given to the player (a word at +0x1A): it blinks and is out of harm while
// this counts up to 0x110 (00E51E), which clears bit 0, and is 0x111 from then on
constexpr uint32_t kTaskFrames = 0x1A;
constexpr int kSafeEnd = 0x111;
// The task's flags (a byte at +0x0E): bit 7 from a hit until the next ship (00E490)
constexpr uint32_t kTaskFlags = 0x0E;
constexpr uint8_t kTaskHit = 0x80;
// Bit 0 (player 1) or 1 while the ship flies in or out of the picture (00E352, 00E60C): the task's frame count is
// its flight's then
constexpr uint32_t kFlying = 0x30885E;

// --- The objects and the hit test ---
// Every object is 0x30 bytes: a word of flags (bit 15 in use; its low nine bits say it has been hit, and are clear for
// one the test takes), +4 and +6 where it is (64ths of a pixel), +0x18, +0x1A, +0x1C and +0x1E its box, the reach
// from there towards less of +4, more of +4, less of +6 and more of +6: two boxes touch where the gap between
// two objects is less than their reaches towards each other (00A770). Objects at +4 0x6A00 or more are past the
// picture's edge and never hit
constexpr uint32_t kObjectSize = 0x30;
constexpr int kPastEdge = 0x6A00;
// The hit test (00A322: each frame, after the objects have moved): nothing is tested once the boss is beaten. A ship
// is tested against three tables (00A474): the enemies (kBodies: 44, and kBigBodies: 24, the latter left out where the
// word at +0x2E has bit 15 set, the former where +0x12 is 0xFFFF) and the bullets (48). The shots (the two tables of
// each player's: 10 and 16) are tested against those and against the enemies on the ground (40, that never hit the
// ship), and of the bullets only the kinds 0x81 and 0x8A (+0x12: missiles the shots bring down)
constexpr uint32_t kHitTest = 0x00A322;
constexpr uint32_t kGround = 0x3028AA, kBodies = 0x3035CA, kBigBodies = 0x30473A, kBullets = 0x30617A;
constexpr int kGroundCount = 40, kBodyCount = 44, kBigBodyCount = 24, kBulletCount = 48;
constexpr uint32_t kShots1 = 0x3057BA, kShots2 = 0x30599A, kMoreShots1 = 0x305B7A, kMoreShots2 = 0x305E7A;
constexpr int kShotCount = 10, kMoreShotCount = 16;
// The picture's horizontal shift (a word, signed: the stage scrolls a little across with the ship), which the objects
// are drawn less (003E10). An object is drawn at ((+4 + 0xF000) / 64, (+6 + 0xE000) / 64 - this) before the
// picture's flip (the board's is upside down and mirrored: x 384 less that, y 240 less)
constexpr uint32_t kShift = 0x3087B2;

// --- Touch movement 1:1 (Game::moveShip) ---
// The ship's task steers it (00E506: not while it flies in or off, kFlying, or once hit): the stick's direction (00E6F2,
// one of eight, or 0x40 for none) at the object's +0x20 and its speed at +0x22, which 00A7CA moves it by: the direction's
// pair from the table at 00A834 times the speed, over 32 (rounded down), added to +6 and +4. The pair for the eight
// directions (0, 8, ... 0x38): 128 straight, 91 each way on a diagonal
constexpr uint32_t kShipDirection = 0x20, kShipSpeed = 0x22;
constexpr int kDirectionNone = 0x40;
constexpr int kAcrossTimes[8] = {0, 91, 128, 91, 0, -91, -128, -91}, kAlongTimes[8] = {128, 91, 0, -91, -128, -91, 0, 91};
constexpr int kStraight = 128, kDiagonal = 91;
// Then (00E7D8) it is kept within edges: +4 within these, and +6 within two words that the picture's shift sets each
// frame (00DACE: the shift x 64, plus 0x2280 and 0x5980), so that in the picture the ship stays within the same edges
// as the stage scrolls across
constexpr int kAlongEdges[2] = {0x1600, 0x6800};
constexpr uint32_t kAcrossEdges[2] = {0x3087BA, 0x3087BC};
constexpr int kAcrossEdgesAt[2] = {0x2280, 0x5980};
// The shift (00DAF4, as the frame ends: after the ships have moved) goes one a frame towards where player 1's ship is
// across (+6), over 256, less 0x40 (the middle of the two ships' +6 with player 2 there too). Not while the stage holds
// the picture (bit 7 of this byte), which lets the shift go back to 0 by one every fourth frame instead. The other
// layers' shifts (kShift + 2 to + 6) are set from it there too
constexpr uint32_t kShiftHeld = 0x30134B;
constexpr int kShiftLess = 0x40;

} // namespace spelunk::hotdogst

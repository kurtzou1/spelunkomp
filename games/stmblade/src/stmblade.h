// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Storm Blade (Visco, 1996, on Seta's SSV board): where the game keeps what its features use. Read from the program
// (the US set, stmblade: sb-pd0.u26 91c4fbf7 at C00000, s-blade.u37/u33 at E00000 and F00000) and its runs.
#pragma once

#include <cstdint>

namespace spelunk::stmblade {

// --- The game ---
constexpr uint32_t kCredits = 0x1C;  // (a byte: 9 at most)
constexpr uint32_t kPlaying = 0x9B;  // (bit 0: player 1 plays, bit 1: player 2; 0 in the attract show)
constexpr uint32_t kPosition = 0xCE; // (a byte: the stage's place in the game, from 0; 6 and 12 the loops' ends)
constexpr uint32_t kDemo = 0xCC;     // (a byte: 0 in a real game, 1 through the attract show; found 2026-12-22 by RAM dumps)
constexpr uint32_t kScore1 = 0x184;  // (player 1's score in tens, a long, the low byte first; found the same way)
constexpr uint32_t kStage = 0xD0;    // (a byte: the stage, 0-5, from the game's order of them)
// Where the picture is across the field (a word: the field's Y at its left edge, 0-79, 40 in the middle): the field is
// wider than the picture, which follows the ship across it (found 2026-12-23 by RAM dumps)
constexpr uint32_t kCamera = 0xE0;

// The stages' order (C59630: one of six, a new game the next): the first three stages are played in that game's
// order, then the fourth, fifth and sixth. At F0DBEE a stage begins: the stage is taken from the order at kPosition
// (a new game: 0, after F0DB9B has moved the order on; a stage's end, F3E3CA: one more)
constexpr uint32_t kStageBegins = 0xF0DBEE;

// --- The players' records (0x40 bytes each, player 2's after player 1's) ---
constexpr uint32_t kPlayer1 = 0x16C, kPlayerSize = 0x40;
constexpr uint32_t kX = 0x02, kY = 0x06;  // (16-bit words, the ship's place)
constexpr uint32_t kShipsOffset = 0x0A;   // (a byte: the ship flown counted in it; 0, the game is over)
constexpr uint32_t kStateOffset = 0x0F;   // (a byte: 2 as the ship comes in, 1 while it flies, 3 lost; 0 none)
constexpr uint32_t kSafeOffset = 0x10;    // (a byte: the frames the ship is out of harm for, 179 as it comes in)
constexpr uint32_t kBombsOffset = 0x1C;   // (a byte: 2 with each ship)
constexpr uint8_t kFlying = 1, kComingIn = 2;

// --- Touch movement 1:1 (game.cpp) ---
// The ship's place is two 16.16 numbers, at +0 along (up the picture stood up) and +4 across (kX and kY: their whole
// pixels). A ship coming in flies in by itself while kSafeOffset is kSteeredFrom or more (F0F18C), then the stick steers
// it (F0EC9F): a step from one of two tables of 16 (16.16 numbers, along and across) for each of the four ships
// (kKindOffset, 0-3: the pointers to them at kStepsAlong and kStepsAcross), by the stick: bits 3-2 along (01 up, 10
// down, 11 not), bits 1-0 across (01 left, 10 right, 11 not). Pushed along at an edge (the place exactly that), no step
// along; across, no step if kBandStep pixels would take its whole pixel out of kBandAcross from the view (kCamera, as
// it is moved before the step), whichever the ship. After the step a place past the edges (its whole pixel) is put at
// them: along kAlongEdges (kAlongLeastKind3 the least for ship 3), across kAcrossEdges
constexpr uint32_t kKindOffset = 0x08;
constexpr uint8_t kSteeredFrom = 0x82;
constexpr uint32_t kStepsAlong = 0xF63470, kStepsAcross = 0xF63480;
constexpr int kAlongEdges[2] = {32, 296}, kAlongLeastKind3 = 24, kAcrossEdges[2] = {16, 304};
constexpr int kBandAcross[2] = {14, 226}, kBandStep = 3;
// The view across (kCamera): each frame (F3870C), before the players' ships move (kShipsMove: the main loops' calls of
// F0EB0C, each just after the view's), it moves toward a goal player 1's ship sets (player 1 alone in the game: the
// word kViewGoals has for the ship's whole pixel across), an eighth of the way (down: at least a line), at most 4
// lines, the last 7 or less at once (F38A17)
constexpr uint32_t kShipsMove[] = {0xF08593, 0xF0E3D7, 0xF0E5FA, 0xF3E1BF, 0xF3E26A, 0xF3E39E};
constexpr uint32_t kViewGoals = 0xCBD205;

// The collisions with the ship (F3974D or F3976C, a frame): each player's, F397B1 player 1's and F397FC player 2's,
// tests the ship against the enemies (F39847: their boxes; a ship out of harm skips it, F39931) and the bullets and
// pick-ups (F399DD: what hits a ship out of harm is let through at F39AC2, to F39C3D)
constexpr uint32_t kCollisions = 0xF397B1;
constexpr uint32_t kBodiesTest = 0xF39847, kBodiesDone = 0xF39931;
constexpr uint32_t kBulletHit = 0xF39AC2, kBulletMissed = 0xF39C3D;
// The enemies whose bodies are tested: kEnemyCount's 32-bit count of pointers at kEnemyList, the objects from
// kObjects on; an object's byte 8 its kind (an offset into kEnemyBoxes: a list of boxes, a 32-bit count and 16 bytes a
// box: its left, top, right and bottom as words, from the object's place; kNoBoxes: none)
constexpr uint32_t kEnemyCount = 0xAC0, kEnemyList = 0xAC4, kObjects = 0x13C4;
constexpr uint32_t kEnemyBoxes = 0xF791A0, kNoBoxes = 0xF3D5D2;
// The bullets and pick-ups: 40 records of 16 bytes; byte 8 the kind (0 none, 0x80 and up gone; 0x54, 0x58, 0x5C and
// 0x60 pick-ups), an offset into kBulletBoxes (a box: four words, as an enemy's)
constexpr uint32_t kBullets = 0x244C, kBulletCount = 40, kBulletBoxes = 0xF39F32;
// The big bosses' parts (stages 1 and 2, those of the game's order 1 and 2: F39905): three lists of parts
constexpr uint32_t kBossParts[3] = {0x1BC4, 0x1CC4, 0x1DC4};

// --- The sound ---
// The game's sequencer plays a tune (F03DE0: its number in r0) from the address it keeps at kTune: the tunes' table at
// FF0000, 8 bytes a tune, the second word the tune's offset from it. The bosses' tunes: 7 and 8 (the first three
// stages' and the fifth's) and 6 (the sixth's). The fourth stage's boss (the carrier) has the stage's own tune: it comes
// as the stage's time (kStageTime, a word: the frames from the stage's start) reaches kCarrierTime
constexpr uint32_t kTune = 0xFE68, kTunes = 0xFF0000;
constexpr uint32_t kBossTunes[3] = {6, 7, 8};
constexpr uint32_t kStageTime = 0x122, kCarrierStage = 3, kCarrierTime = 4000;

// --- The final stage's continue (Japhei's) ---
// At kNoContinue the game, its last ship lost in the sixth stage, ends without the offer of a continue (`be F3DEF9`
// as kStage is 5); the option goes on to the next instruction, as the other stages
constexpr uint32_t kNoContinue = 0xF3DE6D, kNoContinueNext = 0xF3DE70;

} // namespace spelunk::stmblade

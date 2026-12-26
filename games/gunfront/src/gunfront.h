// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Gun Frontier's places in its program and work RAM (machine/taitof2.h). The program keeps A5 at 108000 and finds its
// variables from it: -$4DC(A5) in its code is 107B24 here.
#pragma once

#include <cstdint>

namespace spelunk::gunfront {

// The credits (a word: its low byte): taken at Start at 01455C, at a continue at 014C5A
constexpr uint32_t kCredits = 0x100093;
// The stage (a word, 1 for the first; 7 once the last is beaten: 014636), and the least the rank may be, by stage
// (013E98 puts the table's word at 013E88 there, and 013E78 raises the rank to it)
constexpr uint32_t kStage = 0x107B24, kRankLeast = 0x107B30, kRank = 0x107B2E, kRankByStage = 0x013E88;
constexpr int kStages = 6;
// The players in the game (a byte: bit 0 the first, bit 1 the second; the attract show's demonstration sets both,
// 01618E), and what the program is doing (a byte: bits 6 and 7 are the attract show's, cleared at Start, 014588)
constexpr uint32_t kPlayers = 0x107B3A, kDoing = 0x107B39;
constexpr uint8_t kAttract = 0xC0;
// What the stage is at (a byte): bit 1 is set as its boss comes on (01F28E, 022688, 053B94, 06796E), bit 0 when it is
// beaten; cleared as a stage begins
constexpr uint32_t kStageIsAt = 0x107B3D;
constexpr uint8_t kBossOn = 0x02;
// Two bosses set no such bit: the third stage's battleship is part of the ground, on from this distance (the word the
// enemies' script goes by, 0632B8), and the last stage is a boss from its beginning
constexpr uint32_t kDistance = 0x10AEDC;
constexpr int kBattleship = 0x14A0;
// The view's place across the stage (a word, pixels): the records' places are the stage's, the picture's this much less
constexpr uint32_t kView = 0x107B2A;

// The take-off that begins a new game is over (018B02, which flies over its own stage 0 and then puts the test menu's
// stage, 101D24, 1 as the board starts, in the stage's word: 01916E) and the stage's tasks are about to be started. (A
// continue is taken at 014C5E, a second player's joining at 01514A: neither comes here)
constexpr uint32_t kNewGame = 0x0145BA;
// The tasks are started: the stage begins
constexpr uint32_t kStageBegins = 0x0145BE;

// A player's record (013D4E clears two of them, 3E bytes each): a word below 0 where the player is not in the game;
// the ships left besides the one flown (a byte, +4: 01AE94); the frames it is still out of harm for (a word, +6:
// 01A86A; above B4 the ship lost is still blowing up); its place up the picture (+8) and across the stage (+C), 16.16
// pixels; the shot's level (+18); the bomb parts held (+22) and the whole bombs they made (+24, five at most: 01C336);
// the score (+2E, a long)
constexpr uint32_t kPlayer1 = 0x107BE2;
constexpr uint32_t kShips = kPlayer1 + 4, kBombs = kPlayer1 + 0x25, kScore = kPlayer1 + 0x2E;

// Where the player's task looks at what the hit test left it (its box's record is in A1 there; the damage done it is
// the word at +4, made 0 again by the next frame's test): in the stages, once its frames out of harm are over, and in
// the last one, the duel, which has its own way of taking hits
constexpr uint32_t kShipHitTaken = 0x01A884, kDuelHitTaken = 0x01B60A;

// --- Touch movement 1:1 (Game::moveShip, Game::shipAt; found 2026-12-23 in the players' task, 01A74C) ---
// Each frame, for a player whose ship is flown: its place kept within the edges (whole pixels: kUpEdges up the picture,
// kAcrossEdges across the stage, and kSeenEdges across from the view), a direction it is at the edge of let go, then the
// step the stick gives added (kStepsTaken: the stick is in D0, a bit 0 while pushed: 0 up the picture, 1 down it, 2 to
// the least across, 3 to the most; kSteps has a pair of 16.16 numbers, up and across, for each from kStepsFrom on). The
// ship is then drawn from the view. The last stage's duel has the same in its own code (kDuelStepsTaken, with a table of
// its own that says the same), the stick not taken while kDuelStickOff is not 0
constexpr uint32_t kStepsTaken = 0x01A93C, kDuelStepsTaken = 0x01B6EA, kSteps = 0x01AF6E;
constexpr int kStepsFrom = 5, kStepsTo = 15;
constexpr int kUpEdges[2] = {0x20, 0x100}, kAcrossEdges[2] = {0x10, 0x130}, kSeenEdges[2] = {0x10, 0xD0};
constexpr uint32_t kDuelStickOff = 0x107C7A;
constexpr uint32_t kUpOffset = 0x08, kAcrossOffset = 0x0C;
// After the ships, the view follows them across (01A800, the duel's 01B9B0): a third of the way they went, a pixel a frame
// at most, the rest kept for the frames after. Where it has moved (kViewMoved, the duel's kDuelViewMoved), kViewDrawn
// still has the view this frame was drawn from, less than 0 (a word)
constexpr uint32_t kViewMoved = 0x01A850, kDuelViewMoved = 0x01BA02, kViewDrawn = 0x107C62;
// (a player's record, +6: above this the ship lost is still blowing up)
constexpr int kBlowingUp = 0xB4;

// The hit test (01CBFA, every frame): records of 10 bytes, its first word above 0 while it counts; its place up the
// picture (+8) and across the stage (+A), and how far it reaches each way (+C, +E), whole pixels. A ship is its
// place alone (01CE34); shots and enemies touch where their reaches meet (01CD80)
constexpr uint32_t kShipBoxes = 0x10833E, kShipBoxCount = 2;      // each ship's
constexpr uint32_t kShotBoxes = 0x10835E, kShotBoxCount = 8;      // four shots each
constexpr uint32_t kBombBoxes = 0x1083DE, kBombBoxCount = 64;     // the bombs' blasts, while kBombOff is not set
constexpr uint32_t kTouchBoxes = 0x1087DE, kTouchBoxCount = 16;   // hurts the ship with its power (+2), if it has any
constexpr uint32_t kEnemyBoxes = 0x108ADE, kEnemyBoxCount = 26;   // the enemies that fly: the ship and the shots
constexpr uint32_t kGroundBoxes = 0x108C7E, kGroundBoxCount = 33; // the enemies only shots and bombs touch
constexpr uint32_t kBulletBoxes = 0x108E8E, kBulletBoxCount = 48;
constexpr uint32_t kBoxSize = 0x10, kBombOff = 0x107D26;

} // namespace spelunk::gunfront

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Sengeki Striker (Asia, 1997) — RAM addresses and training facts, with how each was found.
#pragma once

#include "../../../runtime/game.h"
#include "../../../runtime/shmup.h"

#include <cstdint>

namespace spelunk::sengekis {

// Credits (low byte of 16-bit word 0x060B186A; 0x060B1870 is a per-frame mirror)
constexpr uint32_t kCredits = 0x060B186Bu;

// --- Stage & game state ---
// Playing state (longs: kInGame=1 from game start, kPlaying=1 once stage gameplay begins)
constexpr uint32_t kInGame = 0x060B1ECCu;
constexpr uint32_t kPlaying = 0x060B1EBCu;
// Stage & loop (longs: stage 0..4 = Stages 1..5, 5 = attract; loop 0..1 = Loop 1..2)
constexpr uint32_t kLoop = 0x060B1ED0u;
constexpr uint32_t kStage = 0x060B1ED4u;
constexpr int kStagesPerLoop = 5;
// Player 1's score (a long, in points; found 2026-12-22 by RAM dumps of a game, as the picture showed it)
constexpr uint32_t kScore1 = 0x060B1E94u;
// Stage loader function (0x0600F368(r4 = stage), called from 0x0600C4CA on new game and stage advance)
constexpr uint32_t kBeginStage = 0x0600F368u;

// --- Respawn in place (Japhei's; game.cpp) ---
// kPlaying is also how a lost ship comes back: 1, where it was lost (a continue too, while the count goes on over the
// stage); 0, by leaving the play loop (0x0600CB30, 0x0600CFD8) and starting the section again. The play loop sets it
// every frame in stages 1 and 2, each boss sets it as it comes in (0x06011F0C, 0x06016304, 0x06019E44, 0x0601FFE0,
// 0x06023CA0), and a stage's start clears it (0x0600C4D4). The play loop's test, at 0x0600CAFC, jumps past the setting
// to here from stage 3 on: nothing else jumps here. The attract show has a loop of its own (0x0601D33E)
constexpr uint32_t kSectionStage = 0x0600CB04u;

// --- Player 1 status & ship object (found from RAM diffs and death routine 0x0600CE84) ---
constexpr uint32_t kShips = 0x060B1E88u;  // word (starts at 3 at select, 2 at stage start)
constexpr uint32_t kBombs = 0x060B1E91u;  // low byte of word 0x060B1E90 (starts at 3)
constexpr uint32_t kShipP1 = 0x060C9F4Cu; // slot 510 of the 512-slot object table (bit 6 = 0x0040 invincible)
constexpr uint32_t kShipP2 = 0x060C9FBCu; // slot 511

// --- Boss music cue (YMZ280B sound driver channel 0 at 0x060DADE0: 0x8000 | tune) ---
constexpr uint32_t kTune = 0x060DADE1u;
constexpr int kBossTunes[] = {6};

// --- Touch movement 1:1 (Game::moveShip; found 2026-12-22 by RAM logs of headless runs and the code that reads them) ---
// Player 1 in the game (a long, and player 2's after it: 1 while in)
constexpr uint32_t kPlayersIn = 0x060B1F18u;
// The ship object's place in the field (16.16 longs at +0x30 across and +0x34 down, which every object's update,
// 0x060054F8, moves by its speed at +0x38 and +0x3C: the ship's 2.5 px a frame straight, 1.75 each way on a diagonal),
// and in the picture (the words at +4 and +6: the field's whole pixels, less the view's across). Its box is the
// picture's place, 3 px each way across and 4 down
constexpr uint32_t kFieldAcross = 0x30u, kFieldDown = 0x34u, kSpeedAcross = 0x38u, kSpeedDown = 0x3Cu;
constexpr int32_t kStraight = 0x28000, kDiagonal = 0x1C000;
// The steering keeps the ship's whole pixels within these (the stick held to each edge)
constexpr int kAcrossEdges[2] = {26, 295}, kDownEdges[2] = {16, 288};
// The field is wider than the picture: the view (a 16.16 long, whose whole pixels the picture's across is less) is a
// quarter of a camera, the main loop's (0x06005A64: its local at r15 + 8, which its task's stack keeps here), in 256ths
// of a pixel of the field. Once a frame (0x060064E6, before the ships move) the camera goes a quarter of the way to its
// goal and 1 more, at most 0x300; the goal (0x060059E0) is where player 1's ship is across, in 256ths (the middle of
// the two ships with player 2 in), or a set place while kCameraSet is not 0
constexpr uint32_t kCamera = 0x060D4C58u, kView = 0x060B1AA0u, kCameraSet = 0x060B1EECu;
constexpr int kCameraMost = 0x300;

// --- Hit boxes (unified 512-slot object table, stride 0x70, from collision routines 0x06007D50..0x06008644) ---
constexpr uint32_t kObjects = 0x060BC02Cu;
constexpr uint32_t kObjectStride = 0x70u;

} // namespace spelunk::sengekis

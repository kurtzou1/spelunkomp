// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Strikers 1945 (Japan)'s places in its program and work RAM (machine/psikyo.h, board = sh404). Each is what
// games/s1945/src/s1945.h names, where how it was found is told. The work RAM is laid out the same in both programs (they
// name these places equally often). The code is not at the same places: each was found by the World program's instructions
// around it, and its place there is given where it is another.
#pragma once

#include <cstdint>

namespace spelunk::s1945j {

// The credits, what the game is doing (1: a stage played) and the stage (0 to 7, then 8 to 15 the second time round)
constexpr uint32_t kCredits = 0xFE58A7;
constexpr uint32_t kMode = 0xFE2226;
constexpr uint32_t kModePlay = 1;
constexpr uint32_t kStage = 0xFE2220;
constexpr int kStages = 8;
// A real game begins, its stage just made 0 (World: 00643A); a stage begins; and has begun, its sound command given
constexpr uint32_t kNewGame = 0x006442;
constexpr uint32_t kStageBegins = 0x002B76;
constexpr uint32_t kStageBegan = 0x002B82;

// --- Player 1's record (player 2's after it) ---
constexpr uint32_t kPlayers = 0xFE1118, kPlayerSize = 0x8C;
constexpr uint32_t kScore1 = kPlayers + 0x1C;
constexpr uint32_t kShips = 0xFE1154;
constexpr uint32_t kBombs = 0xFE1159;
constexpr uint32_t kSafeFrames = 0xFE1182;

// --- Touch movement 1:1 ---
constexpr uint32_t kSteering = 0xFE2228;
constexpr uint16_t kShipFlown = 0x11, kShipNotSteered = 0x60, kShipHeld = 0x40;
constexpr int kEdgesAcross[2] = {10, 0xD5}, kEdgesUp[2] = {0x18, 0x110};
constexpr int kBoxFrom = 0x44;

// --- The music: the stage script's sound command ---
constexpr uint32_t kSoundCommand = 0x00F6EE; // move.w (A0),-(A7): A0 is the word of the script (World: 00F67A)
// A byte of the board's own RAM the hooks keep: 1 from a boss's tune to the next stage's or the clear's
constexpr uint32_t kBossMark = 0xFFEF30;
constexpr uint32_t kBossTuneFirst = 0x2A, kBossTuneLast = 0x2C;
constexpr uint32_t kStageTuneFirst = 0x20, kStageTuneLast = 0x29, kClearTune = 0x2E;

// --- What hits what: the bullets, the player's shots, the script's tasks (the enemies), and where a frame's work is done ---
constexpr uint32_t kBullets = 0xFE1350, kBulletSize = 0x20, kBulletCount = 0x60;
constexpr uint32_t kShots = 0xFE2D70, kShotSize = 0x60, kShotCount = 0x40;
constexpr uint32_t kTasks = 0xFF8000, kTaskSize = 0x100, kTaskCount = 0x80;
constexpr uint32_t kHitTest = 0x000ACE;

// --- The charge (Auto shot's CHARGE) ---
constexpr uint32_t kChargeState = 0xFE1180;
constexpr uint16_t kCharged = 0x08;

} // namespace spelunk::s1945j

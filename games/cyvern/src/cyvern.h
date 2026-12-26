// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Cyvern: The Dragon Weapons (US, 1998) — RAM addresses and training facts, with how each was found.
#pragma once

#include "../../../runtime/game.h"
#include "../../../runtime/shmup.h"

#include <cstdint>

namespace spelunk::cyvern {

// Credits (byte: 0->1->2->3 on coins, decremented on Start)
constexpr uint32_t kCredits = 0x0604D4A3u;

// --- Stage & game state ---
// P1 / P2 playing state (longs: 0 title, 1 playing, 4 continue)
constexpr uint32_t kStateP1 = 0x0604D4E8u;
constexpr uint32_t kStateP2 = 0x0604D4ECu;
// Current stage (long, 1-indexed: 1..5; incremented at 0x0402E5B6, ending at 6)
constexpr uint32_t kStage = 0x0604D464u;
// Player 1's score (long, BCD points; found 2026-12-21: the long of a game played that held the score shown)
constexpr uint32_t kScore1 = 0x06053FBCu;
// Stage loader routine (called at 0x0402E4D8 after new game sets kStage = 1)
constexpr uint32_t kBeginStage = 0x04030854u;

// --- Player 1 status & ship object (found from RAM diffs and death routine 0x04033DDC) ---
constexpr uint32_t kBombs = 0x0604D507u;      // low byte of 32-bit bomb count at 0x0604D504 (starts at 2)
constexpr uint32_t kShips = 0x0604D508u;      // 32-bit extra ships count (starts at 2; < 0 is game over)
constexpr uint32_t kSafeFrames = 0x06000118u; // P1 ship (+0x18) 32-bit invincibility countdown (1/frame)

// --- Boss music cue (low byte of 0x0604D5A0, written by PlayBGM at 0x0403D060) ---
constexpr uint32_t kTune = 0x0604D5A3u;
constexpr int kBossTunes[] = {0x85, 0x87, 0x89, 0x8B, 0x0C, 0x0E, 0x0F};

// --- Hit boxes (SH-2 software collision engine at 0x04057EC4) ---
constexpr uint32_t kHitTest = 0x04057EC4u;
constexpr uint32_t kEngine = 0x06053F2Cu;        // +0x04 bomb active, +0x10 camX, +0x14 camY (16.16)
constexpr uint32_t kHitboxTable = 0x040DC000u;   // ROM pointer table of 16-byte hitbox entries
constexpr uint32_t kShipP1 = 0x06000100u;        // P1 ship object (stride 0x100)
constexpr uint32_t kShipP2 = 0x06000200u;        // P2 ship object
constexpr uint32_t kBombsPool = 0x06000300u;     // 6 bomb objects (stride 0x100)
constexpr uint32_t kShotsP1 = 0x06000900u;       // 66 P1 shot objects (stride 0x100)
constexpr uint32_t kShotsP2 = 0x06004B00u;       // 66 P2 shot objects (stride 0x100)
constexpr uint32_t kEnemyList1 = 0x0604D72Cu;    // null/negative-terminated object pointer list
constexpr uint32_t kEnemyList2 = 0x0604DA70u;    // second enemy/ground object pointer list
constexpr uint32_t kBulletList = 0x0604E64Cu;    // enemy bullet object pointer list

// --- Touch movement 1:1 (Game::moveShip; found 2026-12-22 by RAM logs of headless runs and the code that reads them) ---
// The ship's object keeps its place in the field: 16.16 longs at +0x30 across (the way the field is wider than the
// picture) and +0x34 along the scroll. Its place in the picture is the field's less the camera's (kEngine +0x10 across,
// +0x14 along). Each frame (0x040306E0) the ship is first kept within 8..232 px of the camera across (there it is held,
// its step towards the edge taken away), then moved by the stick's step (2.5 px a frame, 0x1C480 each way on a
// diagonal; the step across it took is kept at kStepAcross) and kept within 32..296 px along
constexpr uint32_t kFieldAcross = 0x30u, kFieldAlong = 0x34u, kCameraAcross = 0x10u, kCameraAlong = 0x14u;
constexpr uint32_t kStepAcross = 0x0604D510u;
constexpr int32_t kStraight = 0x28000, kDiagonal = 0x1C480;
constexpr float kAcrossEdges[2] = {8, 232}, kAlongEdges[2] = {32, 296};
// Then the stage's camera script moves the camera (0x0402F7DC: the script kScript names, at its step kScriptStep, a
// byte offset into its list of steps). Most steps follow player 1's ship across (0x04030788, then 0x04030594): the
// camera goes towards a quarter of the way from kCameraMiddle to the ship, less 120 px, at most 1 px a frame. Those
// that do, by script (a bit for each step); the others, the bosses' mostly, hold the camera across or move it slowly
constexpr uint32_t kScript = 0x0604D468u, kScriptStep = 0x0604D428u, kCameraMiddle = 0x0604D40Cu;
constexpr uint32_t kFollowing[6] = {0, 0x1FF, 0xE, 0xE, 0x3E, 0x7E};
constexpr int32_t kCameraLess = 0x780000;
// The ship's state (the word at +0x14, 4 a state: its handlers' lists at 0x040344E0 and on), and the states whose
// handler steers it by the stick (0x04036106), a bit for each; not those of coming in, being lost, a stage's end
constexpr uint32_t kShipState = 0x14u;
constexpr uint32_t kStatesSteered = 0x0F10FF10u;
// Who the camera follows: the bytes at kEngine +8 and +0xC, 1 or 5 for a player in (with both in it follows their
// steps, not their places)
constexpr uint32_t kCameraP1 = 0x06053F34u, kCameraP2 = 0x06053F38u;

} // namespace spelunk::cyvern

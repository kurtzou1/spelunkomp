// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Truxton II's places in its program and work RAM (machine/toaplan2_truxton2.cpp, board = truxton2).
#pragma once

#include <cstdint>

namespace spelunk::truxton2 {

// Game state byte: bit 7 set in attract mode, bit 3 set for 1P, bit 4 for 2P (02303E)
constexpr uint32_t kGameState = 0x1002A3;
// The credits (a word: its low byte), decremented on Start at 02354A
constexpr uint32_t kCredits = 0x1002A5;
// Player 1's ships (a word: its low byte; includes the ship flown, set from SW2 at 023482 via table 01F14A)
constexpr uint32_t kShips = 0x100429;
// Player 1's score in tens (a BCD long: the last digit shown is always 0; found 2026-12-22 by RAM dumps of a game)
constexpr uint32_t kScore1 = 0x100424;
// Player 1's bombs (a word: its low byte; 3 at start, 0234A4, decremented at 002EE0)
constexpr uint32_t kBombs = 0x10042D;
// The continuous scroll coordinate across all six stages (a long, 0..0xA76000; 023716, 0006B6, 0007F6)
constexpr uint32_t kScroll = 0x1003EA;
constexpr int kStages = 6;

// Starting scroll checkpoints for Stages 1..6 (from the checkpoint table at 000C7A and music table at 000C46):
// Stage 1: 0x0000000 (music 1), Stage 2: 0x01C0000 (music 2), Stage 3: 0x0380000 (music 3),
// Stage 4: 0x0540000 (music 4), Stage 5: 0x0700000 (music 5), Stage 6: 0x08C0000 (music 6).
constexpr uint32_t kStageScrolls[kStages] = {
    0x0000000, 0x01C0000, 0x0380000, 0x0540000, 0x0700000, 0x08C0000,
};
// Boss scroll ranges [start, end) from the music table at 000C46 (where music switches to 0x0007, the boss theme)
constexpr uint32_t kBossRanges[kStages][2] = {
    {0x0178000, 0x01B8000},
    {0x0370000, 0x0380000},
    {0x04E0000, 0x0538000},
    {0x06EA000, 0x06F8000},
    {0x08AC000, 0x08B8000},
    {0x0A60000, 0x0A76000},
};

// A new game from Start (02303E..02309C): right after `move.l #$0, 0xC(a5)` at 02308E, where 0xC(a5) holds the
// starting scroll copied to kScroll at 023716
constexpr uint32_t kNewGame = 0x023096;
// Stage setup complete, spawning Player 1's ship (00083E): where a trip to the boss starts
constexpr uint32_t kStageBegins = 0x00083E;
// Player ship hit check (0017D4: `bclr #6,(a6); bne $1B14`): clearing bit 6 here keeps the ship out of harm without
// SW2 bit 6's pause or infinite bombs side effects
constexpr uint32_t kShipHit = 0x0017D4;

// The hit test routine (025792, called every frame from the main loop at 00030E):
// Each record has bit 4 of byte 0 (0x1000 of word 0) set while active (enemies also test bit 5, 0x2000, for body hits
// against the ship); position at +8 (along, GP9001 X) and +0xA (across, GP9001 Y) in 128ths of a pixel; reaches at
// +0x12 (+X), +0x14 (-X), +0x16 (+Y), +0x18 (-Y).
constexpr uint32_t kHitTest = 0x025792;
constexpr uint32_t kShipsRec = 0x1005E2, kShipCount = 2, kShipSize = 0x40;
constexpr uint32_t kShotsRec = 0x100662, kShotCount = 0x60, kShotSize = 0x30;
constexpr uint32_t kBombsRec = 0x101862, kBombCount = 2, kBombSize = 0x40;
constexpr uint32_t kEnemiesRec = 0x1018E2, kEnemyCount = 0x20, kEnemySize = 0x40;
constexpr uint32_t kBulletsRec = 0x1020E2, kBulletCount = 0x18, kBulletSize = 0x28;
constexpr uint32_t kItemsRec = 0x1024A2, kItemCount = 4, kItemSize = 0x30;

// Respawn in place (respawn.cpp; the places found by Japhei). kGameState's bits: 7 the attract show, 4 player 1 out,
// 3 player 2 out, 2 the countdown to continue is on
constexpr uint8_t kStateAttract = 0x80, kStatePlayer1Out = 0x10, kStateBothOut = 0x18, kStateCountdown = 0x04;
constexpr uint8_t kStatePlayer2Out = 0x08;
// A ship lost, ships left: whether the other player is out (then the restart), and the way taken when not (a new ship,
// its bombs and ships drawn); player 2's falls into the routine's end
constexpr uint32_t kPlayer1Alone = 0x023212, kPlayer1Back = 0x023238;
constexpr uint32_t kPlayer2Alone = 0x02328E, kPlayer2Back = 0x0232B2;
// Start taken in the countdown (02336E), the credit spent: the restart set going, the sounds stopped, tune 20 asked for
constexpr uint32_t kContinueTaken = 0x02343E, kStopSounds = 0x02790C, kContinueTune = 0x023448, kPlayContinueTune = 0x02344C;
// Back from the countdown's routine: with no countdown left, the objects and the text cleared
constexpr uint32_t kCountdownDone = 0x0232F6;
// The tunes by scroll (its top bits, >> 10): pairs of where the next begins and this one's number
constexpr uint32_t kTunes = 0x000C46;
// The text layer: CONTINUE?, its digit, CREDIT and its digit; a blank
constexpr uint32_t kContinueText = 0x400430, kDigitText = 0x400724, kCreditText = 0x400580;
constexpr uint16_t kBlankText = 0x0020;
// Blocks of text waiting to be drawn (01F07C: what to do, rows and columns, the tile, where), four of them; lines of
// text waiting (01FC38: each one's place in the table at 026472), ten; a player's score and the credits' digit wanted
constexpr uint32_t kBlockQueue = 0x1004DE, kBlockQueueCount = 4, kBlockQueueSize = 12;
constexpr uint16_t kBlockDraw = 1, kBlockFill = 2;
constexpr uint32_t kLineQueue = 0x1004B6, kLineQueueCount = 10, kCreditLine = 0x0265BA;
constexpr uint32_t kScore1Wanted = 0x100454, kScore2Wanted = 0x100456, kCreditDigitWanted = 0x100452;

// --- Touch movement 1:1 (Game::moveShip, Game::shipAt; found 2026-12-22 in the ship's routine, 00160C) ---
// Player 1's ship's record (kShipsRec): its place, the words at +8 along and +0xA across, in 128ths of a pixel of the
// picture (as kHitTest takes them); its speed (a byte at +0x1A: a step is the speed times the way's part, kStraight or
// kDiagonal, over 8, 01F15E); and where the view is to follow it (a word at +0x20: three quarters of its last step
// across, 001854)
constexpr uint32_t kShipAlong = 0x08, kShipAcross = 0x0A, kShipSpeed = 0x1A, kShipViewStep = 0x20;
constexpr int kStraight = 128, kDiagonal = 91;
// Byte 0 of the record: bit 7 the ship there, bit 1 lost (001B14)
constexpr uint8_t kShipThere = 0x80, kShipLost = 0x02;
// The stick's edges (001818): a step that would end below the least or at the most is not taken, that way's bit cleared
constexpr int kAlongEdges[2] = {0x800, 0x9000}, kAcrossEdges[2] = {0x780, 0x7100};
// The view across (a word, 0 to below kViewMost): each frame, before the ship's step, it moves by half the ship's
// kShipViewStep (as the frame before left it), and the ship and its shots with it the other way, if it stays below
// kViewMost (001BE0); player 1 alone in (both in, it follows the one that moved more)
constexpr uint32_t kView = 0x1003E8;
constexpr int kViewMost = 0x2800;
// Player 1's ship's task (its routine's): the word at +8 counts down from 0x80 as a new ship comes in, flown in until
// it is down to kShipFlownIn (001704); the stick then steers it. The record's byte 3, bit 6: the first ship of a game,
// flown in with the scroll until kStickFrom, the stick not read before (0016CE, 0017EC)
constexpr uint32_t kShipComing = 0x10004A;
constexpr int kShipFlownIn = 0x60;
constexpr uint8_t kShipWithScroll = 0x40;
constexpr uint32_t kStickFrom = 0x1C000;

} // namespace spelunk::truxton2

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Tengai's places in its program and work RAM (machine/psikyo.h, board = sh404), with how each was found.
// (The training facts found 2026-12-20 by RAM dumps of headless runs, SPELUNK_WATCH on the words, a game played through
// three stages with the ship out of harm, and the code that reads each word, disassembled with unidasm. The program is
// compiled C: a main loop that runs the tasks (a table of 16-byte records from FE0014, each a routine and the 256-byte
// block of RAM it works in, from FFA100), and a scene routine (FE45B8) that the game moves through: the title, the
// choice of character, a stage. RAM is 0xFE0000 to 0xFFFFFF; a block's address is a sign-extended word, so FFFFA100 is
// FFA100.)
#pragma once

#include <cstdint>

namespace spelunk::tengai {

// The credits (a byte: how many there are)
constexpr uint32_t kCredits = 0xFE95D9;

// --- A game's beginning ---
// A coin makes the title's scene (07BF4, the "press Start" wait) call the new-game routine (07C5C calls 08214: it sets the
// stage word to -1, the weapons, the shuffle of the first stages' order and so on), and the attract show's demonstrations call
// it too (from 041FA and 0441E, and 042BA/042C4 then set a stage of their own). Start takes the player's record on at
// 00FC06, the routine every join, at the title, at the choice of character and in a stage, comes through; once it has
// found a credit for the player (00FC3A: where the credit is taken, 019074) a real game begins, the stage chosen is set,
// and the game goes on to the choice of character and the routine that begins a stage (0829C, below). Found by
// SPELUNK_WATCH on the stage word and the credits (writes of -1 at 008224 at the coin, the credit taken at 0190AC at Start)
// and by the places the scene routine's table of handlers (01CA60: by the word at FE4616) points to
constexpr uint32_t kNewGame = 0x000FC3A;
// The stage (a word, 0 to 13: the one begun, counting the game's own order; written -1 by the new-game routine, one more
// by the routine that begins a stage, 0829C: its first run after the choice of character writes 0). Found by SPELUNK_WATCH
// (writes at 0082C4: 0, 1, 2 at the frames the stage changed in a run with the ship out of harm: 6900 and 13800)
constexpr uint32_t kStage = 0xFE45B0;
// The routine that begins a stage (a handler of the scene routine's table, 01CA60, index 0: the choice of character leaves
// by it): it adds one to kStage, clears the stage's tasks and sets the stage up from a table of
// 14 entries: the first three through a shuffle of FE6FB8 (the first stages come in a different order each game: 08214
// shuffles four numbers there), then 4, 5, 6 or 7 (by FE353C), 8 or 9, then the second loop's from the second shuffle,
// at FE6FC0, then 14, 15, 16 or 17, 18 or 19 (082A0 to 083E2)
constexpr uint32_t kBeginStage = 0x00829C;
// The scene routine now running (a long; its low word is what the board's training keys on): 7A64 is a stage being played
// (07B... the title is 7C76, the choice of character 7CBC; the continue 7BF4)
constexpr uint32_t kSceneWord = 0xFE45BA;
constexpr uint32_t kScenePlay = 0x7A64;
// (the attract show's demonstrations run another scene, 7BF4: found 2026-12-21, the scene word through the attract
// show. Player 1's score: a long in points, +0x1C of the ship's record, found the same day as the long that held the
// score shown)
// What a stage is doing (a word, from 07EEA): 1 play, 0x80 the continue's countdown, 0x400 a stage's end, 0x800 the tally
constexpr uint32_t kSubstate = 0xFE45BC;

// The bosses: no word says one is on. Each boss is an enemy (below) whose list of hit boxes is one of these places in the program
// (the long at +0xD8: the rest of the bodies of a stage's enemies have their own). Found by running every stage, the second
// loop's too, with the ship out of harm and listing the enemies with a large life (the high word of the long at +0xCC, 500
// or more) and their lists every 100 frames (2026-12-20), and by the pictures: stage 1's and the second loop's first's
// 829F0, the second 8B1E0, the sea's 87248 (the submarine before it, 869E2, is a midboss), the moon's 8F496, the chains' 90854,
// the lanterns' 93C60, the temple's 96594 / 9659C / 96604 (three poses), the wall stage's robot (920F2 to 9217A: its parts)
// and the last stage's 95212, 95232 and 9524A (its forms). The midbosses come with other lists (and lives: the boss's
// is not a mark, it is shot at as it comes in)
constexpr uint32_t kBossLists[] = {0x829F0, 0x8B1E0, 0x87248, 0x8F496, 0x90854, 0x93C60, 0x96594, 0x9659C, 0x96604,
                                   0x920F2, 0x92102, 0x9211A, 0x92132, 0x9217A, 0x95212, 0x95232, 0x9524A};

// --- Player 1 (a record of 0x80 bytes from FE3430; player 2's is the next, FE34B0) ---
constexpr uint32_t kShip1 = 0xFE3430, kShip2 = 0xFE34B0;
constexpr uint32_t kScore1 = kShip1 + 0x1C;
// The ships left (a word at +0x40, 3 for a new game from the board's setting; the routine at 00FC06 that a player joins
// with sets it from 00FD52). A ship's death counts down the word at +0x18 and takes one from this at 00FA50
constexpr uint32_t kShips = kShip1 + 0x40;
// The bombs left (a word at +0x44, 2 for a new ship: 00FB82; 0F960 takes one for each bomb: found by the dumps before and
// after a bomb)
constexpr uint32_t kBombs = kShip1 + 0x44;
// The frames the ship is out of harm for (a word at +0x5E, counted down a frame at a time at 0F974 and counted up to 0 if
// negative). The routine that hits a ship, 00CCE8, hits nothing while it is not 0 (and the contact test of an enemy's body,
// 150D2, the same)
constexpr uint32_t kSafeFrames = kShip1 + 0x5E;
// The ship's place: the word at +0 across the screen's rows (0 to 224) and the word at +4 along its columns (0 to 320): the game
// keeps the board's own axes, a monitor's on its side. Its box (a word each, both ends in it): +0x50 and +0x54 in rows,
// +0x52 and +0x56 in columns: from the place less and plus the words at +0x48..+0x4E, set at 0FB0A while it flies
constexpr int kBoxRowLow = 0x50, kBoxColLow = 0x52, kBoxRowHigh = 0x54, kBoxColHigh = 0x56;
// A ship is flown while its word at +0x3E has bits 0 and 4 (0x11)
constexpr uint32_t kFlags = 0x3E;

// --- Touch movement 1:1 ---
// The ship's place is the 16.16 longs at +0 (its row) and +4 (its column), stepped by the stick at 00BEE4 and its whole
// pixels kept within rows 30 to 200 and columns 16 to 288 (00C09A on). The player steers it while kFlags has bits 0 and
// 4 but not 5, the demo's (00F834: its stick read from the demo's moves), nor 6 (00F818), kSubstate has bit 0 (00F82A:
// play) and the routine steps it: not while the word at +0x5C has bit 7 or kSteps bit 1 (00BEFC)
constexpr uint16_t kShipFlown = 0x11, kShipNotSteered = 0x60, kShipHeld = 0x80;
constexpr uint32_t kSteps = 0xFEA6C2;
constexpr int kEdgesRow[2] = {0x1E, 0xC8}, kEdgesColumn[2] = {0x10, 0x120};
// The ship's box about its place, from its whole pixels: the words at +0x48 (rows) and +0x4A (columns) to +0x4C and +0x4E
constexpr int kBoxFrom = 0x48;

// --- What hits the ship ---
// The enemy bullets (04EF2, a group the sprite system runs: its test is at 04FDE): 96 records of 0x24 bytes from FE3558, one
// in use while its word at +0x14 is not negative. A record's place is the words at +0 (row) and +4 (column), its box the
// words at +0x1C, +0x1E (row and column, added to the place) to +0x20, +0x22 (both ends in it); the test is the box's against
// the ship's, and 00CCE8 then takes the hit
constexpr uint32_t kBullets = 0xFE3558;
constexpr int kBulletSize = 0x24, kBulletCount = 96;
// The enemies: tasks (FE0014, 16 bytes each, 128 of them) that run 0112A8 or 01145C with a block of RAM from FFA100 (the
// long at +0xC: its low word), which holds the enemy: its place (words at +0x9C row and +0xA0 column), its hit boxes (a
// count at +0xDC and a list at +0xD8 of 4 words each: row and column of one corner and of the other, added to the place;
// 14C4C reads them, the rows kept in 4..220 and the columns in 0..316), its hit points (a long at +0xCC), and its flags (a
// word at +0xE4: bit 0 the shots hurt it, bit 1 its body hurts the ship (150B2), bit 2 the shots do not hurt it). The test
// runs while the long at +0xD0 is not 0 (0114A2). The long at +0xD4 is a timed phase's script, not 0 for the bosses
constexpr uint32_t kTasks = 0xFE0014;
constexpr int kTaskSize = 16, kTaskCount = 128;
constexpr int kEnemyPlaceRow = 0x9C, kEnemyPlaceCol = 0xA0, kEnemyBoxes = 0xD8, kEnemyBoxCount = 0xDC, kEnemyLife = 0xCC;
constexpr int kEnemyHurtBy = 0xD0, kEnemyPhase = 0xD4, kEnemyFlags = 0xE4;
// --- What the player's shots hit (14C4C) ---
// The shots: 64 records of 0x60 bytes from FE5400, one in use while its word at +0x1C is not -1 (and its box not empty);
// the box is the words at +0x28, +0x2A (row and column) to +0x2C, +0x2E, kept by 15198 from the place and the words at +0x20
// to +0x26
constexpr uint32_t kShots = 0xFE5400;
constexpr int kShotSize = 0x60, kShotCount = 64;

// --- The charge (Auto shot's CHARGE: Game::touchCharged; found 2026-12-24 by RAM dumps every 4 frames of the shot held) ---
// Player 1's: bit 3 once the shot held is charged, let go then for the attack: after some 40 frames, or 60 for two of the
// five (counted in the word at 0xFE346C). 0 with no power-up yet: nothing to charge
constexpr uint32_t kChargeState = 0xFE348C;
constexpr uint16_t kCharged = 0x08;

} // namespace spelunk::tengai

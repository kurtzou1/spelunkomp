// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Samurai Aces's places in its program and work RAM (machine/psikyo.h, board = sh201b), with how each was found.
// (Found 2026-12-20 by RAM dumps of headless runs, the interpreter's watch on the words that changed, and the code
// that reads each. Nothing here has been compared with MAME or a board.)
#pragma once

#include <cstdint>

namespace spelunk::samuraia {

// The credits (a byte: how many there are)
constexpr uint32_t kCredits = 0xFEB99B;

// --- The game's flow ---
// The program is a tree of tasks (the main loop, 000462, runs each once a frame) and one long routine for the flow of a
// game (069C74), driven by a state word. 0xFFFF while a stage is played, 0xFFFD from the boss's defeat (the stage's
// script sets 0xFE7B70 to -1: 07345C), then 0xFFFC, 0xFFFB while the next stage is set up; 0x00DD as the character is
// chosen. Found: the word watched through a game
constexpr uint32_t kState = 0xFE027E;
// The stage (a word, from 1). A new game sets it to 1 at 06A17E (as the state goes from 0x00DD to 0xFFFF), and the
// routine that goes on to the next stage adds one (069EDA); the stage's script, its enemies and its picture are all
// taken from it (072094, 0720BE, 072110). Found: the one word that went 1, 2, 3, 4, 5 in RAM dumps of a game played
// on, and the two writes the watch showed
constexpr uint32_t kStage = 0xFE0280;
// A new game: the instruction after the one that sets the stage to 1 (06A17E), so that the stage chosen is put there
// after it. The attract show's demonstration never comes here (the state 0x00DD is the character select's end)
constexpr uint32_t kNewGame = 0x06A182;
// A stage begins: the routine (06BD48) that starts its main task, with a word on the stack: which of the stage scripts
// (the 24 long words at 0275E4) it is to play. A new game calls it from 06A190, and the stages after from 069F3E,
// 069F60 and 06A20E. The word is chosen from the stage: for the stages 4 to 7 and 12 to 15 (bit 2 of the stage) it is the
// stage itself, the stage's own script; for the others (the first three stages and the second loop's first three: the
// scenery of each is one of four, in an order that is random for each game: the byte table at 05DB20, read at the stage
// plus a random number from the character select, 0xFE02B8) it is that table's value, with 8 added from stage 9 on
// (069F4A..069F5E, 06A1F8..06A20C). A new game's call has the first stage's only, so a game begun at a later one has
// the word put right (kScriptPush)
constexpr uint32_t kBeginStage = 0x06BD48;
constexpr uint32_t kScriptPush = 0x06A190;
// (and the word kept at 06A1A6 in D0, where a table of timers, 0xFE7E58, gets one 0x320: set to the stage's script)
constexpr uint32_t kScriptTimer = 0x06A1A6;
// The second loop's stages are 9 to 15: the stage after the seventh is not 8 but 9 (069EE0)

// --- Each player's record (0x12C bytes; player 2's follows player 1's at 0xFE1C20) ---
constexpr uint32_t kPlayer1 = 0xFE1AF4, kPlayer2 = 0xFE1C20;
// The ships (a word at +0x10: 3 for a new game from the board's setting, 06DA30; the one flown counts, and a ship lost
// takes one: 06CEDC; the game ends when that takes it to 0). Found: the word watched through a game played to its end:
// 3, 2, 1, 0, then 3 again as a coin continued it
constexpr uint32_t kShips = kPlayer1 + 0x10;
// Player 1's score: a long in points (found 2026-12-21: the long of a game played that held the score shown)
constexpr uint32_t kScore1 = kPlayer1 + 0x14;
// The bombs (a word at +0xEA: 2 for a new game, 06DA38; the bomb button takes one). Found: the word that went 2, 1 as
// the bomb button was pressed, in two RAM dumps either side of it (a byte: the low half of the word)
constexpr uint32_t kBombs = kPlayer1 + 0xEB;
// Whether the player is in the game (a word at +0x1A: 0xFFFF)
constexpr int kActive = 0x1A;
// A hit on the ship is recorded in a word at +0x60 (-1: by the tests of bullets, 075B50, and of enemies, 072CD4); the
// ship's own task (06CDB8) then loses the ship, unless a bit of the word at +0x62 says it cannot be hit (0x10)
constexpr uint32_t kShipHit = 0x06CDB8;
constexpr int kHit = 0x60;
// The ship's box (words at +0x54 x from, +0x56 y from, +0x58 x to, +0x5A y to, the game's own pixels: 224 across and
// 320 down the picture stood up), as the tests of bullets and enemies use it (075B12, 072CAA); moved off the screen
// (0xFF30) while the ship is gone (06DCE0)
constexpr int kBoxX0 = 0x54, kBoxY0 = 0x56, kBoxX1 = 0x58, kBoxY1 = 0x5A;
constexpr int kX = 0x20, kY = 0x24;

// --- Touch movement 1:1 ---
// The ship's place is the 16.16 longs kX (across the game's 224) and kY (up its 320, the board's x), stepped by the stick
// at 06D36E (the steps from the character's table below) only while its whole pixels are within 8 to 217 across and 32
// to 280 up: it is stepped no further out, not brought back. The player steers it while the record is in the game, the
// long at +0xE0 is 0 (06CD7E: its own routine flies the ship then, as it is lost), the word at +0xE8 is not -1
// (06CF8A) and the word at +0x62 has not bit 3 (06D382)
constexpr int kSteering = 0xE0, kNotSteered = 0xE8, kShipFlags = 0x62;
constexpr uint16_t kShipHeld = 0x08;
constexpr int kEdgesAcross[2] = {8, 0xD9}, kEdgesUp[2] = {0x20, 0x118};
// Each character's table (60 bytes from 0x0019D2, the character the word at +0x46): its steps, then at +0x20 its box
// about the ship's whole pixels (words: x from, y from, x to, y to; 06CF9C makes kBoxX0 on from them)
constexpr uint32_t kCharacters = 0x0019D2, kCharacterSize = 60;
constexpr int kCharacter = 0x46, kCharacterBox = 0x20, kCharactersCount = 6;
// And at +0x1C how many frames the shot is held for the charge attack, let go (a word: 90, 160, 160, 110, 120, 120; the
// frames held are the word at +0x5C of the player's record; checked with each held from 20 to 130 and 165)
constexpr int kCharacterCharge = 0x1C, kHeldFor = 0x5C;


// --- What hits what ---
// The player's shots: 0x40 records of 0x60 bytes from 0xFE02D4 (the program steps through them at 0759B8 and at 072B98),
// in use while the word at +0x4A (what a hit takes from an enemy) is not 0; the box is four words at +0x40 (x from, y
// from, x to, y to: the game's pixels, where they are, not relative), which the enemies' tests compare their boxes
// with, inclusive of the edges (072BB2..072BDC)
constexpr uint32_t kShots = 0xFE02D4;
constexpr int kShotCount = 0x40, kShotSize = 0x60, kShotUse = 0x4A, kShotBox = 0x40;
// The enemies' bullets: 0x3F records of 0x60 bytes from 0xFE7E88 (075990, 0759B8: the routine at 0759F0 moves each, 075A1C,
// and tests it), in use while +0x4A is not 0; the position is the high word of the long at +4 (x) and of the one at
// +8 (y). The box the test compares with the ship's (075B12) is built at 075A66..075A98 in four words from 0xFE962C: x
// from, y from, x to, y to: the position and the words at +0x40, +0x42, +0x44, +0x46 added (a bullet's are -2, -2, 1, 1).
// Hooked where the box is done, so that it is read as it is tested
constexpr uint32_t kBulletBox = 0x075A98;
constexpr uint32_t kBulletRecord = 0xFE7E84; // (the long that points at the record being tested)
constexpr uint32_t kBulletX0 = 0xFE962C, kBulletY0 = 0xFE962E, kBulletX1 = 0xFE9630, kBulletY1 = 0xFE9632;
constexpr int kBulletUse = 0x4A;
// The enemies (and what the scenery has that the shots hit): tasks of 0x100 bytes, 128 of them from 0xFF8000 (the
// allocator: 00053C), each run by 0721B4 and tested by 072ABA once a frame. A word at +0xC6 says what it does: 7 nothing
// (not tested), 1 an enemy the shots hurt that does not hurt the ship, 2 one that does too (072CA2: only those are
// tested against the ship; the test of the shots, 072B98, is for all). Its boxes are a table at the long +0xD4 of
// 8-byte entries (x from, y from, x to, y to, relative to its position: the words at +0xAC and +0xB0), the word +0xDA
// the first and +0xD8 how many; each is built into the scratch at 0xFE7B48 (8 bytes each) at 072B2A..072B5E. Hooked
// where a box has passed the screen's edges and is about to be tested (072B96: D2 its number)
constexpr uint32_t kEnemyBox = 0x072B96;
constexpr uint32_t kEnemies = 0xFF8000;
constexpr int kEnemyCount = 0x80, kEnemySize = 0x100, kEnemyType = 0xC6;
constexpr uint32_t kEnemyScratch = 0xFE7B48;
constexpr uint32_t kEnemyTask = 0x0721B4; // (a task in use: its first long word is the routine that runs it)
// The enemy's hit points (a word at +0xA0: 32767 for what the shots do not hurt) and what kind of enemy it is: the long
// at +0x6C is the start of its script, the same for every one of the kind
constexpr int kEnemyHp = 0xA0, kEnemyKind = 0x6C;

// --- When a stage's boss is on ---
// The bosses are enemies like the rest, with no word that says one is there (the music is the stage's own all through,
// and the stage's script just waits). So a boss is on when an enemy of the kind that is a stage's boss is in use. Found:
// each of the 14 stages played with the ship out of harm and the game's tasks listed every 100 frames (the kind, the
// hit points, where): the kind with the most hit points that came on in the minute or two before the stage's end (state
// 0xFFFD: the boss beaten) and stayed to it. The first three stages of each loop are one of four sceneries each (the
// order random; forest, farm, castle, river), each with its own boss. The ship chosen makes a difference too: the three
// of one kind (ships 0, 3 and 5, as the character select numbers them) and the three of the other (1, 2 and 4) have
// different bosses in stage 4, and in stage 7 of the first loop
//   forest 049B0A (8000 hit points), farm 048AD6 (5000), castle 04C192, river 069046 (with 069532),
//   stage 4 04D2BE or 04FC6C, stage 5 05221C, stage 6 0544DC, stage 7 057F8E or 056A90 (the second loop's: 056A90)
constexpr uint32_t kBosses[] = {0x049B0A, 0x048AD6, 0x04C192, 0x069046, 0x04D2BE, 0x04FC6C, 0x05221C, 0x0544DC, 0x057F8E, 0x056A90};

} // namespace spelunk::samuraia

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Gunbird's places in its program and work RAM (machine/psikyo.h, board = sh302c), with how each was found.
// (Found 2026-12-20 by RAM dumps of headless runs, watches on the words that changed, and a trace of the program counter
// through the frame in which a ship was hit; then the code that reads each word, in a disassembly of the program.)
#pragma once

#include <cstdint>

namespace spelunk::gunbird {

// The credits (a byte: how many there are)
constexpr uint32_t kCredits = 0xFE4331;

// --- A game's beginning ---
// The game is a state machine (the state a word at FE0274: 0x20 the choice of ship, 0x40 a stage being played, ...): at
// the end of the choice of ship (0010 26) the game sets its stage (kStage) to -1 by 00129A, which also makes the order
// the first stages come in (below), and goes on into the first stage by the routine kStageBegins, which adds one to
// kStage and begins that stage. The same two are the way on from each stage to the next (state 0x40, 001054: the
// routine is the one the state machine goes to when the stage is beaten), and the attract show's demonstrations begin
// theirs at 00AC48 by the same two (that is where they are told from a game: it is not played). kNewGame is the place
// after 00129A in the state of the choice of ship only: a real game, never a demonstration or a continue
constexpr uint32_t kNewGame = 0x001050;
constexpr uint32_t kStageBegins = 0x00136C;
// The stage being played, in the order it is played: a word, -1 between 00129A and kStageBegins, then 0 to 13 (found: a
// watch on it showed 00129A write FFFF as the ship was chosen and the code at 001380 write 0, then 1 as the second
// stage began; it was FFFF, 0, 1 in a poll of each frame). The first loop is 7 stages, the second the next 7 (the code at
// 000EAA tests it against 6, and 00FA0E, which chooses the stage's data, changes how it reads it at 3, 7 and 10; 14 is
// past the game's end)
constexpr uint32_t kStage = 0xFE026C;
// What the game is doing (a word): 4 the title and the attract show's pictures, 8 its demonstrations, 1 a player's game
// (the ship chosen, the stages and what is between them), 0x10 the continue offer. Player 1's score: a long in points,
// +0x1C of the player's record. Found 2026-12-21: the words of RAM through a game played, the attract show and a game
// lost; the long that held the score shown
constexpr uint32_t kFlow = 0xFE0274;
constexpr uint32_t kFlowGame = 1;
constexpr int kStages = 7;
// The stage's data (00FA0E: stage number to a number from 0 to 15, a table of the game's at 0167C0 and the stage's
// script and graphics from it): the first three stages of the first loop are three of the first four in an order that
// is made at random as a game begins (00129A: a list at FE0296 of 0 to 3 shuffled), then 4 to 7; the second loop's the
// same with 8 added (so that a game begun at the same stage twice may meet its first three stages in another order)

// --- Player 1's record (FE02D8, 0x80 bytes: the second player's is the next) ---
constexpr uint32_t kPlayers = 0xFE02D8;
constexpr uint32_t kScore1 = kPlayers + 0x1C; // (player 1's score: above)
constexpr uint32_t kPlayerSize = 0x80;
// The ships, a word, the one flown counted: 3 with the board's DIP switches as they leave the factory (found: it went 3,
// 2, 1 as ships were lost in made-up play; 004872 makes the number from the lives switches); the game ends when a ship
// lost takes it from 1 (the subtraction is at 0045C6)
constexpr uint32_t kShips = 0xFE0328;
// The bombs left, a word (2 at the start: 0046FE; found: it went 2 to 1 when the bomb button was pressed, in a
// dump before and after; 006EC A, the bomb, takes one)
constexpr uint32_t kBombs = 0xFE032C;
// What the hit of a ship is: the routine 004BE6 (the player's number the argument on the stack) takes the ship's flag
// (bit 4 of the word at +0x4E) away and begins its loss. Only the enemy bullets' test (005C66: the bullets of the pool
// at kBulletsRec, from 005E6A for the first player, 005ED0 for the second) comes here: an enemy's body that touches the
// ship (007208 on) does not hit it, it makes the ship lose a power (004CB0)
constexpr uint32_t kShipHit = 0x004BE6;

// --- The hit boxes ---
// The game's own picture is 224 across and 320 down (the monitor stands on its side); every box below is in it, in whole
// pixels, its far sides included (the game tests them with signed 16-bit compares that let a box touch another's side)
// The ship's box (a word each, at +0x60 left, +0x62 top, +0x64 right, +0x66 bottom of the player's record: made at
// 004680 from the ship's place at +0 and +4 and the offsets at +0x58 to +0x5E; read by the bullets' test at 005E2A on;
// found: in a dump the four words were the ship's place plus -2, -5, 3 and 4). The ship is flown while the word at +0x4E
// has bits 0 and 4 (005E1C)
constexpr uint32_t kShipFlown = 0x11;

// --- Touch movement 1:1 ---
// The ship's place: 16.16 longs at +0 (across the game's 224) and +4 (up its 320, the board's x), stepped by the stick
// at 0118A2 (the longs at +8 to +0x14 its steps) and its whole pixels kept within 10 to 213 across and 32 to 272 up
// (011A96 on). The player steers it while its word at +0x4E has bits 0 and 4 (0043BE) but not 5, the demo's (0043E0:
// its stick read from the demo's moves at 00B05E), and the word at kSteering has bit 0 (0043CE: not at a stage's end)
constexpr uint32_t kSteering = 0xFE0276;
constexpr uint16_t kShipDemo = 0x20;
constexpr int kEdgesAcross[2] = {10, 0xD5}, kEdgesUp[2] = {0x20, 0x110};
// The ship's box about its place, from its whole pixels (words at +0x58 left, +0x5A top, +0x5C right, +0x5E bottom)
constexpr int kBoxFrom = 0x58;
// The enemy bullets (005C66 on): 0x60 records of 0x28 bytes, a bullet there while the word at +0x20 is not negative
// (005CEC); its place the words at +0 and +4 (the whole part of a 16.16 long each), its box that place plus the words at
// +0x14 and +0x18 across and +0x16 and +0x1A down (005DF0 on), found by the ship's hit being the one place 004BE6 is
// called from (005E6A) and these words the ones it compares with the ship's box
constexpr uint32_t kBulletsRec = 0xFE0F74;
constexpr uint32_t kBulletCount = 0x60, kBulletSize = 0x28;
// The player's shots (006614 on, made by 006960 as 006A7A fires): 0x40 records of 0x58 bytes, one there while the word at
// +0x28 is not FFFF (the shooter, 0 or 1, in its low bit; 2 and up the special shots); its box is made each frame at
// 0065E2 into +0x3C (left), +0x3E (top), +0x40 (right) and +0x42 (bottom), and the enemies' test (007044 on) reads those
constexpr uint32_t kShotsRec = 0xFE20BE;
constexpr uint32_t kShotCount = 0x40, kShotSize = 0x58;
// The enemies: tasks (a list of 0x80 records of 0x100 bytes from FF8000, the game's own scheduler: 0005D4 makes one),
// each with its routine's address in its first long. The enemy routine is 002A08 (the other, 00288A, is scenery and
// effects: found by listing the routines of the tasks in a run of two stages, which were these two and 00262C, the
// ship's lost-explosion), and only it calls the hit test (002B04: 006F36). The hit test builds the enemy's boxes (006F6C
// on) from its place (words at +0x5C and +0x60) and a table in the program (the long at +0xC4), eight bytes an entry from
// index +0xD2, +0xD0 entries: the four words at +0x0E of an entry are the box's left, top, right and bottom from that
// place, the left and top held to 0 and the right and bottom to 224 and 320 (and an empty box left out). The word at +0xCE
// says what it hits: bit 0 the player's shots (007022), bit 1 the ship (0071DA: that costs the ship a power, not a
// ship)
constexpr uint32_t kTasksFirst = 0xFF8000, kTasksEnd = 0x1000000, kTaskSize = 0x100;
constexpr uint32_t kEnemyRoutine = 0x002A08;


// --- The boss ---
// The sound queue's entry (014F3C: a word, the sound's number, at 4 bytes past the stack's top; the game's scripts call it
// from 0041AC for each sound they make, found by tracing the program counter through the frame in which the music
// began). The music's numbers, found by logging every number put in the queue in runs of each stage from its start (the
// stages' own tunes 28 to 32 and 3E, one at each stage's start; 38 and 39 once in each of the first six stages, 3A in the
// last, each as the story's picture before the stage's boss came up: the picture at that frame in start_stage runs showed
// the characters' talk and the boss came a few seconds later, and the stage ended (the sounds 73 to 77 and 22) after the
// boss was beaten)
constexpr uint32_t kSoundQueue = 0x014F3C;
constexpr uint32_t kBeginGame = 0x00129A;
constexpr uint16_t kBossTuneFirst = 0x38, kBossTuneLast = 0x3A;
// A byte of work RAM the game never uses (zero in dumps taken a stage apart; FEA35E on is 16 KB of zeros): the stage
// the boss's tune was heard in, plus 2 (so that a stage's own number, -1 to 13, never fits it by chance when it is 0)
constexpr uint32_t kBossHeard = 0xFEA400;

// --- The charge (Auto shot's CHARGE: Game::touchCharged; found 2026-12-24) ---
// A word of player 1's record: bit 3 once the shot held is charged (011720), as its count of the frames (+0x4C), begun once
// the shots before it are fired, comes to the character's (the word at +0x22 of each one's table, 0x0306F0's list: 55 to
// 120). Let go then, the charge attack
constexpr uint32_t kChargeState = kPlayers + 0x6C;
constexpr uint16_t kCharged = 0x08;

} // namespace spelunk::gunbird

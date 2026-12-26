// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Raiden Fighters' places in its program and work RAM (machine/seibuspi.h), with how each was found.
// (Found 2026-12-20 on the Germany set: watches on the words that changed (SPELUNK_WATCH=LO-HI in the headless runner prints
// each write with the frame and the 386's eip), RAM dumps before and after something happened, and a disassembly of the
// program ROM, which is flat 32-bit code at 0x200000 that the 386 runs from its first instruction. All addresses are
// linear: the work RAM is the first 256 KB, the program's own words are little-endian.)
#pragma once

#include <cstdint>

namespace spelunk::rdft {

// --- The board's settings ---
// The game's settings (the test mode's "GAME SET UP": credits, difficulty, free play and the rest) are 30 bytes that the
// game reads from the DS2404's battery RAM (the first 30 bytes of it, 0x201A84) into RAM here at start-up (0x201AB6 makes
// the factory's from a table at 0x201804 when the signature "JJ6 " at +1 is not there, or the read (0x26CA78, which also
// checks the two bytes after the 30: they change with any setting, a sum) fails). Found: the bytes written at frame 3 of a
// first start were the table's and were the same as the battery RAM's first bytes after the run; a battery RAM with a
// byte changed and the sum not was thrown away for the table's. So the settings are not offered as board options here.
constexpr uint32_t kSettings = 0x029C86;
// Their meanings, found by the test menu's strings (0x206940: "CREDIT(S)/CONTINUE" ... "FREE PLAY") and the code that
// reads each: +0x0C (0x029C92) is a byte of flags that the code tests with BT: bit 4 is FREE PLAY (the credit text of the
// title and the continue screen, the attract show and the start of a game all test it: 0x2027EC, 0x205DB6, 0x201B1C ...;
// found: with it set, a game began with Start and no coin, and the screen said FREE PLAY). The other bits (0x0F in the
// table) are used by code not followed here
constexpr uint32_t kFlags = 0x029C92;
constexpr uint8_t kFreePlayBit = 0x10;
// The credits (a byte; 0x205DDF and 0x201CEA compare it with the settings that say what a game costs)
constexpr uint32_t kCredits = 0x029B7E;

// --- A game's beginning ---
// The program's main loop (0x201659) is the attract show (0x202278), the choice of ship and the game (0x204F73 on):
// after the choice of ship 0x204FFF writes the stage's number to kStageId and the game goes on to set the players' records up and to begin the stage (the mission's briefing 0x2008DD, then 0x2041DA, which loads the
// stage from kStageId). kNewGame is the place just after that write: a real game, never the attract show or a continue
constexpr uint32_t kNewGame = 0x205004;
// The stage's place in the order it is played (a byte, 0 the first, to 6; found: it was 0 at the first stage and 1 at
// the second in a watch on it, and the code at 0x205700 to 0x205790 that goes on to the next stage adds one to it and,
// past 6, puts 0 back and adds one to the loop, kLoop, below). The game ends when the loop would pass kLoopsLast (the
// setting at 0x29C99, 1: two loops; the code at 0x20573C compares with it)
constexpr uint32_t kStageIndex = 0x029B91;
constexpr int kStagesPerLoop = 7;
constexpr uint32_t kLoop = 0x0298AC;
constexpr uint32_t kLoopsLast = 0x029C99;
// The stage's number as the stage's data is chosen (a byte): kStageOrder's byte for the choice of the player
constexpr uint32_t kStageId = 0x029B90;
// The choice the player made with the stick as the game was begun (0 to 3: 0x204F73), a byte: it picks a row of the
// table of the stages' order at 0x204040 (8 bytes a row, the stage's place the column): the first two stages and the
// fourth and fifth change places
constexpr uint32_t kChoice = 0x029C98;
constexpr uint32_t kStageOrder = 0x204040;
// The music now playing (a byte, written where the code sends the sound command 0x83nn that starts a tune): each stage's
// own tune (1 to 0xB...), and the boss's: 0x0E or 0x0D (found: a watch on the byte in a game begun at each stage, with
// the boss's arrival (the WARNING sign) at the frame it became 0x0D or 0x0E; in the first loop's 7 stages it was
// 0x0E in 5 and 0x0D in 2, and no other tune of the game in play was either)
constexpr uint32_t kMusic = 0x029BBB;
constexpr uint8_t kBossMusic1 = 0x0D, kBossMusic2 = 0x0E;

// --- The players' records (0x4C bytes each, the second player's the next) ---
// +0 what the player is doing (0 not in the game, 1 waiting to join or a continue, 2 playing), +1 the ships left with the
// one flown counted (3 as a game begins, set from a setting at 0x204527; found: 3, 2, 1, 0 through three losses in made-up
// play; 0x20583B takes one and the game ends at 0), +4 the bombs (2 as a ship begins: 0x2044DF; 3 for the two extra
// ships; found: the HUD's bomb icons followed it when it was poked), +0xC the ship's object
constexpr uint32_t kPlayer1 = 0x029A80;
constexpr uint32_t kPlayerSize = 0x4C;
constexpr uint32_t kShipsOffset = 1;
// +0x10 the score (a long, the low byte first; found 2026-12-22 by RAM dumps: the attract show's demonstrations score
// there too)
constexpr uint32_t kScoreOffset = 0x10;
// The attract show's step (a byte: 3 to 12 through it, 0 through a game and its end; found the same way)
constexpr uint32_t kAttractStep = 0x029B82;
constexpr uint32_t kBombsOffset = 4;
constexpr uint32_t kShipObjectOffset = 0xC;

// --- The objects ---
// The game's things (the ship, enemies, bullets, the player's shots, pick-ups) are objects of 0x150 bytes in the
// first 0x3B000 bytes of RAM: +0 the routine of the moment (a state machine: it is stored there), +4 flags, +0xE and +0x12
// their place (words, x across the 240 of the game's picture, y along its 320 plus the scroll), +0x2C the hit points,
// +0x3C which box of the table at 0x280000 is the object's (4 words: x offset, width, y offset, height), +0x4B the
// group it is tested in. Each frame every object that can be hit registers itself (0x20C428: ebp the object): the object
// goes in the list of its group, and its box is made (+0x24 left, +0x28 right, +0x26 top, +0x2A bottom: the object's place
// plus the box's offset and its size). The groups, and which are tested against which (0x20C48C on):
//   1  the ship, safe (as one new born, or the board's own training here): only the pick-ups
//   2  the ship: against 5 (bodies), 7 and 8 (bullets and pick-ups)
//   3  the ship's shots: against 5 and 6
//   4  the bomb's blast and its pieces: against 5, 6 and 7
//   5  the enemies that are in the air (and the boss's parts) and bullets of some boss: the ship collides with them
//   6  the enemies on the ground (and the boss of the first stage's tanks): the shots hurt them, the ship flies over
//   7  bullets (a box of 3 x 3)
//   8  pick-ups (medals, power)
//   9  ... (used by a few: against 5 and 7)
// (found: a dump's lists printed with each object's box and place: the ship's was in 2, the one of a ship just born in 1)
// The collision tests of the frame (0x20C48C: called once a frame, after every object has registered its box, found: 0x20C419
// pushes its address as a routine of the frame's list): where the boxes are read, as the game's tests see them (what a
// test takes away, a bullet that hit, is not there in the lists a frame later)
constexpr uint32_t kCollisions = 0x20C48C;
constexpr uint32_t kGroupCounts = 0x029D1C; // (a word for each group: 0x29D1C + 2 * group)
constexpr uint32_t kGroupLists = 0x20C3DC;  // (the program's table of the groups' lists: the list's first entry is at +4)
constexpr uint32_t kRegister = 0x20C428;
constexpr uint32_t kObjectGroup = 0x4B;
// The ship's object while it flies: 0x224657 is its routine; while it is new born (the safe time after a ship is
// lost) it is in group 1 and its routine is 0x2245C8; 0x224630 puts the group 2 back as that ends
constexpr uint32_t kShipFlying = 0x224657;
// The scroll (words): a place in the game's picture is the object's place minus these, x down the board's raw picture's
// rows and y along its columns (found: the ship at 152, 132 stood at 120 down and 82 along the raw picture)
constexpr uint32_t kScrollX = 0x029870;
constexpr uint32_t kScrollY = 0x029872;

// --- Touch movement 1:1 (Game::moveShip; found 2026-12-22 by RAM dumps of headless runs and the code that reads them) ---
// The ship's place: 16.16 longs at +0xC across (x) and +0x10 along (y); its steps at +0x14 across and +0x18 along (each
// ship its own: 3.25 and 2.375 px a frame for the first, not less on a diagonal). After its step the game keeps its whole
// pixels within 8..296 across the field and 17..304 along the picture (the fraction is kept)
constexpr uint32_t kShipAcross = 0xC, kShipAlong = 0x10, kShipStepAcross = 0x14;
constexpr int kFieldEdges[2] = {8, 296}, kAlongEdges[2] = {17, 304};
// The camera is the first object: its place at +0xC across and +0x10 along (16.16; the scroll words above are its whole
// pixels, copied as it is drawn). Along, it moves with the stage, and the ships with it. Across, while it follows the
// players (0x20D984, which its routine of the moment, at +0xD8, calls first), it moves only as player 1's stick is held
// left or right (+0x3C of the player's record: 4 and 8; the same frame as the ship), by +0x14 a frame: the ship's step
// times the camera's way (kCameraEdges, whole pixels) over that and kPictureAcross. So the ship and the camera come to
// their edges together, the ship kPictureAcross px apart in the picture from 8
constexpr uint32_t kCamera = 0x1000, kCameraAcross = 0xC, kCameraAlong = 0x12, kCameraStep = 0x14, kCameraRoutine = 0xD8,
                   kCameraDrawn = 0x4A;
constexpr uint32_t kFollowing = 0x20D984;
constexpr uint32_t kCameraEdges[2] = {0x029B60, 0x029B64};
constexpr int kPictureAcross = 0xE0;
// How far the camera went across this frame, in whole pixels: in AX here, about to be kept at its +0x90 (EBP the camera).
// Some of the backgrounds' own views (0x25D5A6, 0x25D5D8, 0x25D60A) and what is fixed to the picture are moved by it,
// not by the camera's place: a camera moved without it leaves them behind, and beyond the map's side in the end
constexpr uint32_t kCameraWent = 0x20DAB8;
constexpr uint32_t kStickOffset = 0x3C;
constexpr uint32_t kStickLeft = 4, kStickRight = 8;
// The ship's control (its object's other routine, at +0xD8): 0x21021C while the player steers it (the stick read,
// 0x210090, then its step, 0x210420; as it flies, and through its safe time once it has come in), others as it is lost
// and as a new one comes in from below the picture
constexpr uint32_t kShipControl = 0xD8, kShipSteered = 0x21021C;
// The attract show's demonstration (a byte: its number, 0 in a game; 0x210090 reads the demonstration's stick while it
// is not 0)
constexpr uint32_t kDemonstration = 0x029B82;
} // namespace spelunk::rdft

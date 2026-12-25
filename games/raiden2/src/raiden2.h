// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Raiden II's places in its program and RAM (machine/seibucop.h), with how each was found.
// (Found 2026-12-23 with the headless runner's watches (SPELUNK_WATCH=LO-HI prints each write with the frame and the
// CPU's pc) and a disassembly of the program, which is compiled C with the busy parts by hand. Addresses are the CPU's;
// words are low byte first.)
#pragma once

#include "../../../runtime/shmup.h"

#include <cstdint>

namespace spelunk::raiden2 {

// --- Free play: the board's own ---
// Both slots' coinage switches (SW1's 1 to 6) all on: the game sets 9DB2 (9832A) and Start begins a game with no coin. It
// reads them each frame
constexpr uint16_t kFreePlayBits = 0x3F;

// --- What the game is doing ---
// The attract show's step (1 to 5), 0 in a real game (9889E, 98916)
constexpr uint32_t kAttract = 0x9F54;
// The part of the game played, 0 to 10, and the times round (9B353: after 10 it goes to 0 and adds one to the loop). The
// table at 9A49C has 32 bytes for each: its map, +2 its colours, +3 its tune, +4 whether the stage's results come at its
// end. The first stage is 0 (the carrier) and 1, the sixth 6 (the way there) and 7; 10 is the ending
constexpr uint32_t kPart = 0x9F5E, kLoop = 0x9F60;
constexpr int kParts = 11, kStages = 8, kLoops = 2; // (kLoops: those named in the scores by stage)
constexpr uint8_t kStageParts[kStages] = {0, 2, 3, 4, 5, 7, 8, 9};
constexpr uint8_t kPartStages[kParts] = {0, 0, 1, 2, 3, 4, 5, 5, 6, 7, 7};
// 3 while the objects run; other values while a part is made ready and on the screens without the ships
constexpr uint32_t kPhase = 0x9F4E;
constexpr uint16_t kPhasePlayed = 3;
// Not 0 while the ships are flown by the game (off the carrier, and from one stage to the next)
constexpr uint32_t kControlsHeld = 0x9FAC;
// In a new game's routine (9AD4D: the players in it as its argument), just after it has put 0 in kPart, which it passes on
// a few instructions later. The attract show does not come here
constexpr uint32_t kNewGameBegins = 0x9AD56;

// --- The players' records (the second's follows) ---
// +0 not 0 in the game; +4 its ship; +16 the bombs, a byte each for up to eight, by kind (1 or 2), the last one used first
// (AA6B6); +1E the ships, the one flown among them (9B932 takes one away as a ship is lost, and at 0 the game is over);
// +26 the score, 32 bits (9A3D6)
constexpr uint32_t kPlayer1 = 0x9ED0, kPlayerSize = 0x3E, kShipOffset = 4, kBombsOffset = 0x16, kShipsOffset = 0x1E,
                   kScoreOffset = 0x26;
constexpr int kBombsAtStart = 3;

// --- The collisions (9D894, each frame, by the COP) ---
// The routine that tests a ship (its place in DI's list): against what flies, the two lists of bullets, then what it can
// pick up; and the one that tests only the last, which the game has for a ship that nothing can hurt
constexpr uint32_t kShipTest = 0x9DB13, kShipItemsTest = 0x9DB3E;
// The lists: a count (a word) and the objects' addresses (a word each)
struct ObjectList {
    uint32_t count, objects, most;
    HitBox::Kind kind;
};
constexpr ObjectList kLists[] = {
    {0xA04E, 0xA07A, 1, HitBox::Ship},    {0xA050, 0xA07C, 1, HitBox::Ship},
    {0xA060, 0xA28E, 30, HitBox::Bullet}, {0xA070, 0xA39A, 30, HitBox::Bullet}, // (the second: those a shot can stop)
    {0xA05C, 0xA1DE, 44, HitBox::Body}, // (what flies)
    {0xA05E, 0xA236, 44, HitBox::Ground}, // (what is on the ground: a ship is not tested against it, its shots are)
};
// An object: +6 its place down the board's picture, +A across it (words); +54 what is left of it (0: it is not tested); +56
// its box, a number: kBoxes has a word for each, 4 bytes apart, the address of its four bytes in the same 64 KB (down the
// picture then across it: where it begins from the object's place, signed, and how long it is)
constexpr uint32_t kObjectDown = 6, kObjectAcross = 0xA, kObjectLeft = 0x54, kObjectBox = 0x56;
constexpr uint32_t kBoxes = 0x10000;
// The picture's corner in the game's places (words: the COP's registers for putting sprites)
constexpr uint32_t kCornerAcross = 0x6D8, kCornerDown = 0x6DA;

// --- Touch movement 1:1 (Game::moveShip, Game::shipAt; found 2026-12-24) ---
// Each frame, once the view has moved, a ship flown by a player (A9903, its object in BP) goes up with the scroll, then by
// the stick (A6807), and is kept within the edges, from the view's corner (kViewAcross, kViewUp: what the COP is then
// given). kStepTaken is where the stick's step has been added and the edges are still to be seen to. The object's places are
// 16.16, the fraction in the word before
constexpr uint32_t kStepTaken = 0xA9916, kViewAcross = 0x9D56, kViewUp = 0x9D58;
constexpr int kAcrossEdges[2] = {0x08, 0xE8}, kUpEdges[2] = {0x10, 0x130};
constexpr double kBoxBelow = 3.5; // (the middle of its box is this far below its place)

// --- The boss ---
// The tune playing, in the Z80's RAM (a byte: the low one of the sound command 80nn): the Z80's program keeps a record of 87
// bytes for each channel with the command it plays, from 205E, and this is the third music channel's. Found: 1A is asked for
// as each stage's boss comes and at no other time (the commands logged through all eight stages)
constexpr uint32_t kTune = 0x210C;
constexpr uint8_t kBossTune = 0x1A;

} // namespace spelunk::raiden2

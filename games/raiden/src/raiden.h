// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Raiden's places in its program and RAM (machine/seibuv30.h), with how each was found.
// (Found 2026-12-23 with the headless runner's watches (SPELUNK_WATCH=LO-HI prints each write with the frame, the CPU and
// its pc) and a disassembly of the two programs, which are compiled C with the busy parts by hand. The RAM's addresses
// are the main CPU's; the sub CPU's own are given as it sees them, and its RAM begins at SeibuV30::kSub in the board's.
// Words are low byte first.)
#pragma once

#include "../../../runtime/shmup.h"

#include <cstdint>

namespace spelunk::raiden {

// --- Free play: the board's own ---
// The coinage's four switches (SW1's 2 to 5) all on: the attract show says PUSH 1P START and Start begins a game with no
// coin. The game reads them each frame
constexpr uint16_t kFreePlayBits = 0x1E;

// --- What the game is doing ---
// The part of the game played (a word). The routine at F05FA is a game: it plays the parts of the table at 0682 (8 bytes
// each: its map, the next part, and at +6 its tune and at +7 whether MISSION COMPLETED comes at its end) in order, 0 to
// 10; after 10 it goes to 1 and adds one to kLoop. Found: a game begun at each part. The first stage is 0 (the sea) and 1.
// 6 is on the way from the fifth stage to the sixth (7): the game lands the ship on the carrier, and begun at itself it
// waits for that for ever. 10 is the ending's flight home
constexpr uint32_t kPart = 0x0402, kLoop = 0x041C;
constexpr int kParts = 11, kStages = 8, kLoops = 2; // (kLoops: those named in the scores by stage)
constexpr uint8_t kStageParts[kStages] = {0, 2, 3, 4, 5, 7, 8, 9};
constexpr uint8_t kPartStages[kParts] = {0, 0, 1, 2, 3, 4, 5, 5, 6, 7, 7};
// 0 while a part is made ready and in the screens without the ships; the objects run and are tested when it is not
constexpr uint32_t kPhase = 0x0406;
// Not 0 in the attract show's demonstrations (the score is not counted then: F29C7)
constexpr uint32_t kDemo = 0x040A;
// Not 0 while the ships are flown by the game (off the carrier, and from one stage to the next)
constexpr uint32_t kControlsHeld = 0x041E;
// In a new game's routine, just after it has put 0 in kPart, with 0 in AW too, which the next instructions pass to the
// routine that sets the enemies' script (F3118). The attract show does not come here
constexpr uint32_t kNewGameBegins = 0xF060D;

// --- The players' records (the second's follows) ---
// +0 not 0 in the game; +2 the ships, the one flown among them (F0F6E takes one away as a ship is lost, and at 0 the game is
// over); +10 the bombs (a word each); +1E the score, 32 bits (F29D1)
constexpr uint32_t kPlayer1 = 0x0B83, kPlayerSize = 0x26, kShipsOffset = 2, kBombsOffset = 0x10, kScoreOffset = 0x1E;
// The first ship's object, and the objects' size: its first byte is 0 when it is not there
constexpr uint32_t kShip1 = 0x11BA, kObjectSize = 0x70;

// --- Touch movement 1:1 (Game::moveShip, Game::shipAt; found 2026-12-24) ---
// Each frame, once the view has moved, a ship flown by a player (F6A9C, its object in BP) goes up with the scroll, then by
// the stick (F6B7E), and is kept within the edges, from the view's corner. kStepTaken is where the stick's step has been
// added and the edges are still to be seen to. Its place in its object: whole pixels and, for each, the sixteenths left over
constexpr uint32_t kStepTaken = 0xF6AB4;
// Just before it (F6A54) the game reads the player's controls, from the port itself: the view has moved by then, by
// kMovedAcross and kMovedAlong (words)
constexpr uint32_t kControlsRead = 0xF6A5E, kMovedAcross = 0x0D50, kMovedAlong = 0x0D52;
constexpr uint32_t kAcrossOffset = 2, kUpOffset = 4, kAcrossFraction = 0x38, kUpFraction = 0x3A;
constexpr int kAcrossEdges[2] = {0x1C, 0xE4}, kUpEdges[2] = {0x10, 0xE8};
constexpr int kBoxBelow = 7; // (the middle of its box is this far below its place)

// --- The collisions: the sub CPU's work ---
// The main CPU sends it lists of the objects by kind every other frame, and it tests one list against another (FC87C) and
// sends them back. Two of its routines are used only for a ship: against what flies, and against the bullets. Each ends in
// CLC and RET (nothing hit); what a ship picks up is another routine's
constexpr uint32_t kShipBodiesTest = 0xFCB0A, kShipBulletsTest = 0xFCB68, kNothingHit = 0xFCB66;
// Each list has a count (a word) and boxes of 18 bytes: +0 the place across the screen, +2 the place up it, +E the size up
// it, +10 the size across it (found: drawn over the picture, they lie on their objects)
struct BoxList {
    uint32_t count, boxes, most;
    HitBox::Kind kind;
};
constexpr uint32_t kBoxSize = 0x12;
constexpr BoxList kBoxLists[] = {
    {0x0414, 0x095C, 1, HitBox::Ship},    {0x0416, 0x096E, 1, HitBox::Ship},  {0x041E, 0x0A34, 20, HitBox::Bullet},
    {0x0420, 0x0B9C, 44, HitBox::Body}, // (what flies)
    {0x0422, 0x0EB4, 24, HitBox::Body}, // (what is on the ground: a ship is not tested against it, its shots are)
};
// The picture's corner in the game's places (words), and the first line of the board's that is shown
constexpr uint32_t kCameraAcross = 0x0D4C, kCameraAlong = 0x0D4E;
constexpr int kFirstLine = 16;

// --- The boss ---
// The tune playing, in the Z80's RAM (a byte: the low one of the sound command 84nn): the Z80's program keeps a record of
// 4F bytes for each channel with the command it plays, and this is the third music channel's (the first is lent to the
// effects, and 2022 is only the last command of any kind). Found: 15 is asked for as each stage's boss comes and at no
// other time (the commands logged through all eight stages)
constexpr uint32_t kTune = 0x20FD;
constexpr uint8_t kBossTune = 0x15;

} // namespace spelunk::raiden

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Raiden DX's places in its program and RAM (machine/seibucop.h), with how each was found.
// (Found 2026-12-23 from Raiden II's, the same routines at other places, and with the headless runner's watches (SPELUNK_WATCH=LO-HI prints each write with the frame and the
// CPU's pc) and a disassembly of the program, which is compiled C with the busy parts by hand. Addresses are the CPU's;
// words are low byte first.)
#pragma once

#include "../../../runtime/shmup.h"

#include <cstdint>

namespace spelunk::raidendx {

// --- Free play: the board's own ---
// Both slots' coinage switches (SW1's 1 to 6) all on: the game sets A21C (7FF87) and Start begins a game with no coin. It
// reads them each frame
constexpr uint16_t kFreePlayBits = 0x3F;

// --- What the game is doing ---
// The attract show's step (1 to 5), 0 in a real game (80548, 805A6)
constexpr uint32_t kAttract = 0xA604;
// The mission: Alpha (0), Bravo (1) or Charlie (2). The part of it played, and Charlie's times round (82E6B). Each mission has
// a table of its parts, 8 bytes each, at 81C5E, 81C86 and 81CBE: +2 its colours, +3 its tune, +5 what follows it (0: the next
// part; 1: Charlie's first again, a time round more; 2: Bravo, 3: Charlie, for one good enough, or else the end; 4: an ending
// or the extra stage), +6 whether the stage's results come before it. Alpha is one long stage of five parts. Bravo's and
// Charlie's first stage is 0 (the carrier) and 1, and Bravo's 6 is the way to Charlie's 7; Charlie's sixth stage is 6 (the way
// there) and 7, its extra one 10, and 11 and 12 are its endings
constexpr uint32_t kMission = 0xA612, kPart = 0xA60E, kLoop = 0xA610;
constexpr int kMissions = 3, kLoops = 2; // (kLoops: those named in the scores by stage)
struct Start {
    const char *name;
    uint8_t mission, part;
};
constexpr Start kStarts[] = {
    {"Alpha", 0, 0}, // (its later parts have no start of their own: their colours come as the part before is flown)
    {"Bravo, stage 1", 1, 0},  {"Bravo, stage 2", 1, 2},  {"Bravo, stage 3", 1, 3},  {"Bravo, stage 4", 1, 4},  {"Bravo, stage 5", 1, 5},
    {"Charlie, stage 1", 2, 0}, {"Charlie, stage 2", 2, 2}, {"Charlie, stage 3", 2, 3}, {"Charlie, stage 4", 2, 4}, {"Charlie, stage 5", 2, 5},
    {"Charlie, stage 6", 2, 7}, {"Charlie, stage 7", 2, 8}, {"Charlie, stage 8", 2, 9}, {"Charlie, extra stage", 2, 10},
};
constexpr int kStages = static_cast<int>(sizeof kStarts / sizeof kStarts[0]);
// 3 while the objects run; other values while a part is made ready and on the screens without the ships
constexpr uint32_t kPhase = 0xA5FC;
constexpr uint16_t kPhasePlayed = 3;
// The missions to pick from (83E71): 2 with no player in the game yet and the attract show over. It reads left, right and
// Start, and none of the other buttons
constexpr uint16_t kPhaseShown = 2;
// Not 0 while the ships are flown by the game (off the carrier, and from one stage to the next)
constexpr uint32_t kControlsHeld = 0xA776;
// In a new game's routine (827CA: the players in it as its argument), just after it has put 0 in kPart; the mission is the one
// picked on the screen before, and is not read until after. The attract show does not come here
constexpr uint32_t kNewGameBegins = 0x827D9;

// --- The players' records (the second's follows) ---
// +0 not 0 in the game; +4 its ship; +16 the bombs, a byte each for up to eight, by kind (1 or 2), the last one used first
// (933BC); +1E the ships, the one flown among them (839E4 takes one away as a ship is lost, and at 0 the game is over);
// +26 the score, 32 bits (81BED)
constexpr uint32_t kPlayer1 = 0xA536, kPlayerSize = 0x62, kShipOffset = 4, kBombsOffset = 0x16, kShipsOffset = 0x1E,
                   kScoreOffset = 0x26;
constexpr int kBombsAtStart = 3;

// --- The collisions (8602C, each frame, by the COP) ---
// The routine that tests a ship (its record in BP): against what flies, the two lists of bullets, then, from the second
// address, what it can pick up and what only takes note of it
constexpr uint32_t kShipTest = 0x862AB, kShipItemsTest = 0x862C9;
// The lists: a count (a word) and the objects' addresses (a word each)
struct ObjectList {
    uint32_t count, objects, most;
    HitBox::Kind kind;
};
constexpr ObjectList kLists[] = {
    {0xA87C, 0xA8AA, 1, HitBox::Ship},    {0xA87E, 0xA8AC, 1, HitBox::Ship},
    {0xA88E, 0xAABE, 40, HitBox::Bullet}, {0xA89E, 0xABDE, 40, HitBox::Bullet}, // (the second: those a shot can stop)
    {0xA88A, 0xAA0E, 44, HitBox::Body}, // (what flies)
    {0xA88C, 0xAA66, 44, HitBox::Ground}, // (what is on the ground: a ship is not tested against it, its shots are)
};
// An object: +6 its place down the board's picture, +A across it (words); +54 what is left of it (0: it is not tested); +56
// its box, a number: kBoxes has a word for each, 4 bytes apart, the address of its four bytes in the same 64 KB (down the
// picture then across it: where it begins from the object's place, signed, and how long it is)
constexpr uint32_t kObjectDown = 6, kObjectAcross = 0xA, kObjectLeft = 0x54, kObjectBox = 0x56;
constexpr uint32_t kBoxes = 0x10000;
// The picture's corner in the game's places (words: the COP's registers for putting sprites)
constexpr uint32_t kCornerAcross = 0x6D8, kCornerDown = 0x6DA;

// --- Touch movement 1:1 (Game::moveShip, Game::shipAt; found 2026-12-24) ---
// Raiden II's (games/raiden2/src/raiden2.h), at other places: a ship flown by a player (87A79, its object in BP) goes up
// with the scroll, then by the stick (8F99F), and is kept within the same edges, from the view's corner (kViewAcross,
// kViewUp). kStepTaken is where the stick's step has been added and the edges are still to be seen to. The object's places
// are 16.16, the fraction in the word before
constexpr uint32_t kStepTaken = 0x87A92, kViewAcross = 0xA1A6, kViewUp = 0xA1A8;
constexpr int kAcrossEdges[2] = {0x08, 0xE8}, kUpEdges[2] = {0x10, 0x130};
constexpr double kBoxBelow = 3.5; // (the middle of its box is this far below its place)

// --- The boss ---
// The tune playing, in the Z80's RAM (a byte: the low one of the sound command 80nn): the Z80's program keeps a record of 87
// bytes for each channel with the command it plays, from 2063, and this is the third music channel's. Found: 1A is asked for
// as the boss of each stage comes, Alpha's too, 16 as the extra stage's does, and neither at any other time (the commands
// logged from every start)
constexpr uint32_t kTune = 0x2111;
constexpr uint8_t kBossTune = 0x1A, kExtraBossTune = 0x16;
// (Alpha's boss comes some 41,700 frames in, twelve and a half minutes: the longest way to one)
constexpr uint32_t kBossTrip = 50000;

} // namespace spelunk::raidendx

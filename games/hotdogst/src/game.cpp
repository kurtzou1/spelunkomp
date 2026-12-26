// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Hotdog Storm: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/shmup.h"
#include "hotdogst.h"
#include <algorithm>
#include <cmath>

namespace spelunk {

namespace {
    int Word(const Board &board, uint32_t address) {
        const uint8_t *p = &board.ram[address & 0xFFFF];
        return (p[0] << 8) | p[1];
    }
    void SetWord(Board &board, uint32_t address, int value) {
        board.ram[address & 0xFFFF] = static_cast<uint8_t>(value >> 8);
        board.ram[(address + 1) & 0xFFFF] = static_cast<uint8_t>(value);
    }
    uint8_t &Byte(Board &board, uint32_t address) {
        return board.ram[address & 0xFFFF];
    }
    uint32_t Long(const Board &board, uint32_t address) {
        return static_cast<uint32_t>(Word(board, address)) << 16 | static_cast<uint32_t>(Word(board, address + 2));
    }

    // "Out of harm" (shmup::Facts::safeSwitch, before each frame): the ship's own bit for it (the one its first
    // moments set) held, and those moments counted out, so that it does not blink. Off, the bit is let go where the
    // game itself would have let it go: what is kept is the game's own state, so a state loaded or rolled back is right
    void SafeSwitch(Board &board, bool on) {
        using namespace hotdogst;
        struct Player { uint32_t ship, task; uint8_t flying; };
        for (const Player &p : {Player{kShip1, kShipTask1, 1}, Player{kShip2, kShipTask2, 2}}) {
            if (!Long(board, p.task) || !(Word(board, p.ship) & 0x8000) || (Byte(board, p.task + kTaskFlags) & kTaskHit) ||
                (Byte(board, kFlying) & p.flying)) {
                continue; // (no ship, one hit, or one flying in or off: its frame count is its flight's)
            }
            uint8_t &flags = Byte(board, p.ship);
            if (on) {
                flags = static_cast<uint8_t>(flags | kUnharmed | kShown);
                if (Word(board, p.task + kTaskFrames) < kSafeEnd) {
                    SetWord(board, p.task + kTaskFrames, kSafeEnd);
                }
            } else if ((flags & kUnharmed) && Word(board, p.task + kTaskFrames) >= kSafeEnd) {
                flags = static_cast<uint8_t>(flags & ~kUnharmed);
            }
        }
    }

    // An object's box as the hit test reads it (00A770), on the board's picture: its reaches from where it is, in
    // 64ths of a pixel, and the picture's shift and flip (hotdogst.h: kShift)
    HitBox Box(const Board &board, uint32_t at, HitBox::Kind kind) {
        using namespace hotdogst;
        const int a = Word(board, at + 4), b = Word(board, at + 6);
        const int shift = static_cast<int16_t>(Word(board, kShift));
        const float x0 = 448.0f - (a + Word(board, at + 0x1A)) / 64.0f, x1 = 448.0f - (a - Word(board, at + 0x18)) / 64.0f;
        const float y0 = 368.0f + shift - (b + Word(board, at + 0x1E)) / 64.0f, y1 = 368.0f + shift - (b - Word(board, at + 0x1C)) / 64.0f;
        return {x0, y0, x1, y1, kind};
    }
    // Whether the test takes the object: in use, not hit already, a box, not past the picture's edge
    bool Tested(const Board &board, uint32_t at, int mask) {
        const int flags = Word(board, at);
        return (flags & 0x8000) && !(flags & mask) && Word(board, at + 4) < hotdogst::kPastEdge &&
               (Word(board, at + 0x18) | Word(board, at + 0x1A) | Word(board, at + 0x1C) | Word(board, at + 0x1E)) != 0;
    }

    // The boxes the hit test (00A322) takes, read as it is entered (shmup::Facts::hitTest)
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace hotdogst;
        if (Word(board, kBossStep) >= 2) {
            return; // (the boss beaten: nothing is tested)
        }
        for (int n = 0; n < kGroundCount; n++) {
            const uint32_t at = kGround + static_cast<uint32_t>(n) * kObjectSize;
            if (Tested(board, at, 0x100)) {
                out.push_back(Box(board, at, HitBox::Ground));
            }
        }
        for (int n = 0; n < kBodyCount; n++) {
            const uint32_t at = kBodies + static_cast<uint32_t>(n) * kObjectSize;
            if (Tested(board, at, 0x1FF) && Word(board, at + 0x12) != 0xFFFF) {
                out.push_back(Box(board, at, HitBox::Body));
            }
        }
        for (int n = 0; n < kBigBodyCount; n++) {
            const uint32_t at = kBigBodies + static_cast<uint32_t>(n) * kObjectSize;
            if (Tested(board, at, 0x1FF) && !(Word(board, at + 0x2E) & 0x8000)) {
                out.push_back(Box(board, at, HitBox::Body));
            }
        }
        struct Shots { uint32_t at; int count; };
        for (const Shots &s : {Shots{kShots1, kShotCount}, Shots{kMoreShots1, kMoreShotCount}, Shots{kShots2, kShotCount},
                               Shots{kMoreShots2, kMoreShotCount}}) {
            for (int n = 0; n < s.count; n++) {
                const uint32_t at = s.at + static_cast<uint32_t>(n) * kObjectSize;
                if (Tested(board, at, 0x100)) {
                    out.push_back(Box(board, at, HitBox::Shot));
                }
            }
        }
        for (int n = 0; n < kBulletCount; n++) {
            const uint32_t at = kBullets + static_cast<uint32_t>(n) * kObjectSize;
            if (Tested(board, at, 0x1FF)) {
                out.push_back(Box(board, at, HitBox::Bullet));
            }
        }
        for (uint32_t ship : {kShip1, kShip2}) {
            if (Tested(board, ship, 0x1FF)) {
                out.push_back(Box(board, ship, HitBox::Ship));
            }
        }
    }

    // Touch movement 1:1. Player 1's ship steered by the player: a game played, the ship's task there, the ship not hit,
    // not flying in or off, and the boss not beaten (from then the task flies the ship off: 00E470). (Not by the object's
    // bit 15: it is the one a new ship blinks with)
    bool Steered(const Board &board) {
        using namespace hotdogst;
        return Word(board, kMode) == kModeGame && Long(board, kShipTask1) && !(board.ram[(kShipTask1 + kTaskFlags) & 0xFFFF] & kTaskHit) &&
               !(board.ram[kFlying & 0xFFFF] & 1) && Word(board, kBossStep) < 3;
    }
    // Where the picture's shift goes, player 1's ship at `across` (+6), as 00DAF4 has it: towards a quarter of where the
    // ship is across (with player 2 in, the middle of the two ships), less 0x40. False while the stage holds the picture
    bool ShiftToward(const Board &board, int across, int &toward) {
        using namespace hotdogst;
        if (board.ram[kShiftHeld & 0xFFFF] & 0x80) {
            return false;
        }
        const int other = Word(board, kShip2 + 6);
        int at = across & 0xFFFF;
        if (at == 0) {
            at = other;
        } else if (other != 0) {
            at = ((at + other) & 0xFFFF) >> 1;
        }
        toward = (static_cast<int16_t>(at) >> 8) - kShiftLess;
        return at != 0;
    }
    // The middle of player 1's ship's box in the picture, as hitBoxes has it (Box), from its place and the shift
    float AlongInPicture(const Board &board, int along) {
        using namespace hotdogst;
        return 448.0f - (static_cast<float>(along) + (Word(board, kShip1 + 0x1A) - Word(board, kShip1 + 0x18)) / 2.0f) / 64.0f;
    }
    float AcrossInPicture(const Board &board, int across, int shift) {
        using namespace hotdogst;
        return 368.0f + static_cast<float>(shift) -
               (static_cast<float>(across) + (Word(board, kShip1 + 0x1E) - Word(board, kShip1 + 0x1C)) / 2.0f) / 64.0f;
    }
    // Player 1's ship's place exactly (Game::shipAt): its box's middle, while it is steered
    bool ShipAt(const Board &board, float &x, float &y) {
        using namespace hotdogst;
        if (!Steered(board)) {
            return false;
        }
        x = AlongInPicture(board, Word(board, kShip1 + 4));
        y = AcrossInPicture(board, Word(board, kShip1 + 6), static_cast<int16_t>(Word(board, kShift)));
        return true;
    }
    // Touch movement 1:1 (Game::moveShip): player 1's ship put where its box's middle is at (x, y) in the picture, within
    // the steering's edges (in the picture the same wherever the shift is). The game moves the picture's shift one a
    // frame towards where the ship is (ShiftToward), which the stick's step never outruns: so the shift is put where the
    // ship's place leads it, as the stick would have left it, and the frame's end leaves it there. The place is the one
    // that leads the shift there after the game's own step (the stick as the frame before had it: the port holds the
    // stick the way it moves the ship), so that the ship is drawn where it was put and its step in the picture is the game's
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        using namespace hotdogst;
        if (!Steered(board)) {
            return false;
        }
        const float alongMiddle = (Word(board, kShip1 + 0x1A) - Word(board, kShip1 + 0x18)) / 2.0f;
        const float acrossMiddle = (Word(board, kShip1 + 0x1E) - Word(board, kShip1 + 0x1C)) / 2.0f;
        const int along = std::clamp(static_cast<int>(std::lround((448.0f - x) * 64.0f - alongMiddle)), kAlongEdges[0], kAlongEdges[1]);
        y = std::clamp(y, AcrossInPicture(board, kAcrossEdgesAt[1], 0), AcrossInPicture(board, kAcrossEdgesAt[0], 0));
        // (the game's step across this frame: the stick held the way to where the ship is put, where that is further than
        // a step less the port's half a pixel, which only a pushed one is; otherwise the way it was held the frame before)
        int step = 0;
        if (put) {
            const int direction = Word(board, kShip1 + kShipDirection) & 0xFF, speed = static_cast<int16_t>(Word(board, kShip1 + kShipSpeed));
            const float least = static_cast<float>((kDiagonal * speed) >> 5) / 64.0f - 0.5f;
            const auto way = [least](float asked, float now, int before) {
                return asked - now >= least ? -1 : now - asked >= least ? 1 : before; // (the picture's way is the place's less)
            };
            const auto sign = [](int n) { return (n > 0) - (n < 0); };
            const bool held = direction < kDirectionNone;
            const int acrossWay = way(y, AcrossInPicture(board, Word(board, kShip1 + 6), static_cast<int16_t>(Word(board, kShift))),
                                      held ? sign(kAcrossTimes[direction >> 3]) : 0);
            const int alongWay = way(x, AlongInPicture(board, Word(board, kShip1 + 4)), held ? sign(kAlongTimes[direction >> 3]) : 0);
            step = (acrossWay * (alongWay ? kDiagonal : kStraight) * speed) >> 5;
        }
        const auto acrossBy = [&y, acrossMiddle](int shift) {
            return static_cast<int>(std::lround((368.0f + static_cast<float>(shift) - y) * 64.0f - acrossMiddle));
        };
        const int shiftNow = static_cast<int16_t>(Word(board, kShift)), acrossNow = Word(board, kShip1 + 6);
        int shift = shiftNow, toward = 0;
        if (ShiftToward(board, acrossBy(shiftNow), toward)) {
            // (of the shifts the picture can have, the one the place put by it leads to; the nearest the ship's place now,
            // where two do)
            bool found = false;
            for (int s = -0x80; s < 0x80; s++) {
                if (ShiftToward(board, acrossBy(s) + step, toward) && toward == s &&
                    (!found || std::abs(acrossBy(s) - acrossNow) < std::abs(acrossBy(shift) - acrossNow))) {
                    shift = s;
                    found = true;
                }
            }
        }
        const int across = std::clamp(acrossBy(shift), kAcrossEdgesAt[0] + shift * 64, kAcrossEdgesAt[1] + shift * 64);
        x = AlongInPicture(board, along);
        y = AcrossInPicture(board, across, shift);
        if (put) {
            SetWord(board, kShip1 + 4, along);
            SetWord(board, kShip1 + 6, across);
            if (shift != shiftNow) {
                // (the edges with it, as the frame's end sets them: this frame's steering keeps the ship within them)
                SetWord(board, kShift, shift);
                SetWord(board, kAcrossEdges[0], kAcrossEdgesAt[0] + shift * 64);
                SetWord(board, kAcrossEdges[1], kAcrossEdgesAt[1] + shift * 64);
            }
        }
        return true;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace hotdogst;
        shmup::Facts f;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5"};
        f.startAgain = 30; // (the attract show answers a credit's first Start with the title: a second begins the game)
        f.newGame = shmup::HookAt(kNewGame);
        f.beginStage = shmup::HookAt(kBeginStage);
        f.stageWord = kStage;
        // (the stage chosen put where the new game has just put 0: its routine, started next, sets that stage up)
        f.newGameStage = [](M68K &, Board &board, int stage) {
            SetWord(board, kStage, stage);
            SetWord(board, kStagesPlayed, stage);
        };
        f.bossWord = kBossStep;
        f.ships = kShips1 + 1;
        f.shipsKept = 2;
        f.bombs = kBombs1 + 1;
        f.bombsMax = kBombsSet + 1; // (as many as a new ship is given)
        f.safeSwitch = SafeSwitch;
        f.hitBoxes = HitBoxes;
        f.hitTest = shmup::HookAt(kHitTest);
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(kCredits, f);
        // (in play: mode 3, a game; not set as the facts' mode word, which would leave the new game's routine, mode
        // 3's own first frame, alone)
        g.playing = [](Board &board) { return Word(board, kMode) == kModeGame; };
        // (the score by stage: a game, its continue too)
        g.score = [](const Board &board) -> long long {
            return Word(board, kMode) == kModeGame ? FromBcd(static_cast<uint32_t>(Word(board, kScore1)) << 16 | static_cast<uint32_t>(Word(board, kScore1 + 2))) : -1;
        };
        g.stage = [](const Board &board) { return Word(board, kMode) == kModeGame && Word(board, kStage) < kStages ? Word(board, kStage) : -1; };
        g.stageNames = f.stages;
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        return g;
    }();
    return game;
}

} // namespace spelunk

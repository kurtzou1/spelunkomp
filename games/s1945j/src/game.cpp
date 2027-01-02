// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Strikers 1945 (Japan): the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/psikyo_touch.h"
#include "../../../runtime/shmup.h"
#include "s1945j.h"

#include <algorithm>


namespace spelunk {

namespace {

    uint16_t Word(const Board &board, uint32_t address) {
        const uint32_t at = address & 0x1FFFF;
        return static_cast<uint16_t>((board.ram[at] << 8) | board.ram[at + 1]);
    }
    int16_t Signed(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Word(board, address));
    }
    int32_t Long(const Board &board, uint32_t address) {
        return static_cast<int32_t>((static_cast<uint32_t>(Word(board, address)) << 16) | Word(board, address + 2));
    }
    // A box of the game's own picture (x across its 224, y down its 320: the monitor stands on its side), its far sides
    // included, as the board's 320 x 224 picture holds it: the game's y runs along the board's x and its x down the
    // board's y
    // (found by drawing the boxes on the board's pictures: the bullets' fans and the ship matched)
    void Inclusive(int x0, int y0, int x1, int y1, HitBox::Kind kind, std::vector<HitBox> &out) {
        out.push_back({static_cast<float>(y0), static_cast<float>(x0), static_cast<float>(y1 + 1),
                       static_cast<float>(x1 + 1), kind});
    }
    uint16_t ProgramWord(const Board &board, uint32_t address) {
        if (address + 1 >= board.program.size()) {
            return 0;
        }
        return static_cast<uint16_t>((board.program[address] << 8) | board.program[address + 1]);
    }
    // A box whose four words (x0, y0, x1, y1) are at the address
    void WordBox(const Board &board, uint32_t at, HitBox::Kind kind, std::vector<HitBox> &out) {
        Inclusive(Signed(board, at), Signed(board, at + 2), Signed(board, at + 4), Signed(board, at + 6), kind, out);
    }
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace s1945j;
        // The ships': the wide box and the tall one (the game tests a bullet against both: 001674 on)
        for (uint32_t i = 0; i < 2; i++) {
            const uint32_t at = kPlayers + i * kPlayerSize;
            if ((Word(board, at + 0x3A) & 0x11) == 0x11) {
                WordBox(board, at + 0x54, HitBox::Ship, out);
                WordBox(board, at + 0x5C, HitBox::Ship, out);
            }
        }
        // The enemy bullets': a point moved on by its speed before it is tested (001582), the box about that
        for (uint32_t i = 0; i < kBulletCount; i++) {
            const uint32_t at = kBullets + i * kBulletSize;
            if (Signed(board, at + 0x10) < 0) {
                continue;
            }
            // (the position is a 16.16 number and its speed is added in the frame's work before the test)
            const int x = (Long(board, at) + Long(board, at + 8)) >> 16;
            const int y = (Long(board, at + 4) + Long(board, at + 0xC)) >> 16;
            Inclusive(x + Signed(board, at + 0x16), y + Signed(board, at + 0x18), x + Signed(board, at + 0x1A),
                      y + Signed(board, at + 0x1C), HitBox::Bullet, out);
        }
        // The enemies': each live task's boxes (0112C0 on), where the shots hurt it, and where it hurts the ship
        for (uint32_t i = 0; i < kTaskCount; i++) {
            const uint32_t at = kTasks + i * kTaskSize;
            const uint32_t flags = Word(board, at + 0xE2) & 3;
            const uint32_t table = (static_cast<uint32_t>(Word(board, at + 0xD0)) << 16) | Word(board, at + 0xD2);
            if (flags == 0 || (Word(board, at + 0x5C) == 0 && Word(board, at + 0x5E) == 0) || table == 0 ||
                table >= board.program.size()) {
                continue;
            }
            const int x = Signed(board, at + 0x9C), y = Signed(board, at + 0xA0);
            const uint32_t first = Word(board, at + 0xDA), count = Word(board, at + 0xD8);
            for (uint32_t n = first; n < first + count && n < first + 8; n++) {
                const uint32_t entry = table + 0xE + n * 8;
                const int x0 = std::max(4, x + static_cast<int16_t>(ProgramWord(board, entry)));
                const int y0 = std::max(0, y + static_cast<int16_t>(ProgramWord(board, entry + 2)));
                const int x1 = std::min(0xDC, x + static_cast<int16_t>(ProgramWord(board, entry + 4)));
                const int y1 = std::min(0x13C, y + static_cast<int16_t>(ProgramWord(board, entry + 6)));
                if (x1 > x0 && y0 < y1) {
                    Inclusive(x0, y0, x1, y1, flags & 2 ? HitBox::Body : HitBox::Ground, out);
                }
            }
        }
        // The player's shots': the box the game keeps about each, where one is in use and on the screen
        for (uint32_t i = 0; i < kShotCount; i++) {
            const uint32_t at = kShots + i * kShotSize;
            if (Word(board, at + 0x20) == 0xFFFF) {
                continue;
            }
            // (the position, two 16.16 longs at +8 and +0xC, moves on by the speed at +0x10 and +0x14 in the frame's
            // work,
            // and the box is the offsets at +0x24 about it)
            const int px = (Long(board, at + 8) + Long(board, at + 0x10)) >> 16;
            const int py = (Long(board, at + 0xC) + Long(board, at + 0x14)) >> 16;
            const int x0 = px + Signed(board, at + 0x24), y0 = py + Signed(board, at + 0x26);
            const int x1 = px + Signed(board, at + 0x28), y1 = py + Signed(board, at + 0x2A);
            if (x1 > x0 && y1 > y0 && x1 >= 0 && x0 < 224 && y1 >= 0 && y0 < 320) {
                Inclusive(x0, y0, x1, y1, HitBox::Shot, out);
            }
        }
    }

    // Touch movement 1:1 (runtime/psikyo_touch.h): player 1's ship, while the player steers it
    bool TouchShip(const Board &board, psikyo::TouchShip &s) {
        using namespace s1945j;
        if ((Word(board, kPlayers + 0x3A) & (kShipFlown | kShipNotSteered)) != kShipFlown || !(Word(board, kSteering) & 1) ||
            (Word(board, kPlayers + 0x68) & kShipHeld)) {
            return false;
        }
        const auto box = [&](int at) { return static_cast<int>(Signed(board, kPlayers + kBoxFrom + at)); };
        s = {kPlayers + 4, kPlayers, {box(2), box(6)}, {box(0), box(4)}, {kEdgesUp[0], kEdgesUp[1]}, {kEdgesAcross[0], kEdgesAcross[1]}};
        return true;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        psikyo::TouchShip s;
        if (!TouchShip(board, s)) {
            return false;
        }
        psikyo::TouchShipAt(board, s, x, y);
        return true;
    }
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        psikyo::TouchShip s;
        if (!TouchShip(board, s)) {
            return false;
        }
        psikyo::TouchMoveShip(board, s, x, y, put);
        return true;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace s1945j;
        shmup::Facts f;
        f.startAgain = 30;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Stage 7", "Stage 8",
                    "2nd loop, stage 1", "2nd loop, stage 2", "2nd loop, stage 3", "2nd loop, stage 4",
                    "2nd loop, stage 5", "2nd loop, stage 6", "2nd loop, stage 7", "2nd loop, stage 8"};
        f.stagesPerLoop = kStages;
        f.newGame = shmup::HookAt(kNewGame);
        f.stageWord = kStage;
        f.modeWord = kMode;
        f.playModes = {kModePlay};
        f.beginStage = shmup::HookAt(kStageBegins);
        f.newGameStage = [](M68K &, Board &board, int stage) {
            if (stage <= 0 || stage >= 2 * kStages) {
                return;
            }
            const uint32_t at = kStage & 0x1FFFF;
            board.ram[at] = 0;
            board.ram[at + 1] = static_cast<uint8_t>(stage);
        };
        f.ships = kShips;
        f.shipsBytes = 2;
        f.shipsKept = 2;
        f.bombs = kBombs;
        f.bombsHeld = 2;
        f.safeFrames = kSafeFrames;
        f.safeFramesBytes = 2;
        f.safeFramesHeld = 0x12C;
        f.bossOn = [](const Board &board) { return board.ram[kBossMark & 0x1FFFF] != 0; };
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Shot | 1u << HitBox::Ground;
        f.hitTest = shmup::HookAt(kHitTest);
        Game g = shmup::MakeGame(kCredits, f);
        // (the score by stage, while a stage is begun, played or ended: kMode 2, 1, or 0x40, 0x100, 0x200; not the
        // attract show's 4 and 8, nor the ship's choice, 0x10 and 0x20, where a continue waits too. The stage is the
        // place in the game: the first stages come in a shuffled order)
        static constexpr auto playing = [](const Board &board) {
            const uint16_t mode = Word(board, kMode);
            return mode == 1 || mode == 2 || mode == 0x40 || mode == 0x100 || mode == 0x200;
        };
        g.score = [](const Board &board) -> long long { return playing(board) ? static_cast<long long>(static_cast<uint32_t>(Long(board, kScore1))) : -1; };
        g.stage = [](const Board &board) { return playing(board) && Word(board, kStage) < 16 ? static_cast<int>(Word(board, kStage)) : -1; };
        g.stageFollowed = false;
        g.stageNames = f.stages;
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            AddHook(shmup::HookAt(kStageBegan), "s1945j: a stage has begun", [](M68K &cpu) {
                cpu.bus.Write8(kBossMark, 0);
                return false;
            });
            AddHook(shmup::HookAt(kSoundCommand), "s1945j: the stage script's music", [](M68K &cpu) {
                const uint32_t tune = cpu.bus.Read16(cpu.a[0]);
                if (tune >= kBossTuneFirst && tune <= kBossTuneLast) {
                    cpu.bus.Write8(kBossMark, 1);
                } else if ((tune >= kStageTuneFirst && tune <= kStageTuneLast) || tune == kClearTune) {
                    cpu.bus.Write8(kBossMark, 0);
                }
                return false;
            });
        };
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        // (CHARGE held as long as it takes, and no longer than a moment with no support to charge)
        g.touchCharged = [](const Board &board) {
            const int state = Word(board, s1945j::kChargeState);
            return state == 0 || (state & s1945j::kCharged) != 0;
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

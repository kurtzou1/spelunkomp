// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Tengai: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/psikyo_touch.h"
#include "../../../runtime/shmup.h"
#include "tengai.h"

#include <algorithm>

namespace spelunk {

namespace {
    // (RAM is 128 KB, big-endian)
    int Word(const Board &board, uint32_t address) {
        const uint8_t *p = &board.ram[address & 0x1FFFF];
        return static_cast<int16_t>((p[0] << 8) | p[1]);
    }
    uint32_t Long(const Board &board, uint32_t address) {
        const uint8_t *p = &board.ram[address & 0x1FFFF];
        return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3];
    }
    // The game's places are a monitor's on its side: the word it calls the row (+0) is the picture's line, the column (+4)
    // the picture's pixel along it. Both ends of a box are in it, so the picture's end is one more
    void Box(std::vector<HitBox> &out, int row0, int col0, int row1, int col1, HitBox::Kind kind) {
        out.push_back({static_cast<float>(col0), static_cast<float>(row0), static_cast<float>(col1 + 1), static_cast<float>(row1 + 1), kind});
    }
    // The boxes the game tests, read as the board is after a frame
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace tengai;
        // The enemies: those whose body hurts the ship, then those only the shots hurt (the flag word at +0xE4)
        for (int pass = 0; pass < 2; pass++) {
            for (int n = 0; n < kTaskCount; n++) {
                const uint32_t task = kTasks + static_cast<uint32_t>(n) * kTaskSize;
                const uint32_t block = Long(board, task + 12);
                if (block == 0 || (block >> 16) != 0xFFFF) {
                    continue;
                }
                const uint32_t e = 0xFF0000 + (block & 0xFFFF);
                const int flags = Word(board, e + kEnemyFlags) & 0xFFFF;
                const int count = Word(board, e + kEnemyBoxCount);
                const uint32_t list = Long(board, e + kEnemyBoxes);
                if (flags == 0 || count <= 0 || count > 8 || Long(board, e + kEnemyHurtBy) == 0 ||
                    list + 8u * static_cast<uint32_t>(count) > board.program.size()) {
                    continue;
                }
                const bool body = (flags & 2) != 0;
                if (!((flags & 1) || body) || body != (pass == 0)) {
                    continue;
                }
                const int row = Word(board, e + kEnemyPlaceRow), col = Word(board, e + kEnemyPlaceCol);
                for (int i = 0; i < count; i++) {
                    const uint8_t *r = &board.program[list + 8u * static_cast<uint32_t>(i)];
                    auto w = [&](int k) { return static_cast<int16_t>((r[k * 2] << 8) | r[k * 2 + 1]); };
                    // (the game keeps the rows within 4 and 220 and the columns within 0 and 316 as it tests)
                    int r0 = std::max(row + w(0), 4), c0 = std::max(col + w(1), 0), r1 = std::min(row + w(2), 0xDC), c1 = std::min(col + w(3), 0x13C);
                    if (r1 > r0 && c0 < c1) {
                        Box(out, r0, c0, r1, c1, body ? HitBox::Body : HitBox::Ground);
                    }
                }
            }
        }
        // The shots (while a ship is flown)
        if ((Word(board, kShip1 + kFlags) & 0x11) == 0x11 || (Word(board, kShip2 + kFlags) & 0x11) == 0x11) {
            for (int n = 0; n < kShotCount; n++) {
                const uint32_t at = kShots + static_cast<uint32_t>(n) * kShotSize;
                if (Word(board, at + 0x1C) == -1 || Word(board, at + 0x28) == Word(board, at + 0x2C)) {
                    continue;
                }
                Box(out, Word(board, at + 0x28), Word(board, at + 0x2A), Word(board, at + 0x2C), Word(board, at + 0x2E), HitBox::Shot);
            }
        }
        for (int n = 0; n < kBulletCount; n++) {
            const uint32_t at = kBullets + static_cast<uint32_t>(n) * kBulletSize;
            if (Word(board, at + 0x14) < 0) {
                continue;
            }
            const int row = Word(board, at), col = Word(board, at + 4);
            Box(out, row + Word(board, at + 0x1C), col + Word(board, at + 0x1E), row + Word(board, at + 0x20), col + Word(board, at + 0x22),
                HitBox::Bullet);
        }
        for (uint32_t ship : {kShip1, kShip2}) {
            if ((Word(board, ship + kFlags) & 0x11) == 0x11) {
                Box(out, Word(board, ship + kBoxRowLow), Word(board, ship + kBoxColLow), Word(board, ship + kBoxRowHigh),
                    Word(board, ship + kBoxColHigh), HitBox::Ship);
            }
        }
    }

    // Touch movement 1:1 (runtime/psikyo_touch.h): player 1's ship, while the player steers it (the board's x its column,
    // its y its row)
    bool TouchShip(const Board &board, psikyo::TouchShip &s) {
        using namespace tengai;
        if ((Word(board, kShip1 + kFlags) & (kShipFlown | kShipNotSteered)) != kShipFlown || !(Word(board, kSubstate) & 1) ||
            (Word(board, kShip1 + 0x5C) & kShipHeld) || (Word(board, kSteps) & 2)) {
            return false;
        }
        const auto box = [&](int at) { return Word(board, kShip1 + kBoxFrom + at); };
        s = {kShip1 + 4, kShip1, {box(2), box(6)}, {box(0), box(4)}, {kEdgesColumn[0], kEdgesColumn[1]}, {kEdgesRow[0], kEdgesRow[1]}};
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
        shmup::Facts f;
        f.startAgain = 30;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Stage 7",
                    "Loop 2, stage 1", "Loop 2, stage 2", "Loop 2, stage 3", "Loop 2, stage 4", "Loop 2, stage 5", "Loop 2, stage 6", "Loop 2, stage 7"};
        // A real game's start (the title's call of the new-game routine) puts the stage chosen before the one its first
        // stage begins from
        f.newGame = shmup::HookAt(tengai::kNewGame);
        f.beginStage = shmup::HookAt(tengai::kBeginStage);
        f.newGameStage = [](M68K &, Board &board, int stage) {
            const uint32_t at = tengai::kStage & 0x1FFFF;
            const uint16_t before = static_cast<uint16_t>(stage - 1);
            board.ram[at] = static_cast<uint8_t>(before >> 8);
            board.ram[at + 1] = static_cast<uint8_t>(before);
        };
        f.stageWord = tengai::kStage;
        f.modeWord = tengai::kSceneWord;
        f.playModes = {tengai::kScenePlay};
        f.ships = tengai::kShips;
        f.shipsBytes = 2;
        f.shipsKept = 2; // (the count has the ship flown in it: a ship lost with it at 1 ends the game, 00FA50)
        f.bombs = tengai::kBombs + 1; // (the low byte of the big-endian word: shmup keeps a byte)
        f.bombsHeld = 2;
        f.safeFrames = tengai::kSafeFrames;
        f.safeFramesHeld = 0x78;
        f.safeFramesBytes = 2;
        // The boss: no word says one is on; its hit boxes' list is one of the places in tengai.h
        f.bossOn = [](const Board &board) {
            using namespace tengai;
            for (int n = 0; n < kTaskCount; n++) {
                const uint32_t block = Long(board, kTasks + static_cast<uint32_t>(n) * kTaskSize + 12);
                if (block == 0 || (block >> 16) != 0xFFFF) {
                    continue;
                }
                const uint32_t e = 0xFF0000 + (block & 0xFFFF);
                if ((Word(board, e + kEnemyFlags) & 3) != 3 || Long(board, e + kEnemyHurtBy) == 0) {
                    continue;
                }
                const uint32_t list = Long(board, e + kEnemyBoxes);
                for (uint32_t boss : kBossLists) {
                    if (list == boss) {
                        return true;
                    }
                }
            }
            return false;
        };
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        // (Straight to the boss needs no steering: the stage script runs by the clock, not on shots, and the ship stands
        // firing; every stage reaches its boss that way)
        Game g = shmup::MakeGame(tengai::kCredits, f);
        // (the score by stage, while the scene is a stage's, its continue and its end among it; the stage is the place in
        // the game: the first stages come in a shuffled order)
        g.score = [](const Board &board) -> long long {
            return Word(board, tengai::kSceneWord) == tengai::kScenePlay ? static_cast<long long>(Long(board, tengai::kScore1)) : -1;
        };
        g.stage = [](const Board &board) {
            const int stage = Word(board, tengai::kStage);
            return Word(board, tengai::kSceneWord) == tengai::kScenePlay && stage < 14 ? stage : -1;
        };
        g.stageFollowed = false;
        g.stageNames = f.stages;
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        // (CHARGE held as long as it takes, and no longer than a moment with no support to charge)
        g.touchCharged = [](const Board &board) {
            const int state = Word(board, tengai::kChargeState);
            return state == 0 || (state & tengai::kCharged) != 0;
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

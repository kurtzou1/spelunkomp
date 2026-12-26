// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// FixEight: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/shmup.h"
#include "../../../runtime/toaplan_touch.h"
#include "fixeight.h"

#include <algorithm>

namespace spelunk {

namespace {
    bool g_outOfHarm = false;
    bool g_toBossWanted = false;

    uint16_t Word(const Board &board, uint32_t address) {
        const uint32_t at = address & 0x3FFF;
        return static_cast<uint16_t>((board.ram[at] << 8) | board.ram[at + 1]);
    }
    uint32_t Long(const Board &board, uint32_t address) {
        return (static_cast<uint32_t>(Word(board, address)) << 16) | Word(board, address + 2);
    }
    void WriteWord(Board &board, uint32_t address, uint16_t value) {
        const uint32_t at = address & 0x3FFF;
        board.ram[at] = static_cast<uint8_t>(value >> 8);
        board.ram[at + 1] = static_cast<uint8_t>(value);
    }
    void Box(const Board &board, uint32_t record, HitBox::Kind kind, std::vector<HitBox> &out) {
        const int x = static_cast<int16_t>(Word(board, record + 0x06));
        const int y = static_cast<int16_t>(Word(board, record + 0x08));
        const int xPlus = Word(board, record + 0x12), xMinus = Word(board, record + 0x14);
        const int yPlus = Word(board, record + 0x16), yMinus = Word(board, record + 0x18);
        const float x0 = static_cast<float>(x - xMinus) / 128.0f;
        const float x1 = static_cast<float>(x + xPlus) / 128.0f;
        const float y0 = static_cast<float>(y - yMinus) / 128.0f;
        const float y1 = static_cast<float>(y + yPlus) / 128.0f;
        if (x0 < x1 && y0 < y1 && x1 > -64 && x0 < 384 && y1 > -64 && y0 < 304) {
            out.push_back({x0, y0, x1, y1, kind});
        }
    }
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace fixeight;
        for (uint32_t i = 0; i < kPlayerCount; i++) {
            const uint32_t at = kPlayersRec + i * kPlayerSize;
            if (Word(board, at) & 0x8000) {
                // Bullet hurtbox as tested at 012476: center (x - 0x200, y), reaches (0, 0x200, 0x400, 0x400)
                const int x = static_cast<int16_t>(Word(board, at + 0x06)) - 0x200;
                const int y = static_cast<int16_t>(Word(board, at + 0x08));
                out.push_back({static_cast<float>(x - 0x200) / 128.0f, static_cast<float>(y - 0x400) / 128.0f,
                               static_cast<float>(x) / 128.0f, static_cast<float>(y + 0x400) / 128.0f, HitBox::Ship});
            }
        }
        for (uint32_t i = 0; i < kBulletCount; i++) {
            const uint32_t at = kBulletsRec + i * kBulletSize;
            const uint16_t w = Word(board, at);
            if ((w & 0x8000) && !(w & 0xFF)) {
                Box(board, at, HitBox::Bullet, out);
            }
        }
        for (uint32_t i = 0; i < kEnemyCount; i++) {
            const uint32_t at = kEnemiesRec + i * kEnemySize;
            const uint16_t w = Word(board, at);
            if (!(w & 0x8000) || (w & 0x0804)) {
                continue;
            }
            if (!(w & 0x7028)) {
                Box(board, at, HitBox::Body, out);
            } else if (!(w & 0x18A8)) {
                Box(board, at, HitBox::Ground, out);
            }
        }
        for (uint32_t i = 0; i < kShotCount; i++) {
            const uint32_t at = kShotsRec + i * kShotSize;
            const uint16_t w = Word(board, at);
            if (w & 0x8000) {
                Box(board, at, HitBox::Shot, out);
            }
        }
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace fixeight;
        shmup::Facts f;
        f.coinAtStart = true;
        f.startAgain = 30;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Stage 7"};
        f.newGame = shmup::HookAt(kNewGame);
        f.stageWord = kStage;
        f.beginStage = shmup::HookAt(kStageBegins);
        f.newGameStage = [](M68K &, Board &board, int stage) {
            if (stage < 0 || stage >= kStages) {
                return;
            }
            WriteWord(board, kStage, static_cast<uint16_t>(stage));
            WriteWord(board, kStageMusic, static_cast<uint16_t>(stage));
            if (g_toBossWanted) {
                WriteWord(board, kArea, kPreBossArea[stage]);
            }
        };
        f.bossOn = [](const Board &board) {
            const uint16_t st = Word(board, kStage);
            if (st >= kStages) {
                return false;
            }
            return Word(board, kScrollRow) + 0x10 >= kBossRow[st];
        };
        f.hitBoxes = HitBoxes;
        f.hitTest = shmup::HookAt(kHitTest);
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        f.ships = kShips;
        f.shipsKept = 2;
        f.bombs = kBombs;
        f.bombsHeld = 3;
        f.safeSwitch = [](Board &board, bool on) {
            g_outOfHarm = on;
            if (on) {
                for (uint32_t i = 0; i < kPlayerCount; i++) {
                    board.ram[(kPlayersRec + i * kPlayerSize) & 0x3FFF] &= ~0x40;
                }
            }
        };
        Game g = shmup::MakeGame(kCredits, f);
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            AddHook(shmup::HookAt(kAfterPlayerHits), "fixeight: invulnerability", [](M68K &cpu) {
                if (g_outOfHarm) {
                    for (uint32_t i = 0; i < kPlayerCount; i++) {
                        cpu.ram[(kPlayersRec + i * kPlayerSize) & 0x3FFF] &= ~0x40;
                    }
                }
                return false;
            });
        };
        // Track whether to_boss is enabled and hold Up + Shot while walking into the boss arena
        static void (*const baseBefore)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            // values[0]=free_play, values[1]=start_stage, values[2]=to_boss
            g_toBossWanted = values.size() > 2 && values[2] != 0;
            baseBefore(board, values);
        };
        static int (*const baseUnseen)(Board &, const std::vector<int> &) = g.unseen;
        g.unseen = [](Board &board, const std::vector<int> &values) {
            const int bits = baseUnseen(board, values);
            if (bits == static_cast<int>(kInButton1)) {
                // Walk up and rapid-fire Shot (default EEPROM is Semi-Auto) to reach the boss;
                // Stage 5 hugs the left river channel, Stage 7 walks straight up the narrow bridge, others weave
                const uint16_t st = Word(board, kStage);
                const unsigned phase = (board.frame / 45) & 3;
                const uint32_t side = st == 4 ? (phase == 0 ? kInLeft : 0) : st == 6 ? 0 : (phase == 1 ? kInLeft : phase == 3 ? kInRight : 0);
                return static_cast<int>(kInUp | side | ((board.frame & 1) ? kInButton1 : 0));
            }
            return bits;
        };
        // (the score by stage: in a game, its ships played or its continue offer, not the attract show's)
        static constexpr auto playing = [](const Board &board) {
            const uint8_t state = board.ram[kPlayer1State & 0x3FFF];
            return !(board.ram[kShow & 0x3FFF] & 0x80) && (state == 2 || state == 3);
        };
        g.score = [](const Board &board) -> long long { return playing(board) ? FromBcd(Long(board, kScore1)) : -1; };
        g.stage = [](const Board &board) { return playing(board) && Word(board, kStage) < kStages ? static_cast<int>(Word(board, kStage)) : -1; };
        g.stageNames = f.stages;
        // (the player from its record: the touch controls look for it as the game reads its inputs, before this frame's
        // hit test, whose boxes hitBoxes gives, has run)
        g.shipAt = [](const Board &board, float &x, float &y) {
            static const toaplan_touch::Ship ship{kPlayersRec, 0x3FFF, 0x06, 0x08, {}, {},
                                                  [](const Board &b) { return playing(b) && (Word(b, kPlayersRec) & 0x8000); }, nullptr};
            return toaplan_touch::ShipAt(board, ship, x, y);
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Gunbird: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/psikyo_touch.h"
#include "../../../runtime/shmup.h"
#include "gunbird.h"

#include <algorithm>

namespace spelunk {

namespace {
    bool g_outOfHarm = false;

    uint16_t Word(const Board &board, uint32_t address) {
        const uint32_t at = address & 0x1FFFF;
        return static_cast<uint16_t>((board.ram[at] << 8) | board.ram[at + 1]);
    }
    int16_t Signed(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Word(board, address));
    }
    // A box of the game's own picture (x across its 224, y down its 320), its far sides included, as the board's raw
    // 320 x 224 picture holds it: the game's y across, its x down (found: boxes drawn on raw shots lay on the sprites)
    void Inclusive(const Board &, int x0, int y0, int x1, int y1, HitBox::Kind kind, std::vector<HitBox> &out) {
        out.push_back({static_cast<float>(y0), static_cast<float>(x0), static_cast<float>(y1 + 1), static_cast<float>(x1 + 1),
                       kind});
    }
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace gunbird;
        // The ships': 005E1C on
        for (uint32_t i = 0; i < 2; i++) {
            const uint32_t at = kPlayers + i * kPlayerSize;
            if ((Word(board, at + 0x4E) & 0x11) == 0x11) {
                Inclusive(board, Signed(board, at + 0x60), Signed(board, at + 0x62), Signed(board, at + 0x64),
                          Signed(board, at + 0x66), HitBox::Ship, out);
            }
        }
        // The enemy bullets': 005C66 on
        for (uint32_t i = 0; i < kBulletCount; i++) {
            const uint32_t at = kBulletsRec + i * kBulletSize;
            if (Signed(board, at + 0x20) < 0) {
                continue;
            }
            const int x = Signed(board, at), y = Signed(board, at + 4);
            Inclusive(board, x + Signed(board, at + 0x14), y + Signed(board, at + 0x16), x + Signed(board, at + 0x18),
                      y + Signed(board, at + 0x1A), HitBox::Bullet, out);
        }
        // The player's shots': 007044 on
        for (uint32_t i = 0; i < kShotCount; i++) {
            const uint32_t at = kShotsRec + i * kShotSize;
            if (Word(board, at + 0x28) == 0xFFFF || Word(board, at + 0x3C) == Word(board, at + 0x40)) {
                continue;
            }
            Inclusive(board, Signed(board, at + 0x3C), Signed(board, at + 0x3E), Signed(board, at + 0x40),
                      Signed(board, at + 0x42), HitBox::Shot, out);
        }
        // The enemies': 006F36 on, for each of the tasks that run the enemy routine 002A08
        for (uint32_t at = kTasksFirst; at < kTasksEnd; at += kTaskSize) {
            const uint32_t fn = (static_cast<uint32_t>(Word(board, at)) << 16) | Word(board, at + 2);
            if (fn != kEnemyRoutine || (Word(board, at + 0x3A) & 0x40)) {
                continue;
            }
            const uint16_t flags = Word(board, at + 0xCE);
            if (!(flags & 3)) {
                continue;
            }
            const uint32_t table = (static_cast<uint32_t>(Word(board, at + 0xC4)) << 16) | Word(board, at + 0xC6);
            const int x = Signed(board, at + 0x5C), y = Signed(board, at + 0x60);
            for (int part = 0; part < Signed(board, at + 0xD0); part++) {
                const uint32_t e = table + static_cast<uint32_t>(Signed(board, at + 0xD2) + part) * 8 + 0x0E;
                if (e + 8 > board.program.size()) {
                    break;
                }
                const auto p = [&](uint32_t o) {
                    return static_cast<int>(static_cast<int16_t>(board.program[e + o] << 8 | board.program[e + o + 1]));
                };
                const int x0 = std::max(0, x + p(0)), y0 = std::max(0, y + p(2));
                const int x1 = std::min(0xE0, x + p(4)), y1 = std::min(0x140, y + p(6));
                if (x1 > x0 && y0 < y1) {
                    Inclusive(board, x0, y0, x1, y1, flags & 2 ? HitBox::Body : HitBox::Ground, out);
                }
            }
        }
    }

    // Touch movement 1:1 (runtime/psikyo_touch.h): player 1's ship, while the player steers it
    bool TouchShip(const Board &board, psikyo::TouchShip &s) {
        using namespace gunbird;
        if ((Word(board, kPlayers + 0x4E) & (kShipFlown | kShipDemo)) != kShipFlown || !(Word(board, kSteering) & 1)) {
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
        using namespace gunbird;
        shmup::Facts f;
        f.startAgain = 30;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Stage 7",
                    "2nd loop, stage 1", "2nd loop, stage 2", "2nd loop, stage 3", "2nd loop, stage 4", "2nd loop, stage 5",
                    "2nd loop, stage 6", "2nd loop, stage 7"};
        f.newGame = shmup::HookAt(kNewGame);
        f.stageWord = kStage;
        f.beginStage = shmup::HookAt(kStageBegins);
        f.newGameStage = [](M68K &cpu, Board &board, int stage) {
            if (stage <= 0 || stage >= static_cast<int>(2 * kStages)) {
                return;
            }
            // (the game has made its stage -1: one less than the stage, and its way into the stage adds the one)
            const uint32_t at = kStage & 0x1FFFF;
            board.ram[at] = 0;
            board.ram[at + 1] = static_cast<uint8_t>(stage - 1);
            (void)cpu;
        };
        f.bossOn = [](const Board &board) {
            return board.ram[kBossHeard & 0x1FFFF] == ((Word(board, kStage) + 2) & 0xFF);
        };
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        f.ships = kShips;
        f.shipsBytes = 2;
        f.shipsKept = 2;
        f.bombs = kBombs + 1; // (the word's low byte)
        f.bombsHeld = 2;
        f.safeSwitch = [](Board &, bool on) { g_outOfHarm = on; };
        Game g = shmup::MakeGame(kCredits, f);
        // (the score by stage, while a player's game is on; the stage is the place in the game: the first stages come
        // in a shuffled order)
        g.score = [](const Board &board) -> long long {
            return Word(board, kFlow) == kFlowGame ? static_cast<long long>(static_cast<uint32_t>(Word(board, kScore1)) << 16 | Word(board, kScore1 + 2)) : -1;
        };
        g.stage = [](const Board &board) { return Word(board, kFlow) == kFlowGame && Signed(board, kStage) >= 0 ? static_cast<int>(Word(board, kStage)) : -1; };
        g.stageFollowed = false;
        g.stageNames = f.stages;
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            AddHook(shmup::HookAt(kBeginGame), "gunbird: a game begins", [](M68K &cpu) {
                cpu.ram[kBossHeard - cpu.ramBase] = 0;
                return false;
            });
            AddHook(shmup::HookAt(kSoundQueue), "gunbird: the boss's tune", [](M68K &cpu) {
                const uint32_t at = ((cpu.a[7] + 4) & 0xFFFFFF) - cpu.ramBase; // (the stack pointer is kept sign-extended)
                const uint16_t sound = static_cast<uint16_t>(cpu.ram[at] << 8 | cpu.ram[at + 1]);
                if (sound >= kBossTuneFirst && sound <= kBossTuneLast) {
                    const uint32_t stage = kStage - cpu.ramBase;
                    cpu.ram[kBossHeard - cpu.ramBase] = static_cast<uint8_t>((cpu.ram[stage] << 8 | cpu.ram[stage + 1]) + 2);
                }
                return false;
            });
            AddHook(shmup::HookAt(kShipHit), "gunbird: out of harm", [](M68K &cpu) {
                if (g_outOfHarm) {
                    Return(cpu); // (the ship is not hit; the caller takes its argument off the stack)
                    return true;
                }
                return false;
            });
        };
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        // (CHARGE held as long as it takes)
        g.touchCharged = [](const Board &board) { return (Word(board, gunbird::kChargeState) & gunbird::kCharged) != 0; };
        return g;
    }();
    return game;
}

} // namespace spelunk

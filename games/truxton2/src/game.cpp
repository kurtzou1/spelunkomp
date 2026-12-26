// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Truxton II: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/shmup.h"
#include "respawn.h"
#include "truxton2.h"

#include <algorithm>
#include <cmath>

namespace spelunk {

namespace {
    bool g_outOfHarm = false;

    uint16_t Word(const Board &board, uint32_t address) {
        const uint32_t at = address & 0xFFFF;
        return static_cast<uint16_t>((board.ram[at] << 8) | board.ram[at + 1]);
    }
    uint32_t Long(const Board &board, uint32_t address) {
        return (static_cast<uint32_t>(Word(board, address)) << 16) | Word(board, address + 2);
    }
    void Box(const Board &board, uint32_t record, HitBox::Kind kind, std::vector<HitBox> &out) {
        // As 0258E4 compares them (unsigned 16-bit saturating add/sub in 128ths of a pixel)
        const uint32_t x = Word(board, record + 0x08), y = Word(board, record + 0x0A);
        const uint32_t xPlus = Word(board, record + 0x12), xMinus = Word(board, record + 0x14);
        const uint32_t yPlus = Word(board, record + 0x16), yMinus = Word(board, record + 0x18);
        const float x0 = static_cast<float>(x > xMinus ? x - xMinus : 0u) / 128.0f;
        const float x1 = static_cast<float>(std::min(x + xPlus, 0xFFFFu)) / 128.0f;
        const float y0 = static_cast<float>(y > yMinus ? y - yMinus : 0u) / 128.0f;
        const float y1 = static_cast<float>(std::min(y + yPlus, 0xFFFFu)) / 128.0f;
        if (x0 < x1 && y0 < y1) {
            out.push_back({x0, y0, x1, y1, kind});
        }
    }
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace truxton2;
        for (uint32_t i = 0; i < kShipCount; i++) {
            const uint32_t at = kShipsRec + i * kShipSize;
            if (board.ram[at & 0xFFFF] & 0x10) {
                Box(board, at, HitBox::Ship, out);
            }
        }
        for (uint32_t i = 0; i < kBulletCount; i++) {
            const uint32_t at = kBulletsRec + i * kBulletSize;
            if (board.ram[at & 0xFFFF] & 0x10) {
                Box(board, at, HitBox::Bullet, out);
            }
        }
        for (uint32_t i = 0; i < kEnemyCount; i++) {
            const uint32_t at = kEnemiesRec + i * kEnemySize;
            const uint8_t flags = board.ram[at & 0xFFFF];
            if (flags & 0x20) {
                Box(board, at, HitBox::Body, out);
            } else if (flags & 0x10) {
                Box(board, at, HitBox::Ground, out);
            }
        }
        for (uint32_t i = 0; i < kShotCount; i++) {
            const uint32_t at = kShotsRec + i * kShotSize;
            if (board.ram[at & 0xFFFF] & 0x10) {
                Box(board, at, HitBox::Shot, out);
            }
        }
        for (uint32_t i = 0; i < kBombCount; i++) {
            const uint32_t at = kBombsRec + i * kBombSize;
            if (board.ram[at & 0xFFFF] & 0x10) {
                Box(board, at, HitBox::Shot, out);
            }
        }
    }

    // Touch movement 1:1 (Game::moveShip, Game::shipAt). The view follows player 1's ship across a frame late: each
    // frame, before the stick's step, it takes half of what the ship's step across asked for the frame before, and
    // moves the ship back by as much. So the ship's place, as 1:1 takes it, is where it stops: the view's step still to
    // come taken off it (the finger held still, the ship stays where it is on the screen as the view takes that step)
    int SignedWord(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Word(board, address));
    }
    void PutWord(Board &board, uint32_t address, int value) {
        board.ram[address & 0xFFFF] = static_cast<uint8_t>(value >> 8);
        board.ram[(address + 1) & 0xFFFF] = static_cast<uint8_t>(value);
    }
    // Player 1's ship steered by the stick: in a game, player 1 alone in, the ship not lost, come in, and the stick read
    bool Steered(const Board &board) {
        using namespace truxton2;
        const uint8_t state = board.ram[kGameState & 0xFFFF], flags = board.ram[kShipsRec & 0xFFFF];
        const int coming = Word(board, kShipComing);
        return (state & (kStateAttract | kStateBothOut)) == kStatePlayer2Out && (flags & kShipThere) && !(flags & kShipLost) &&
               Long(board, kScroll) >= kStickFrom &&
               ((board.ram[(kShipsRec + 3) & 0xFFFF] & kShipWithScroll) || coming <= kShipFlownIn);
    }
    // The view's step, as the ship's kShipViewStep asks for it, from where it is (001C32)
    int ViewStep(int view, int asked) {
        const int step = asked >> 1;
        return ((view + step) & 0xFFFF) < truxton2::kViewMost ? step : 0;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        using namespace truxton2;
        if (!Steered(board)) {
            return false;
        }
        const int viewStep = ViewStep(Word(board, kView), SignedWord(board, kShipsRec + kShipViewStep));
        x = static_cast<float>(Word(board, kShipsRec + kShipAlong)) / 128.0f;
        y = static_cast<float>(Word(board, kShipsRec + kShipAcross) - viewStep) / 128.0f;
        return true;
    }
    // 1:1 asks first where the ship is to be after the frame (put false), then puts it a step short of there, the stick
    // pushed toward it (put true). Here the step is not the same each frame (the view's step takes the ship with it,
    // and a step past the stick's edges is not taken), so the ship is put where the game's frame, as it goes (its view's
    // step, the stick's edges and step, the view's step it then asks for), leaves it at the place asked for first: the
    // way pushed, the way from the one to the other
    float g_to[2];
    bool g_asked = false;
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        using namespace truxton2;
        if (!Steered(board)) {
            g_asked = false;
            return false;
        }
        if (!put) {
            x = std::clamp(x, static_cast<float>(kAlongEdges[0]) / 128.0f, static_cast<float>(kAlongEdges[1] - 1) / 128.0f);
            y = std::clamp(y, static_cast<float>(kAcrossEdges[0]) / 128.0f, static_cast<float>(kAcrossEdges[1] - 1) / 128.0f);
            g_to[0] = x;
            g_to[1] = y;
            g_asked = true;
            return true;
        }
        const float to[2] = {g_asked ? g_to[0] : x, g_asked ? g_to[1] : y};
        g_asked = false;
        const auto way = [](float d) { return d > 1 / 16.0f ? 1 : d < -1 / 16.0f ? -1 : 0; };
        const int pushAcross = way(to[1] - y), pushAlong = way(to[0] - x);
        const int speed = static_cast<int8_t>(board.ram[(kShipsRec + kShipSpeed) & 0xFFFF]);
        const auto step = [speed](int across, int along, int &stepAcross, int &stepAlong) {
            const int part = across && along ? kDiagonal : kStraight;
            stepAcross = across * part * speed >> 3;
            stepAlong = along * part * speed >> 3;
        };
        const int toAcross = static_cast<int>(std::lround(to[1] * 128.0f)), toAlong = static_cast<int>(std::lround(to[0] * 128.0f));
        const int view = Word(board, kView), viewStep = ViewStep(view, SignedWord(board, kShipsRec + kShipViewStep));
        int tryAcross = 0, tryAlong = 0;
        step(pushAcross, pushAlong, tryAcross, tryAlong);
        int across = pushAcross, along = pushAlong, putAcross = toAcross, putAlong = toAlong;
        for (int i = 0; i < 3; i++) {
            int stepAcross = 0, stepAlong = 0;
            step(across, along, stepAcross, stepAlong);
            const int asked = static_cast<int16_t>((stepAcross >> 2) * 3);
            putAcross = toAcross + viewStep - stepAcross + ViewStep((view + viewStep) & 0xFFFF, asked);
            putAlong = toAlong - stepAlong;
            // (the stick's edges, as the game tries the step pushed from there)
            const int triedAcross = (putAcross + tryAcross) & 0xFFFF, triedAlong = (putAlong + tryAlong) & 0xFFFF;
            const int keptAcross = (pushAcross < 0 && triedAcross < kAcrossEdges[0]) || (pushAcross > 0 && triedAcross >= kAcrossEdges[1]) ? 0 : pushAcross;
            const int keptAlong = (pushAlong > 0 && triedAlong >= kAlongEdges[1]) || (pushAlong < 0 && triedAlong < kAlongEdges[0]) ? 0 : pushAlong;
            if (keptAcross == across && keptAlong == along) {
                break;
            }
            across = keptAcross;
            along = keptAlong;
        }
        // (held against a side, the view not at the field's yet: a step taken, just up to the stick's edge, so that the view
        // goes on with it; the ship is then the view's step off the side at most)
        if (pushAcross && !across && ViewStep((view + viewStep) & 0xFFFF, static_cast<int16_t>((tryAcross >> 2) * 3))) {
            putAcross = (pushAcross < 0 ? kAcrossEdges[0] : kAcrossEdges[1] - 1) - tryAcross;
        }
        PutWord(board, kShipsRec + kShipAcross, putAcross);
        PutWord(board, kShipsRec + kShipAlong, putAlong);
        return true;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace truxton2;
        shmup::Facts f;
        f.coinAtStart = true;
        f.startAgain = 30;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6"};
        f.newGame = shmup::HookAt(kNewGame);
        f.stageWord = kScroll;
        f.beginStage = shmup::HookAt(kStageBegins);
        f.newGameStage = [](M68K &cpu, Board &board, int stage) {
            if (stage <= 0 || stage >= kStages) {
                return;
            }
            const uint32_t scroll = kStageScrolls[stage];
            const uint32_t at = (cpu.a[5] + 0x0C - cpu.ramBase) & 0xFFFF;
            board.ram[at + 0] = static_cast<uint8_t>(scroll >> 24);
            board.ram[at + 1] = static_cast<uint8_t>(scroll >> 16);
            board.ram[at + 2] = static_cast<uint8_t>(scroll >> 8);
            board.ram[at + 3] = static_cast<uint8_t>(scroll);
        };
        f.bossOn = [](const Board &board) {
            const uint32_t scroll = Long(board, kScroll);
            for (const auto &range : kBossRanges) {
                if (scroll >= range[0] && scroll < range[1]) {
                    return true;
                }
            }
            return false;
        };
        f.hitBoxes = HitBoxes;
        f.hitTest = shmup::HookAt(kHitTest);
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        f.ships = kShips;
        f.shipsKept = 2;
        f.bombs = kBombs;
        f.bombsHeld = 3;
        f.safeSwitch = [](Board &, bool on) { g_outOfHarm = on; };
        Game g = shmup::MakeGame(kCredits, f);
        // (the score by stage: in a game, from its start through the continue's countdown; the attract show's state
        // has 0x80 set, and the board's start leaves it 0)
        static constexpr auto playing = [](const Board &board) {
            const uint8_t state = board.ram[kGameState & 0xFFFF];
            return state != 0 && !(state & kStateAttract);
        };
        g.score = [](const Board &board) -> long long { return playing(board) ? FromBcd(Long(board, kScore1)) * 10 : -1; };
        g.stage = [](const Board &board) {
            if (!playing(board)) {
                return -1;
            }
            const uint32_t scroll = Long(board, kScroll);
            int stage = 0;
            while (stage + 1 < kStages && scroll >= kStageScrolls[stage + 1]) {
                stage++;
            }
            return stage;
        };
        g.stageNames = f.stages;
        static const size_t respawnAt = g.features.size();
        g.features.push_back(RespawnFeature());
        static void (*const shared)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            SetRespawn(respawnAt < values.size() && values[respawnAt] != 0);
            shared(board, values);
        };
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            InstallRespawn();
            AddHook(shmup::HookAt(kShipHit), "truxton2: invulnerability", [](M68K &cpu) {
                if (g_outOfHarm && !(cpu.ram[kGameState & 0xFFFF] & 0x80)) {
                    cpu.ram[(cpu.a[6] - cpu.ramBase) & 0xFFFF] &= ~0x40;
                }
                return false;
            });
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

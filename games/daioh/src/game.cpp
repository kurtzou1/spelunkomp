// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Daioh: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/shmup.h"
#include "daioh.h"
#include "respawn.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace spelunk {

namespace {
    int Word(const Board &board, uint32_t address) {
        const uint8_t *p = &board.ram[address & 0xFFFF];
        return (p[0] << 8) | p[1];
    }
    int Signed(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Word(board, address));
    }
    void Put(Board &board, uint32_t address, int value) {
        board.ram[address & 0xFFFF] = static_cast<uint8_t>(value >> 8);
        board.ram[(address + 1) & 0xFFFF] = static_cast<uint8_t>(value);
    }
    // (with no game on, no ships are left to either player and none is there. In one the word of a player not in it is below 0,
    // and with both at their last ship, one of them is there)
    bool InGame(const Board &board) {
        using namespace daioh;
        const bool ships = Word(board, kShips1) || Word(board, kShips2) || board.ram[kShip1 & 0xFFFF] || board.ram[kShip2 & 0xFFFF];
        return ships && !Word(board, kDemo) && !Word(board, kOver);
    }
    bool Playing(const Board &board) {
        using namespace daioh;
        return InGame(board) && (Signed(board, kShips1) >= 0 || Signed(board, kShips2) >= 0);
    }
    bool BossOn(const Board &board) {
        using namespace daioh;
        return Word(board, kGone) >= kBossAt[Word(board, kStage) % kRound] && !Word(board, kStageWon);
    }

    // Out of harm: what may touch a ship is not tested against them
    bool g_outOfHarm = false;
    bool ShipsTested(M68K &c) {
        if (!g_outOfHarm) {
            return false;
        }
        c.pc = daioh::kShipsTestedEnd;
        return true;
    }

    // The boxes the game's hit test uses, as it left them
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace daioh;
        auto has = [](const auto &kinds, uint8_t kind) { return std::find(std::begin(kinds), std::end(kinds), kind) != std::end(kinds); };
        auto box = [&](uint32_t at, HitBox::Kind kind) {
            out.push_back({static_cast<float>(Signed(board, at + 0x3E)), static_cast<float>(kAcross - Signed(board, at + 0x38)),
                           static_cast<float>(Signed(board, at + 0x3C) + 1), static_cast<float>(kAcross - Signed(board, at + 0x3A) + 1), kind});
        };
        for (uint32_t at = kEnemies; at < kEnemies + kEnemyCount * kRecordSize; at += kRecordSize) {
            const uint8_t kind = board.ram[at & 0xFFFF];
            if (kind && kind < 0xC0 && !(board.ram[(at + 7) & 0xFFFF] & 15)) {
                if (has(kBodyKinds, kind)) {
                    box(at, HitBox::Body);
                } else if (Word(board, at + 0x14)) {
                    box(at, HitBox::Ground);
                }
            }
        }
        for (const uint32_t shots : {kShots1, kShots2}) {
            for (uint32_t at = shots; at < shots + kShotCount * kRecordSize; at += kRecordSize) {
                const uint8_t kind = board.ram[at & 0xFFFF];
                if (kind && kind < 0xC0 && Word(board, at + 0x14)) {
                    box(at, HitBox::Shot);
                }
            }
        }
        for (uint32_t at = kLetGo; at < kLetGo + kLetGoCount * kRecordSize; at += kRecordSize) {
            if (has(kBulletKinds, board.ram[at & 0xFFFF])) {
                box(at, HitBox::Bullet);
            }
        }
        for (const uint32_t ship : {kShip1, kShip2}) {
            if (board.ram[ship & 0xFFFF] == kShipFlown) {
                box(ship, HitBox::Ship);
            }
        }
    }

    // Touch movement 1:1 (Game::moveShip, Game::shipAt). The stage is wider than the picture, and the view goes after the ship:
    // up to two pixels a frame, once the controls are read and before the ship takes its step. So where the finger has player
    // 1's ship is kept as the controls are read, as seen, and the ship put as the game is to take that step (kStepNext),
    // short of there by the step itself: the view is the game's own, and the ship stays under the finger as it moves.
    // Frames are run in between that are then taken back (run-ahead's, the input lag readout's looks): what was asked is
    // not used up by a step. It holds for a ship where it was as it was asked, or where it was last put: not another, as
    // that frame comes again after rewind or Reset
    constexpr uint64_t kNever = ~uint64_t(0), kLateMost = 8; // (the game's own frame can take a few of the board's)
    Board *g_board = nullptr;
    uint64_t g_askedIn = kNever; // (the board's frame of the last asking)
    int32_t g_to[2];             // (where: up the picture, and across it as seen, in the game's 65536ths of a pixel)
    int32_t g_from[2], g_put[2]; // (the ship's places as it was asked, and as it was last put)
    int32_t Place(const Board &board, uint32_t address) {
        return static_cast<int32_t>(static_cast<uint32_t>(Word(board, address)) << 16 | static_cast<uint32_t>(Word(board, address + 2)));
    }
    void PutPlace(Board &board, uint32_t address, int32_t place) {
        Put(board, address, place >> 16);
        Put(board, address + 2, place);
    }
    int32_t View(const Board &board) {
        return Signed(board, daioh::kView) * 65536;
    }
    bool Steered(const Board &board) {
        using namespace daioh;
        return InGame(board) && Signed(board, kShips1) >= 0 && board.ram[kShip1 & 0xFFFF] == kShipFlown && Word(board, kShip1 + 0x14) &&
               !Word(board, kFlownIn);
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        using namespace daioh;
        if (!Steered(board)) {
            return false;
        }
        // (across, as its last step left it in the picture: the game slowed down, the controls can be read with the view
        // already moved for the step to come)
        const double across = Signed(board, kShip1 + kSeenAcross) + Word(board, kShip1 + kAcrossOffset + 2) / 65536.0;
        x = static_cast<float>(Place(board, kShip1 + kUpOffset) / 65536.0);
        y = static_cast<float>(kAcross - across);
        return true;
    }
    // (put or not: where the ship is to be is all that is kept, and StepNext puts it there)
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        using namespace daioh;
        if (!Steered(board)) {
            g_askedIn = kNever;
            return false;
        }
        if (!put) {
            x = std::clamp(x, float(kUpEdges[0]), float(kUpEdges[1]));
            y = std::clamp(y, float(kAcross - kAcrossEdges[1]), float(kAcross - kAcrossEdges[0]));
            g_to[0] = static_cast<int32_t>(std::lround(x * 65536.0));
            g_to[1] = static_cast<int32_t>(std::lround((kAcross - static_cast<double>(y)) * 65536.0));
            g_from[0] = Place(board, kShip1 + kUpOffset);
            g_from[1] = Place(board, kShip1 + kAcrossOffset);
            g_askedIn = board.frame;
        }
        return true;
    }
    bool StepNext(M68K &c) {
        using namespace daioh;
        Board &board = *g_board;
        if ((c.a[4] & 0xFFFFFF) != kShip1 || !Steered(board) || g_askedIn == kNever || board.frame < g_askedIn ||
            board.frame > g_askedIn + kLateMost) {
            return false;
        }
        const auto at = [&board](const int32_t place[2]) {
            return Place(board, kShip1 + kUpOffset) == place[0] && Place(board, kShip1 + kAcrossOffset) == place[1];
        };
        if (!at(g_from) && !at(g_put)) {
            return false;
        }
        g_put[0] = g_to[0];
        g_put[1] = g_to[1] - View(board);
        PutPlace(board, kShip1 + kUpOffset, g_put[0] - Signed(board, kShip1 + kUpSpeed) * 256);
        PutPlace(board, kShip1 + kAcrossOffset, g_put[1] - Signed(board, kShip1 + kAcrossSpeed) * 256);
        return false; // (the game's own step goes on, and takes it there)
    }
    // With the board's jumper for the Japanese panel (one shot, of the kind last taken up, and one bomb: the game's first two
    // buttons) the touch controls' three shots are the one, and their bomb the bomb (Game::touchButtons, Game::touchLabel)
    bool OneShot(const Board &board) {
        return !(board.dips[1] & 1);
    }
    uint32_t TouchButtons(const Board &board, uint32_t bits) {
        constexpr uint32_t kShots = kInButton1 | kInButton2 | kInButton3;
        if (!OneShot(board)) {
            return bits;
        }
        return (bits & ~(kShots | kInButton4)) | (bits & kShots ? kInButton1 : 0u) | (bits & kInButton4 ? kInButton2 : 0u);
    }
    const char *TouchLabel(const Board &board, int button) {
        return OneShot(board) && button < 3 ? "SHOT" : nullptr;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace daioh;
        shmup::Facts f;
        for (int n = 1; n <= kStages; n++) {
            f.stages.push_back("Stage " + std::to_string(n));
        }
        f.newGame = shmup::HookAt(kNewGame);
        f.coinAtStart = true; // (the attract show looks for the coin itself, and takes a while over its title)
        f.startAgain = 30;
        f.stageWord = kStage;
        f.beginStage = shmup::HookAt(kStageBegins);
        f.newGameStage = [](M68K &, Board &board, int stage) { Put(board, kStage, stage); };
        f.ships = kShips1 + 1;
        f.bombs = kBombs1 + 1;
        f.safeSwitch = [](Board &, bool on) { g_outOfHarm = on; };
        f.bossOn = BossOn;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(kCredits, f);
        // Japhei's option, after the game's own
        static const size_t respawnAt = g.features.size();
        g.features.push_back(RespawnFeature());
        static void (*const shared)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            SetRespawn(respawnAt < values.size() && values[respawnAt] != 0);
            shared(board, values);
        };
        g.easier.push_back("respawn_in_place");
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            g_board = &board;
            AddHook(shmup::HookAt(kShipsTested), "daioh: the ships tested", ShipsTested);
            AddHook(shmup::HookAt(kStepNext), "daioh: a ship's step", StepNext);
            InstallRespawn();
        };
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) {
            ar.Pod(g_askedIn);
            ar.Pod(g_to);
            ar.Pod(g_from);
            ar.Pod(g_put);
        };
        g.shipAt = ShipAt;
        g.touchButtons = TouchButtons;
        g.touchLabel = TouchLabel;
        g.playing = [](Board &board) { return Playing(board); };
        g.score = [](const Board &board) {
            return Playing(board) ? static_cast<long long>(Word(board, kScore1)) << 16 | Word(board, kScore1 + 2) : -1LL;
        };
        g.stageNames = f.stages;
        g.stage = [](const Board &board) {
            const int stage = Word(board, kStage);
            return Playing(board) && stage < kStages ? stage : -1;
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

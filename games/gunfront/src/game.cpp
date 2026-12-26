// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Gun Frontier: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/shmup.h"
#include "gunfront.h"
#include "japhei.h"

#include <algorithm>
#include <cmath>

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
    bool Playing(const Board &board) {
        using namespace gunfront;
        return board.ram[kPlayers & 0xFFFF] != 0 && !(board.ram[kDoing & 0xFFFF] & kAttract);
    }
    bool BossOn(const Board &board) {
        using namespace gunfront;
        const int stage = Word(board, kStage);
        return (board.ram[kStageIsAt & 0xFFFF] & kBossOn) || (stage == 3 && Word(board, kDistance) >= kBattleship) ||
               stage == kStages;
    }

    // Out of harm: what touched the ship is forgotten as the game goes to look at it
    Board *g_board = nullptr;
    bool g_outOfHarm = false;
    bool ForgetHit(M68K &c) {
        if (g_outOfHarm) {
            Put(*g_board, c.a[1] + 4, 0);
        }
        return false; // (the game's own code goes on)
    }

    // The boxes the game's hit test uses, read as it reads them
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace gunfront;
        if (board.ram[kPlayers & 0xFFFF] == 0) {
            return; // (nobody in the game: the records keep what was last there while a continue is offered)
        }
        const int view = Signed(board, kView);
        // (an edge itself touches between two boxes, and does not between a box and the ship's or a bullet's place)
        auto boxes = [&](uint32_t first, uint32_t count, HitBox::Kind kind, int edge, bool needsPower) {
            for (uint32_t at = first; at < first + count * kBoxSize; at += kBoxSize) {
                if (Signed(board, at) <= 0 || (needsPower && Word(board, at + 2) == 0)) {
                    continue;
                }
                const int x = Signed(board, at + 8), y = Signed(board, at + 10) - view;
                const int dx = Signed(board, at + 12), dy = Signed(board, at + 14);
                out.push_back({static_cast<float>(x - dx + 1 - edge), static_cast<float>(y - dy + 1 - edge),
                               static_cast<float>(x + dx + edge), static_cast<float>(y + dy + edge), kind});
            }
        };
        boxes(kGroundBoxes, kGroundBoxCount, HitBox::Ground, 1, false);
        boxes(kEnemyBoxes, kEnemyBoxCount, HitBox::Body, 0, false);
        boxes(kTouchBoxes, kTouchBoxCount, HitBox::Body, 0, true);
        boxes(kShotBoxes, kShotBoxCount, HitBox::Shot, 1, false);
        if (!(board.ram[kBombOff & 0xFFFF] & 0x80)) {
            boxes(kBombBoxes, kBombBoxCount, HitBox::Shot, 1, false);
        }
        boxes(kBulletBoxes, kBulletBoxCount, HitBox::Bullet, 0, false);
        boxes(kShipBoxes, kShipBoxCount, HitBox::Ship, 1, false);
    }

    // Touch movement 1:1 (Game::moveShip, Game::shipAt): player 1's ship put as the game takes the stick's step, its edges
    // seen to (kStepsTaken), a step short of where the finger has it, whatever that step is. Its place across is taken
    // from the view, as it is seen. The view follows the ship once it has moved, for as long as it takes at a pixel a
    // frame: while the finger has the ship, it goes along with the view, and so stays where it is in the picture. Frames
    // are run in between that are then taken back (run-ahead's, the input lag readout's looks), so that the last frame
    // the stick was taken in can be ahead of the board's, and what was asked is not used up by a step: it holds for the
    // first from where the ship was as it was asked
    constexpr uint64_t kNever = ~uint64_t(0), kLateMost = 8; // (the game's own frame can take a few of the board's)
    uint64_t g_steeredIn = kNever; // the board's frame in which the game last took player 1's stick
    uint64_t g_askedIn = kNever;   // ... and the one in which 1:1 last said where the ship is to be: up, and across as seen
    double g_to[2];
    double g_from[2];    // (the ship's place then)
    bool g_held = false; // (the ship put this frame: the view is still to move)
    double Place(const Board &board, uint32_t address) {
        return Signed(board, address) + Word(board, address + 2) / 65536.0;
    }
    void PutPlace(Board &board, uint32_t address, int32_t place) {
        Put(board, address, place >> 16);
        Put(board, address + 2, place);
    }
    bool Steered(const Board &board) {
        using namespace gunfront;
        return Playing(board) && Signed(board, kPlayer1) >= 0 && Word(board, kPlayer1 + 6) <= kBlowingUp && g_steeredIn != kNever &&
               board.frame + kLateMost >= g_steeredIn && board.frame <= g_steeredIn + kLateMost;
    }
    bool Asked(const Board &board) {
        using namespace gunfront;
        return g_askedIn != kNever && board.frame >= g_askedIn && board.frame - g_askedIn <= kLateMost &&
               Place(board, kPlayer1 + kUpOffset) == g_from[0] && Place(board, kPlayer1 + kAcrossOffset) == g_from[1];
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        using namespace gunfront;
        if (!Steered(board)) {
            return false;
        }
        x = static_cast<float>(Place(board, kPlayer1 + kUpOffset));
        y = static_cast<float>(Place(board, kPlayer1 + kAcrossOffset) - Signed(board, kView));
        return true;
    }
    // (put or not: where 1:1 asks for the ship to be is all that is kept, and TakeSteps puts it there)
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        using namespace gunfront;
        if (!Steered(board)) {
            g_askedIn = kNever;
            return false;
        }
        if (!put) {
            const double view = Signed(board, kView);
            g_to[0] = std::clamp(static_cast<double>(x), double(kUpEdges[0]), double(kUpEdges[1]));
            g_to[1] = std::clamp(static_cast<double>(y), std::max<double>(kSeenEdges[0], kAcrossEdges[0] - view),
                                 std::min<double>(kSeenEdges[1], kAcrossEdges[1] - view));
            x = static_cast<float>(g_to[0]);
            y = static_cast<float>(g_to[1]);
            g_askedIn = board.frame;
            g_from[0] = Place(board, kPlayer1 + kUpOffset);
            g_from[1] = Place(board, kPlayer1 + kAcrossOffset);
        }
        return true;
    }
    // The game about to take player 1's step, in the stages and in the duel
    bool TakeSteps(M68K &c) {
        using namespace gunfront;
        Board &board = *g_board;
        if ((c.a[0] & 0xFFFFFF) != kPlayer1) {
            return false;
        }
        g_steeredIn = board.frame;
        g_held = Asked(board) && Playing(board);
        const int stick = static_cast<int>(c.d[0] & 0xFFFF);
        if (!g_held || stick < kStepsFrom || stick > kStepsTo) {
            return false;
        }
        const uint32_t step = kSteps + static_cast<uint32_t>(stick - kStepsFrom) * 8;
        const auto less = [&board](double to, uint32_t from) {
            return static_cast<int32_t>(std::lround(to * 65536.0)) - static_cast<int32_t>(board.Fetch16(from) << 16 | board.Fetch16(from + 2));
        };
        PutPlace(board, kPlayer1 + kUpOffset, less(g_to[0], step));
        PutPlace(board, kPlayer1 + kAcrossOffset, less(g_to[1] + Signed(board, kView), step + 4));
        return false; // (the game's own code goes on, and takes the step)
    }
    bool TakeDuelSteps(M68K &c) {
        return g_board->ram[gunfront::kDuelStickOff & 0xFFFF] == 0 && TakeSteps(c);
    }
    bool ViewMoved(M68K &) {
        using namespace gunfront;
        if (g_held) {
            Put(*g_board, kPlayer1 + kAcrossOffset,
                Word(*g_board, kPlayer1 + kAcrossOffset) + Signed(*g_board, kView) + Signed(*g_board, kViewDrawn));
        }
        return false;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace gunfront;
        shmup::Facts f;
        for (int n = 1; n <= kStages; n++) {
            f.stages.push_back("Stage " + std::to_string(n));
        }
        f.newGame = shmup::HookAt(kNewGame);
        f.stageWord = kStage;
        f.beginStage = shmup::HookAt(kStageBegins);
        f.newGameStage = [](M68K &, Board &board, int stage) {
            // (the stage, and the least rank the game gives it: what beating the stages before would have left)
            Put(board, kStage, stage + 1);
            const int least = board.Fetch16(kRankByStage + static_cast<uint32_t>(stage + 1) * 2);
            Put(board, kRankLeast, least);
            if (Signed(board, kRank) < static_cast<int16_t>(least)) {
                Put(board, kRank, least);
            }
        };
        f.ships = kShips;
        f.bombs = kBombs;
        f.bombsHeld = 1; // (one whole bomb: a game begins with parts of one)
        f.safeSwitch = [](Board &, bool on) { g_outOfHarm = on; };
        f.bossOn = BossOn;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(kCredits, f);
        // Japhei's options, after the game's own
        static const size_t japheis = g.features.size();
        const std::vector<recomp::FeatureInfo> options = JapheisFeatures();
        g.features.insert(g.features.end(), options.begin(), options.end());
        for (const recomp::FeatureInfo &option : options) {
            g.easier.push_back(option.name);
        }
        static void (*const before)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            before(board, values);
            JapheisFrame(board, &values[japheis]);
        };
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            g_board = &board;
            AddHook(shmup::HookAt(kShipHitTaken), "gunfront: a hit", ForgetHit);
            AddHook(shmup::HookAt(kDuelHitTaken), "gunfront: a hit in the duel", ForgetHit);
            AddHook(shmup::HookAt(kStepsTaken), "gunfront: a ship's step", TakeSteps);
            AddHook(shmup::HookAt(kDuelStepsTaken), "gunfront: a ship's step in the duel", TakeDuelSteps);
            AddHook(shmup::HookAt(kViewMoved), "gunfront: the view moved", ViewMoved);
            AddHook(shmup::HookAt(kDuelViewMoved), "gunfront: the view moved in the duel", ViewMoved);
            InstallJapheis(board);
        };
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) {
            ar.Pod(g_steeredIn);
            ar.Pod(g_askedIn);
            ar.Pod(g_to);
            ar.Pod(g_from);
            ar.Pod(g_held);
        };
        g.shipAt = ShipAt;
        g.playing = [](Board &board) { return Playing(board); };
        g.score = [](const Board &board) {
            return Playing(board) ? static_cast<long long>(Word(board, kScore)) << 16 | Word(board, kScore + 2) : -1LL;
        };
        g.stage = [](const Board &board) {
            const int stage = Word(board, kStage);
            return Playing(board) && stage >= 1 && stage <= kStages ? stage - 1 : -1;
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

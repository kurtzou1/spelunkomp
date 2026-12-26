// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// DoDonPachi II: Bee Storm: the game's own features (free play; the training features from its facts:
// runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/shmup.h"
#include "ddp2.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace spelunk {

namespace {
    int Word(const Board &board, uint32_t address) {
        const size_t mask = board.ram.size() - 1;
        return (board.ram[address & mask] << 8) | board.ram[(address + 1) & mask];
    }
    int Signed(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Word(board, address));
    }
    uint32_t Long(const Board &board, uint32_t address) {
        return static_cast<uint32_t>(Word(board, address)) << 16 | static_cast<uint32_t>(Word(board, address + 2));
    }
    // A word of the RAM shared with the ARM, at the 68000's D00000 + offset (the ARM's memory is low byte first)
    int Shared(const Board &board, uint32_t offset) {
        return static_cast<int16_t>(board.armShared[offset & 0xFFFF] | board.armShared[(offset + 1) & 0xFFFF] << 8);
    }

    // The boxes the game's hit tests (15028E and what it calls) use, read as they read them. The game's places are
    // the picture's pixels as the board draws it.
    void BoxesNow(const Board &board, std::vector<HitBox> &out) {
        using namespace ddp2;
        // (from a to b with both in the box)
        auto closed = [&](int x0, int y0, int x1, int y1, HitBox::Kind kind) {
            out.push_back({static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1 + 1), static_cast<float>(y1 + 1), kind});
        };
        // (the tests of the laser and the bee storm want an enemy's box to reach past the edge: neither edge is in it)
        auto open = [&](int x0, int y0, int x1, int y1) {
            if (x1 - x0 > 1 && y1 - y0 > 1) {
                out.push_back({static_cast<float>(x0 + 1), static_cast<float>(y0 + 1), static_cast<float>(x1), static_cast<float>(y1), HitBox::Shot});
            }
        };
        // (every test is for a ship that is flown: with none, nothing is tested, and the records are what the last game
        // left)
        if (Word(board, kShip1 + kShipState) != 4 && Word(board, kShip2 + kShipState) != 4) {
            return;
        }
        for (int n = 0; n < kEnemySlots; n++) {
            const uint32_t enemy = kEnemies + static_cast<uint32_t>(n) * kEnemySize;
            if (!Word(board, enemy + kEnemyThere)) {
                continue;
            }
            const int boxes = Word(board, enemy + kEnemyBoxes);
            for (int k = 0; k < boxes && k < 10; k++) {
                const uint32_t box = enemy + kEnemyBox + static_cast<uint32_t>(k) * kBoxSize;
                const int flags = Word(board, box);
                if (!(flags & 3) || static_cast<int32_t>(Long(board, box + 0xC)) <= 0) {
                    continue;
                }
                closed(Signed(board, box + 4), Signed(board, box + 6), Signed(board, box + 8), Signed(board, box + 10),
                       (flags & 2) ? HitBox::Body : HitBox::Ground);
            }
        }
        const bool beeStorm = Word(board, kBeeStormOn) == 1;
        if (beeStorm) {
            const int x = Signed(board, Long(board, kBeeStorm + 0xE)), y = Signed(board, Long(board, kBeeStorm + 0x12));
            open(x - Signed(board, kBeeStorm + 0x18), y - Signed(board, kBeeStorm + 0x1A), x, y + Signed(board, kBeeStorm + 0x1A));
            const int from = x - Signed(board, kBeeStorm + 0x2E2), side = y + Signed(board, kBeeStorm + 0x2A) - Signed(board, kBeeStorm + 0x16);
            open(from, side, from + Word(board, kBeeStorm + 6) * 32 + (board.ram[(kBeeStorm + 2) & 0x1FFFF] ? 0 : 32),
                 side + 2 * Signed(board, kBeeStorm + 0x16));
        }
        for (int player = 0; player < 2; player++) {
            const uint32_t ship = player ? kShip2 : kShip1, laser = player ? kLaser2 : kLaser1;
            if (Word(board, ship + kShipState) != 4) {
                continue;
            }
            const int x = Signed(board, ship + kShipX), y = Signed(board, ship + kShipY);
            closed(x - 4, y - 3, x + 4, y + 3, HitBox::Ship);
            if (beeStorm) {
                continue;
            }
            if (board.ram[laser & 0x1FFFF] >= 4) {
                const int lx = Signed(board, Long(board, laser + 8)), ly = Signed(board, Long(board, laser + 0xC));
                open(lx - Signed(board, laser + 0x16), ly - Signed(board, laser + 0x18), lx, ly + Signed(board, laser + 0x18));
                const int from = lx - Signed(board, laser + 0x1CC), to = from + board.ram[(laser + 3) & 0x1FFFF] * 32;
                const int side = ly - Signed(board, laser + 0x1CE), far = side + Signed(board, laser + 0x14);
                open(from, side, to, far);
                if (!board.ram[(laser + 2) & 0x1FFFF]) {
                    open(to, side, to + 32, far);
                }
                continue;
            }
            for (int n = 0; n < kShotSlots; n++) {
                const uint32_t shot = (player ? kShots2 : kShots1) + static_cast<uint32_t>(n) * kShotSize;
                const int x0 = Signed(board, shot + 0x14), x1 = Signed(board, shot + 0x18);
                if (x1 >= x0) {
                    closed(x0, Signed(board, shot + 0x16), x1, Signed(board, shot + 0x1A), HitBox::Shot);
                }
            }
        }
        for (int n = 0; n < kBulletSlots; n++) {
            const uint32_t at = kBullets + static_cast<uint32_t>(n) * kBulletSize;
            if (Shared(board, at) == 2) {
                closed(Shared(board, at + 6), Shared(board, at + 8), Shared(board, at + 6), Shared(board, at + 8), HitBox::Bullet);
            }
        }
    }

    // The boxes for the picture on show. The board shows a sprite list a frame after the game made it (the DMA takes
    // the list late in a frame and the chip shows it the next: machine/pgm.h), and this game makes its list from the
    // same places its tests use, in the same frame (Cave's games on the board are a frame behind in their lists
    // already, so the port draws a PGM game's boxes with no lag: Hw::kPictureLag). So what is drawn with a frame's
    // picture is the frame before's boxes: kept here from the last call, when that was for the frame before (after a
    // rewind or a state loaded, for one frame, the frame's own). Only drawn: no part of the game's state.
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        static std::vector<HitBox> now, before;
        static uint64_t frame = ~0ull;
        if (board.frame != frame) {
            std::vector<HitBox> read;
            BoxesNow(board, read);
            before = board.frame == frame + 1 ? now : read;
            now = std::move(read);
            frame = board.frame;
        }
        out.insert(out.end(), before.begin(), before.end());
    }

    // Free play. A credit put in the game's counter, as the toolkit's other games are given one, is not enough here:
    // the demonstration and the title go to the "push start" screen only for a coin they are told of (the coin's
    // code, 14A0E6, puts a message in a queue), and a press of Start before that screen is up (some 45 frames after
    // the coin) is lost. So a credit is kept in by the board's own coin switch: whenever the counter is at 0 a coin is
    // dropped, the game is at its "push start" screen before the player is, and Start is the player's own press, with
    // no wait. (featureWords[1]: the frames since the coin's drop, plus one. runtime/arcade.h's CreditAtStart is given
    // no counter here and does nothing but keep the Start switches in featureWords[0].)
    constexpr uint32_t kCoinFrames = 6, kCoinRest = 12;
    void KeepCoin(Board &board, bool on) {
        uint32_t &since = board.featureWords[1];
        if (since) {
            since++;
            if (since == 1 + kCoinFrames) {
                board.systemHeld = 0;
            } else if (since == 1 + kCoinFrames + kCoinRest) {
                since = 0;
            }
            return;
        }
        if (on && board.frame > 1200 && board.ram[ddp2::kCredits & (board.ram.size() - 1)] == 0) {
            since = 1;
            board.systemHeld = kSysCoin1;
        }
    }

    size_t g_endlessBombs = ~size_t(0);
    Board *g_board = nullptr;

    // Touch movement 1:1 (Game::moveShip, Game::shipAt). The view follows player 1's ship across: a pixel a frame toward
    // a goal the ship's place sets as it steps (15225C), and each pixel it moves moves the ship back by one in the
    // picture, the frame after (kViewShift, before the ship's own step). So the ship's place, as 1:1 takes it, is the
    // one that move leaves it at; and while the finger holds the ship, the view still moving, the ship is kept where the
    // finger has it on the screen (beforeFrame, HoldShip), as a ship the stick steers is when the stick is held. The
    // place is the middle of its box (HitBoxes), half a pixel on from the record's
    void PutWord(Board &board, uint32_t address, int value) {
        const size_t mask = board.ram.size() - 1;
        board.ram[address & mask] = static_cast<uint8_t>(value >> 8);
        board.ram[(address + 1) & mask] = static_cast<uint8_t>(value);
    }
    // Player 1's ship steered by the stick: in a game (not the attract show's demonstration), player 1 alone in, the
    // ship flown (not flown down by itself), the view not panning by itself
    bool Steered(const Board &board) {
        using namespace ddp2;
        return board.ram[kInGame & (board.ram.size() - 1)] == 1 && Word(board, kMode) != kModeDemo && Word(board, kPlayersIn) == 1 &&
               Word(board, kShip1 + kShipState) == 4 && Word(board, kShip1 + kShipFlownDown) != 2 && Word(board, kViewPan) == 0;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        using namespace ddp2;
        if (!Steered(board)) {
            return false;
        }
        x = static_cast<float>(Signed(board, kShip1 + kShipX)) + 0.5f;
        y = static_cast<float>(Signed(board, kShip1 + kShipY) + Signed(board, kViewShift)) + 0.5f;
        return true;
    }
    // 1:1 asks each frame where the ship is to be after it (put false), then, unless it is there, puts it a step short
    // of there, the stick pushed toward it (put true): the way pushed is the way from the one to the other. The ship is
    // put where its own step, as the stick pushed takes it (its fraction kept by the game), and the view's move leave it
    // at the place asked for first. The place asked for is kept, and the frame it was asked in, for HoldShip
    int g_to[2];
    bool g_asked = false;
    uint64_t g_askedIn = 0;
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        using namespace ddp2;
        if (!Steered(board)) {
            g_asked = false;
            return false;
        }
        const int alongTo = std::clamp(static_cast<int>(std::lround(x - 0.5f)), kAlongEdges[0], kAlongEdges[1]);
        const int acrossTo = std::clamp(static_cast<int>(std::lround(y - 0.5f)), kAcrossEdges[0], kAcrossEdges[1]);
        if (!put) {
            x = static_cast<float>(alongTo) + 0.5f;
            y = static_cast<float>(acrossTo) + 0.5f;
            g_to[0] = alongTo;
            g_to[1] = acrossTo;
            g_asked = true;
            g_askedIn = board.frame;
            return true;
        }
        const int to[2] = {g_asked ? g_to[0] : alongTo, g_asked ? g_to[1] : acrossTo};
        g_asked = false;
        const auto way = [](float d) { return d > 1 / 16.0f ? 1 : d < -1 / 16.0f ? -1 : 0; };
        const int alongWay = way(static_cast<float>(to[0]) + 0.5f - x), acrossWay = way(static_cast<float>(to[1]) + 0.5f - y);
        // (the ship's own steps: the edges are not reached from the places put, the place asked for being within them)
        const auto step = [&board](int way, int fraction, int speed) {
            return way ? (Signed(board, kShip1 + fraction) + way * Word(board, kShip1 + speed)) / 256 : 0;
        };
        const int alongStep = step(alongWay, kShipFractionAlong, acrossWay ? kShipSpeedAlongAside : kShipSpeedAlong);
        const int acrossStep = step(acrossWay, kShipFractionAcross, alongWay ? kShipSpeedAcrossAside : kShipSpeedAcross);
        PutWord(board, kShip1 + kShipX, to[0] - alongStep);
        PutWord(board, kShip1 + kShipY, to[1] - acrossStep - Signed(board, kViewShift));
        return true;
    }
    // Before a frame, while 1:1 holds the ship (it asked where the ship is to be in one of the last two frames): the
    // ship put back by the view's move to come, so that it stays where 1:1 left it on the screen; and the stick let go
    // is let go at once (the game would take a direction let go for one more frame, and step the ship past where 1:1
    // left it). If 1:1 puts the ship this frame, it is put anew
    constexpr int kHeldWithin = 8;
    void HoldShip(Board &board) {
        using namespace ddp2;
        if (g_askedIn == 0 || board.frame < g_askedIn || board.frame > g_askedIn + 2 || !Steered(board)) {
            return;
        }
        // (and only a ship about there, a step off at most: not another as that frame comes again after rewind, a save
        // state or Reset)
        if (std::abs(Signed(board, kShip1 + kShipX) - g_to[0]) > kHeldWithin || std::abs(Signed(board, kShip1 + kShipY) - g_to[1]) > kHeldWithin) {
            return;
        }
        const size_t mask = board.ram.size() - 1;
        for (int n = kStickControls[0]; n <= kStickControls[1]; n++) {
            const uint32_t control = kControls + static_cast<uint32_t>(n * kControlSize);
            if (board.ram[control & mask] == 1) {
                board.ram[control & mask] = 0;
                PutWord(board, control + 2, 0);
            }
        }
        PutWord(board, kShip1 + kShipX, g_to[0]);
        PutWord(board, kShip1 + kShipY, g_to[1] - Signed(board, kViewShift));
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Stage 7"};
        f.newGame = shmup::HookAt(ddp2::kNewGame);
        f.newGameStage = [](M68K &, Board &board, int choice) {
            // (Practice has four stages: a later one asked for is its last)
            const bool practice = Word(board, ddp2::kMode) == 0;
            const int place = practice && choice >= ddp2::kPracticeStages ? ddp2::kPracticeStages - 1 : choice;
            const uint32_t at = ddp2::kStageOrder & static_cast<uint32_t>(board.ram.size() - 1);
            const int before = place - 1; // (the stage's beginning adds one: FFFF for the first)
            board.ram[at] = static_cast<uint8_t>(before >> 8);
            board.ram[at + 1] = static_cast<uint8_t>(before);
        };
        f.beginStage = shmup::HookAt(ddp2::kBeginStage);
        f.stageWord = ddp2::kStageOrder;
        f.ships = ddp2::kShips;
        f.bombs = ddp2::kBombs;
        f.bombsHeld = ddp2::kBombsFull;
        f.safeFrames = ddp2::kSafeFrames;
        f.safeFramesHeld = 0x100;
        f.safeFramesBytes = 2;
        // (no word says a boss is on: the trip to the boss is ended by the hook at the boss's warning, below; this word
        // with no bits to look at only tells the shared code that the game has a cue)
        f.bossWord = ddp2::kStageOrder;
        f.bossBits = 0;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(0, f);
        for (size_t n = 0; n < g.features.size(); n++) {
            if (g.features[n].name == "endless_bombs") {
                g_endlessBombs = n;
            }
        }
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) { ar.Pod(g_to); ar.Pod(g_askedIn); };
        g.shipAt = ShipAt;
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            // A boss's warning begins: a trip to the boss (runtime/shmup.cpp: the frames run unseen towards it, kept
            // in featureWords[3]) is over
            g_board = &board;
            AddHook(shmup::HookAt(ddp2::kBossWarning), "ddp2: a boss's warning", [](M68K &) {
                if (getenv("SPELUNK_TRACE_MODES")) {
                    fprintf(stderr, "a boss's warning: frame %llu%s\n", static_cast<unsigned long long>(g_board->frame),
                            g_board->featureWords[3] ? " (the trip to the boss ends)" : "");
                }
                g_board->featureWords[3] = 0;
                return false;
            });
        };
        static void (*const rest)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            KeepCoin(board, values[0] != 0);
            rest(board, values);
            HoldShip(board);
            // (a ship of the Energy kind has its gauge where the bombs are counted: kept full instead)
            if (board.frame >= 1200 && g_endlessBombs < values.size() && values[g_endlessBombs] &&
                board.ram[ddp2::kWeaponKind & (board.ram.size() - 1)] == 2) {
                board.ram[ddp2::kBombs & (board.ram.size() - 1)] = ddp2::kEnergyFull;
            }
        };
        // (the stage played, for Side art's Follow the stage: its place in the mode's order, FFFF before a game)
        g.stage = [](const Board &board) {
            const int place = Word(board, ddp2::kStageOrder);
            return place < 7 ? place : -1;
        };
        // (the score by stage: while a player's game is played, not the attract show's demonstration; Practice's bests
        // apart from the whole game's)
        static constexpr auto playing = [](const Board &board) {
            return board.ram[ddp2::kInGame & (board.ram.size() - 1)] == 1 && Word(board, ddp2::kMode) != ddp2::kModeDemo &&
                   Word(board, ddp2::kStageOrder) < 7;
        };
        g.score = [](const Board &board) -> long long {
            return playing(board) ? FromBcd(static_cast<uint32_t>(Word(board, ddp2::kScore1)) << 16 | static_cast<uint32_t>(Word(board, ddp2::kScore1 + 2))) : -1;
        };
        static int (*const sideArt)(const Board &) = g.stage;
        g.stage = [](const Board &board) { return playing(board) ? sideArt(board) : -1; };
        g.stagePicture = sideArt;
        g.mode = [](const Board &board) { return Word(board, ddp2::kMode); };
        g.stageNames = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Stage 7"};
        return g;
    }();
    return game;
}

} // namespace spelunk

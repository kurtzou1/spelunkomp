// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy and Japhei. Part of spelunkomp.
// Storm Blade: the game's own features (free play and the training features, from its facts: runtime/shmup.h; and
// Japhei's continue in the final stage, from his Storm Blade port).
#include "../../../runtime/shmup.h"
#include "stmblade.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace spelunk {

namespace {
    using namespace stmblade;

    uint8_t Byte(const Board &board, uint32_t address) {
        return board.ram[address & (board.ram.size() - 1)];
    }
    int16_t Signed(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Byte(board, address) | Byte(board, address + 1) << 8);
    }
    uint32_t Dword(const Board &board, uint32_t address) {
        return Byte(board, address) | Byte(board, address + 1) << 8 | Byte(board, address + 2) << 16 |
               static_cast<uint32_t>(Byte(board, address + 3)) << 24;
    }
    // (the program's, as the V60 sees it from C00000)
    uint32_t ProgramDword(const Board &board, uint32_t address) {
        const size_t at = (address - board.romBase) & (board.program.size() - 1);
        return board.program[at] | board.program[at + 1] << 8 | board.program[at + 2] << 16 |
               static_cast<uint32_t>(board.program[at + 3]) << 24;
    }
    int16_t ProgramSigned(const Board &board, uint32_t address) {
        const size_t at = (address - board.romBase) & (board.program.size() - 1);
        return static_cast<int16_t>(board.program[at] | board.program[at + 1] << 8);
    }

    // --- In play: a player's ship flies, or comes in (the attract show's records say so too, with no player in the
    // game) ---
    bool Flown(const Board &board) {
        const uint8_t playing = Byte(board, kPlaying);
        const auto flown = [&board](uint32_t record) {
            const uint8_t state = Byte(board, record + kStateOffset);
            return state == kFlying || state == kComingIn;
        };
        return ((playing & 1) && flown(kPlayer1)) || ((playing & 2) && flown(kPlayer1 + kPlayerSize));
    }

    // --- A game begun at a later stage ---
    // As a new game's first stage begins (its place 0, the game played) its place is put at the stage chosen: the
    // game takes the stage from its order there, as at the end of the stage before
    bool ToStage(Board &board, int stage) {
        if (Byte(board, kPosition) != 0 || !(Byte(board, kPlaying) & 3)) {
            return false;
        }
        board.ram[kPosition] = static_cast<uint8_t>(stage);
        return true;
    }

    // --- The boss: its tune playing, or the carrier there ---
    bool BossOn(const Board &board) {
        const uint32_t tune = Dword(board, kTune);
        for (uint32_t boss : kBossTunes) {
            if (tune == kTunes + ProgramDword(board, kTunes + boss * 8 + 4)) {
                return true;
            }
        }
        return Byte(board, kStage) == kCarrierStage && static_cast<uint16_t>(Signed(board, kStageTime)) >= kCarrierTime;
    }

    // --- Out of harm: the game's collisions with the ship let through, as a ship just come in has them ---
    bool g_safe = false;
    void OutOfHarm(Board &, bool on) {
        g_safe = on;
    }

    // --- Japhei's continue in the final stage ---
    bool g_finalContinue = false;

    // --- Touch movement 1:1 (Game::moveShip, Game::shipAt) ---
    // Player 1's ship's place, 16.16 numbers (stmblade.h). In the picture its place is the middle of its box (HitBoxes):
    // along, 2 less; across, from the view, half a pixel on. Each frame the view moves first, toward the goal the ship's
    // place sets, then the ship takes the stick's step: so 1:1 puts the ship once the view has moved (kShipsMove), the
    // view following, as ever, where the ship was. While the finger holds the ship (1:1 asked where it is to be, and put
    // it nowhere), the ship is kept there in the picture: its place across moved with the view
    int32_t Long(const Board &board, uint32_t address) {
        return static_cast<int32_t>(Dword(board, address));
    }
    void PutLong(Board &board, uint32_t address, int32_t value) {
        for (uint32_t i = 0; i < 4; i++) {
            board.ram[(address + i) & (board.ram.size() - 1)] = static_cast<uint8_t>(static_cast<uint32_t>(value) >> (i * 8));
        }
    }
    int32_t Fixed(double place) {
        return static_cast<int32_t>(std::lround(place * 65536.0));
    }
    int Whole(int32_t place) {
        return place >> 16;
    }
    int ViewMoved(const Board &board, int view, int32_t across) {
        const int goal = ProgramSigned(board, kViewGoals + static_cast<uint32_t>(std::clamp(Whole(across), 0, kAcrossEdges[1])) * 2);
        const int step = std::clamp((goal - view) >> 3, -4, 4);
        return step ? view + step : goal;
    }
    // Player 1's ship steered by the stick: player 1 alone in the game (not its demonstration), the ship flying, or
    // coming in but flown in
    bool Steered(const Board &board) {
        const uint8_t state = Byte(board, kPlayer1 + kStateOffset);
        return Byte(board, kPlaying) == 1 && Byte(board, kDemo) == 0 &&
               (state == kFlying || (state == kComingIn && Byte(board, kPlayer1 + kSafeOffset) < kSteeredFrom));
    }
    struct Place {
        int32_t along, across;
    };
    int32_t Step(const Board &board, uint32_t tables, int kind, int stick) {
        const uint32_t table = ProgramDword(board, tables + static_cast<uint32_t>(kind) * 4);
        return static_cast<int32_t>(ProgramDword(board, table + static_cast<uint32_t>(stick) * 4));
    }
    // The ship's step from `at`, the view moved to `view`, the stick pushed along and across (-1, 0, 1)
    Place Stepped(const Board &board, Place at, int view, int along, int across) {
        const int kind = Byte(board, kPlayer1 + kKindOffset) & 3;
        const int least = kind == 3 ? kAlongLeastKind3 : kAlongEdges[0];
        int stick = (along > 0 ? 0b0100 : along < 0 ? 0b1000 : 0b1100) | (across > 0 ? 0b10 : across < 0 ? 0b01 : 0b11);
        if ((along > 0 && at.along == kAlongEdges[1] * 65536) || (along < 0 && at.along == least * 65536)) {
            stick |= 0b1100;
        }
        if (across) {
            const int to = Whole(at.across + across * kBandStep * 65536) - view;
            if (to < kBandAcross[0] || to > kBandAcross[1]) {
                stick |= 0b11;
            }
        }
        Place to{at.along + Step(board, kStepsAlong, kind, stick), at.across + Step(board, kStepsAcross, kind, stick)};
        if (Whole(to.along) > kAlongEdges[1]) {
            to.along = kAlongEdges[1] * 65536;
        } else if (Whole(to.along) < least) {
            to.along = least * 65536;
        }
        if (Whole(to.across) > kAcrossEdges[1]) {
            to.across = kAcrossEdges[1] * 65536;
        } else if (Whole(to.across) < kAcrossEdges[0]) {
            to.across = kAcrossEdges[0] * 65536;
        }
        return to;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        if (!Steered(board)) {
            return false;
        }
        x = static_cast<float>(Long(board, kPlayer1) / 65536.0 - 2);
        y = static_cast<float>((Long(board, kPlayer1 + 4) - Signed(board, kCamera) * 65536) / 65536.0 + 0.5);
        return true;
    }
    // 1:1 asks each frame where the ship is to be after it (put false), then, unless it is there, puts it a step short
    // of there, the stick pushed toward it (put true): the way pushed is the way from the one to the other. The ship is
    // put (kShipsMove) where its step, as the game takes it (the step pushed, or not taken across out of the band, the
    // edges), leaves it at the place asked for first. Asked for: within the edges, and across within the band
    struct Pending {
        bool put = false, hold = false;
        Place at{};
        int view = 0;       // (as 1:1 asked)
        uint64_t asked = 0; // (the frame it was asked in ...
        Place from{};       // ... and the ship's place then)
    };
    Pending g_pending;
    // What 1:1 asked, for the ship's move that begins now. A frame of the game's that runs late makes the move in the
    // board's next, and frames are run in between that are then taken back (run-ahead's, the input lag readout's looks):
    // so it is not used up, but holds for the first move from where the ship was as it was asked, a few frames on at most.
    // Not that frame come again after rewind, a save state or Reset
    constexpr uint64_t kAskedFor = 8;
    Pending Asked(const Board &board) {
        const bool now = board.frame >= g_pending.asked && board.frame <= g_pending.asked + kAskedFor &&
                         Long(board, kPlayer1) == g_pending.from.along && Long(board, kPlayer1 + 4) == g_pending.from.across;
        return now ? g_pending : Pending{};
    }
    double g_to[2];
    bool g_asked = false;
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        if (!Steered(board)) {
            g_pending = {};
            g_asked = false;
            return false;
        }
        const int kind = Byte(board, kPlayer1 + kKindOffset) & 3;
        const int least = kind == 3 ? kAlongLeastKind3 : kAlongEdges[0];
        const int view = Signed(board, kCamera), moved = ViewMoved(board, view, Long(board, kPlayer1 + 4));
        const Place from{Long(board, kPlayer1), Long(board, kPlayer1 + 4)};
        if (!put) {
            const double field = std::clamp(static_cast<double>(y) - 0.5 + moved,
                                            static_cast<double>(std::max(kAcrossEdges[0], moved + kBandAcross[0])),
                                            static_cast<double>(std::min(kAcrossEdges[1], moved + kBandAcross[1])));
            g_to[0] = std::clamp(static_cast<double>(x), least - 2.0, kAlongEdges[1] - 2.0);
            g_to[1] = field - moved + 0.5;
            x = static_cast<float>(g_to[0]);
            y = static_cast<float>(g_to[1]);
            g_asked = true;
            g_pending = {false, true, {}, view, board.frame, from};
            return true;
        }
        const double to[2] = {g_asked ? g_to[0] : x, g_asked ? g_to[1] : y};
        g_asked = false;
        const auto way = [](double d) { return d > 1 / 16.0 ? 1 : d < -1 / 16.0 ? -1 : 0; };
        const int along = way(to[0] - x), across = way(to[1] - y);
        const Place goal{Fixed(to[0] + 2), Fixed(to[1] - 0.5) + moved * 65536};
        // (the step as pushed, or, out of the band, along alone; the one that takes the ship there)
        Place best = goal;
        int64_t bestMiss = INT64_MAX;
        for (const int stick : {(along > 0 ? 0b0100 : along < 0 ? 0b1000 : 0b1100) | (across > 0 ? 0b10 : across < 0 ? 0b01 : 0b11),
                                (along > 0 ? 0b0100 : along < 0 ? 0b1000 : 0b1100) | 0b11}) {
            const Place at{goal.along - Step(board, kStepsAlong, kind, stick), goal.across - Step(board, kStepsAcross, kind, stick)};
            const Place got = Stepped(board, at, moved, along, across);
            const int64_t miss = std::abs(static_cast<int64_t>(goal.along) - got.along) + std::abs(static_cast<int64_t>(goal.across) - got.across);
            if (miss < bestMiss) {
                best = at;
                bestMiss = miss;
            }
        }
        g_pending = {true, false, best, view, board.frame, from};
        return true;
    }
    // As the players' ships move (after the view): the ship put where 1:1 asked for it, or held where it is in the
    // picture, the view's move taken with it
    void PutShip(Board &board) {
        const Pending pending = Asked(board);
        if (!Steered(board)) {
            return;
        }
        if (pending.put) {
            PutLong(board, kPlayer1, pending.at.along);
            PutLong(board, kPlayer1 + 4, pending.at.across);
        } else if (pending.hold) {
            const int32_t across = Long(board, kPlayer1 + 4) + (Signed(board, kCamera) - pending.view) * 65536;
            PutLong(board, kPlayer1 + 4, std::clamp(across, kAcrossEdges[0] * 65536, kAcrossEdges[1] * 65536 + 0xFFFF));
        }
    }

    void InstallHooks(Board &board) {
        for (const uint32_t at : kShipsMove) {
            board.cpu.SetHook(at, [](V60 &, void *on) { PutShip(*static_cast<Board *>(on)); }, &board);
        }
        board.cpu.SetHook(kBodiesTest, [](V60 &cpu, void *) {
            if (g_safe) {
                cpu.SetPc(kBodiesDone);
            }
        }, nullptr);
        board.cpu.SetHook(kBulletHit, [](V60 &cpu, void *) {
            if (g_safe) {
                cpu.SetPc(kBulletMissed);
            }
        }, nullptr);
        board.cpu.SetHook(kNoContinue, [](V60 &cpu, void *) {
            if (g_finalContinue) {
                cpu.SetPc(kNoContinueNext);
            }
        }, nullptr);
    }

    // --- The hit boxes ---
    // As the collisions see them (kCollisions): the ships' boxes for bullets (F399DD), the bullets' and the enemies'
    // bodies'. The game's places are the field's (x along the board's picture of 352 x 240, before it is stood
    // up, y down it), the picture kCamera lines down it
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        const int camera = Signed(board, kCamera);
        auto box = [&](int x, int y, int left, int top, int right, int bottom, HitBox::Kind kind) {
            y -= camera;
            out.push_back({static_cast<float>(x + left), static_cast<float>(y + top), static_cast<float>(x + right + 1),
                           static_cast<float>(y + bottom + 1), kind});
        };
        const uint8_t playing = Byte(board, kPlaying);
        for (uint32_t p = 0; p < 2; p++) {
            const uint32_t record = kPlayer1 + p * kPlayerSize;
            if ((playing & (1u << p)) && Byte(board, record + kStateOffset) != 3) {
                box(Signed(board, record + kX), Signed(board, record + kY), -10, -6, 5, 6, HitBox::Ship);
            }
        }
        for (uint32_t i = 0; i < kBulletCount; i++) {
            const uint32_t bullet = kBullets + i * 16;
            const uint8_t kind = Byte(board, bullet + 8);
            if (kind == 0 || kind >= 0x80 || kind == 0x54 || kind == 0x58 || kind == 0x5C || kind == 0x60) {
                continue;
            }
            const uint32_t at = ProgramDword(board, kBulletBoxes + kind);
            box(Signed(board, bullet + 2), Signed(board, bullet + 6), ProgramSigned(board, at), ProgramSigned(board, at + 2),
                ProgramSigned(board, at + 4), ProgramSigned(board, at + 6), HitBox::Bullet);
        }
        const uint32_t count = std::min<uint32_t>(Dword(board, kEnemyCount), 128);
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t object = Dword(board, kEnemyList + i * 4);
            if (object < kObjects || object + 0x40 > board.ramSize) {
                continue;
            }
            const uint32_t boxes = ProgramDword(board, kEnemyBoxes + Byte(board, object + 8));
            if (boxes == kNoBoxes || boxes < board.romBase) {
                continue;
            }
            const uint32_t n = std::min<uint32_t>(ProgramDword(board, boxes), 16);
            for (uint32_t k = 0; k < n; k++) {
                const uint32_t at = boxes + 4 + k * 16;
                box(Signed(board, object + 2), Signed(board, object + 6), ProgramSigned(board, at), ProgramSigned(board, at + 2),
                    ProgramSigned(board, at + 4), ProgramSigned(board, at + 6), HitBox::Body);
            }
        }
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        for (int stage = 1; stage <= 6; stage++) {
            f.stages.push_back("Stage " + std::to_string(stage));
        }
        f.scriptStage = kStageBegins;
        f.toStage = ToStage;
        f.shipFlown = Flown;
        f.bossOn = BossOn;
        f.ships = kPlayer1 + kShipsOffset;
        f.shipsKept = 2; // (the count has the ship flown in it: the game ends as it goes to 0)
        f.bombs = kPlayer1 + kBombsOffset;
        f.bombsHeld = 2;
        f.safeSwitch = OutOfHarm;
        f.hitTest = kCollisions;
        f.hitBoxes = HitBoxes;
        Game g = shmup::MakeGame(kCredits, f);
        // (the score by stage: player 1 in a real game; the attract show's demonstrations set kPlaying too, not kDemo)
        static constexpr auto playing = [](const Board &board) { return Byte(board, kDemo) == 0 && (Byte(board, kPlaying) & 1); };
        g.score = [](const Board &board) -> long long {
            const uint32_t tens = static_cast<uint32_t>(Byte(board, kScore1)) | static_cast<uint32_t>(Byte(board, kScore1 + 1)) << 8 |
                                  static_cast<uint32_t>(Byte(board, kScore1 + 2)) << 16 | static_cast<uint32_t>(Byte(board, kScore1 + 3)) << 24;
            return playing(board) ? static_cast<long long>(tens) * 10 : -1;
        };
        g.stage = [](const Board &board) { return playing(board) ? static_cast<int>(Byte(board, kPosition)) : -1; };
        g.stageNames = f.stages;
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) { ar.Pod(g_pending); };
        g.shipAt = ShipAt;
        static const size_t continueAt = g.features.size();
        g.features.push_back({"final_stage_continue", spelunk::kModsPage, "Continue in the final stage",
                              "The last ship lost in the sixth stage offers a continue, as in the other stages. Off: as the "
                              "board, the game ends there. By Japhei.",
                              0, {}});
        static void (*const before)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            g_finalContinue = continueAt < values.size() && values[continueAt] != 0;
            before(board, values);
        };
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            InstallHooks(board);
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Twin Eagle II: the game's own features (free play from the board's switch, and the training features, from its
// facts: runtime/shmup.h).
#include "../../../runtime/shmup.h"
#include "twineag2.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace spelunk {

namespace {
    using namespace twineag2;

    uint8_t Byte(const Board &board, uint32_t address) {
        return board.ram[address & (board.ram.size() - 1)];
    }
    int16_t Signed(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Byte(board, address) | Byte(board, address + 1) << 8);
    }
    void SetWord(Board &board, uint32_t address, uint16_t value) {
        board.ram[address & (board.ram.size() - 1)] = static_cast<uint8_t>(value);
        board.ram[(address + 1) & (board.ram.size() - 1)] = static_cast<uint8_t>(value >> 8);
    }

    bool InGame(const Board &board, uint32_t record) {
        return Byte(board, record + kLoopOffset) != 0;
    }

    // --- In play: a player's ship flies (the attract show's records say so too, with no player in the game) ---
    bool Flown(const Board &board) {
        for (uint32_t p = 0; p < 2; p++) {
            const uint32_t record = kPlayer1 + p * kPlayerSize;
            if (InGame(board, record) && Byte(board, record + kStateOffset) == kFlying) {
                return true;
            }
        }
        return false;
    }

    // --- A game begun at a later stage ---
    // As a new game's first map is shown (the first stage's, its first area to come), the stage is put at the one
    // chosen: the map is that stage's, its areas picked from as ever. (The second loop's first map is not touched: the
    // game starts it as it does a new game, the stage at 0, but its players' loop is 2.)
    bool ToStage(Board &board, int stage) {
        bool newGame = false;
        for (uint32_t p = 0; p < 2; p++) {
            const uint8_t loop = Byte(board, kPlayer1 + p * kPlayerSize + kLoopOffset);
            if (loop > 1) {
                return false;
            }
            newGame = newGame || loop == 1;
        }
        if (!newGame || Signed(board, kStage) != 0 || Signed(board, kArea) != 0) {
            return false;
        }
        SetWord(board, kStage, static_cast<uint16_t>(stage));
        SetWord(board, kStageShown, static_cast<uint16_t>(stage + 1));
        return true;
    }

    // --- The boss: its tune asked for ---
    bool BossOn(const Board &board) {
        const uint8_t tune = Byte(board, kTune);
        return tune == kBossTune || tune == kFinalBossTune;
    }

    // --- Out of harm: the ships' tests let things through, as with a ship just come in ---
    bool g_safe = false;
    void OutOfHarm(Board &, bool on) {
        g_safe = on;
    }

    // --- The hit boxes: each harmful thing as the tests are given it in a frame, and the ships' ---
    struct Seen {
        int16_t x, y, w, h;
        HitBox::Kind kind;
    };
    std::vector<Seen> g_seen;
    uint64_t g_seenFrame = ~0ull;
    template <HitBox::Kind kKind> void SeeThing(V60 &cpu, void *context) {
        const Board &board = *static_cast<const Board *>(context);
        if (board.frame != g_seenFrame) {
            g_seen.clear();
            g_seenFrame = board.frame;
        }
        const uint32_t ap = cpu.Reg(30);
        if (static_cast<uint16_t>(Signed(board, ap + 0x0C)) != kHarmful || g_seen.size() >= 512) {
            return;
        }
        const int16_t w = Signed(board, ap + 0x0E), h = Signed(board, ap + 0x10);
        // (the objects' test is given the enemies' bullets and their aircraft: a bullet's box is 8 across, an
        // aircraft's 24 and more)
        const HitBox::Kind kind = kKind == HitBox::Bullet && (w > kBulletMost || h > kBulletMost) ? HitBox::Body : kKind;
        g_seen.push_back({Signed(board, ap + 0x08), Signed(board, ap + 0x0A), w, h, kind});
    }

    // --- Touch movement 1:1 (Game::moveShip, Game::shipAt) ---
    // Player 1's ship's place, 16.16 numbers (twineag2.h). In the picture its place is the middle of its box
    // (HitBoxes): along, less kPictureX; across, from the camera's whole pixels, half a pixel on. The stick read as a
    // frame ends is taken in the next frame's step, the camera then following the place the step leaves: so 1:1 puts
    // the ship as that step begins (kShipMoves), where the step, the edges and the camera's move leave it at the place
    // asked for. While the finger holds the ship (1:1 asked where it is to be, and put it nowhere), the ship is kept
    // where it is in the picture as the camera moves
    int32_t Long(const Board &board, uint32_t address) {
        uint32_t value = 0;
        for (uint32_t i = 0; i < 4; i++) {
            value |= static_cast<uint32_t>(Byte(board, address + i)) << (i * 8);
        }
        return static_cast<int32_t>(value);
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
    // (the places an edge keeps: those rounded to it)
    int32_t Least(int edge) {
        return edge * 65536 - 0x8000;
    }
    int32_t Most(int edge) {
        return edge * 65536 + 0x7FFF;
    }
    int32_t CameraMoved(int32_t camera, int32_t across) {
        const int32_t from = std::min(Whole(across), kCameraTurn - 1) * 65536;
        const int32_t goal = std::max(from - kCameraBehind * 65536, kCameraLeast * 65536);
        if (goal == camera) {
            return camera;
        }
        const int32_t step = (goal - camera) >> 4;
        return camera + (step ? step : 1);
    }
    // Player 1's ship steered by the stick: player 1 alone in the game (not the attract show), the ship flown (or
    // spinning)
    bool Steered(const Board &board) {
        const uint8_t state = Byte(board, kPlayer1 + kStateOffset);
        return InGame(board, kPlayer1) && !InGame(board, kPlayer1 + kPlayerSize) &&
               (state == kFlying || state == kSpinning) && Byte(board, kPlayer1 + kStillOffset) == 0;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        if (!Steered(board)) {
            return false;
        }
        x = static_cast<float>(Long(board, kPlayer1 + kAlongOffset) / 65536.0 - kPictureX);
        y = static_cast<float>((Long(board, kPlayer1 + kAcrossOffset) - Signed(board, kCamera) * 65536) / 65536.0 + 0.5);
        return true;
    }
    // The place across (within the edges from `camera`, its whole pixels) the camera's move from `camera` leaves at `y`
    // in the picture, the nearest to `near` of those that are; none: the nearest there
    int32_t AcrossFor(int32_t camera, double y, int32_t near) {
        const int view = Whole(camera);
        const int32_t least = Least(view + kAcrossEdges[0]), most = Most(view + kAcrossEdges[1]);
        int32_t best = std::clamp(near, least, most);
        int64_t bestOff = INT64_MAX, bestFar = INT64_MAX;
        for (int moved = view - 6; moved <= view + 6; moved++) {
            const int32_t across = std::clamp(Fixed(y - 0.5) + moved * 65536, least, most);
            const int64_t seen = static_cast<int64_t>(across) - Whole(CameraMoved(camera, across)) * int64_t{65536};
            const int64_t off = std::abs(seen - Fixed(y - 0.5));
            const int64_t far = std::abs(static_cast<int64_t>(across) - near);
            if (off < bestOff || (off == bestOff && far < bestFar)) {
                best = across;
                bestOff = off;
                bestFar = far;
            }
        }
        return best;
    }
    // 1:1 asks each frame where the ship is to be after the next (put false), then, unless it is there, puts it a step
    // short of there, the stick pushed toward it (put true): the way pushed is the way from the one to the other. As
    // the next step begins (PutShip) the ship is put where that step leaves it at the place asked for first. Asked
    // for: within the edges (across, from the camera as it is: the step's are; along, as a shot's shake leaves them
    // in the next frame). A shot's push back (kRecoil) is not taken while the finger has the ship: it would have it off
    // the finger, the finger tied to it again where it went (a pixel back each time, held still). A spinning ship
    // (kSpinning) is put where it is to be as the camera's routine begins (PutSpinning): its own move and drift not
    // taken, nor a shot's shake
    struct Pending {
        bool put = false, hold = false;
        double to[2] = {};
        int along = 0, across = 0;
        uint64_t asked = 0;         // (the frame it was asked in ...
        int32_t fromAlong = 0, fromAcross = 0; // ... and the ship's place then)
    };
    Pending g_pending;
    // What 1:1 asked, for the step that begins now. The controls are read as a frame ends and the step is the next
    // frame's, and frames are run in between that are then taken back (run-ahead's, the input lag readout's looks at an
    // older one): so it is not used up, but holds for the first step from where the ship was as it was asked, a few
    // frames on at most (the game's own late ones). Not that frame come again after rewind, a save state or Reset
    constexpr uint64_t kAskedFor = 8;
    Pending Asked(const Board &board) {
        const bool now = board.frame >= g_pending.asked && board.frame <= g_pending.asked + kAskedFor &&
                         Long(board, kPlayer1 + kAlongOffset) == g_pending.fromAlong &&
                         Long(board, kPlayer1 + kAcrossOffset) == g_pending.fromAcross;
        return now ? g_pending : Pending{};
    }
    double g_to[2];
    bool g_asked = false;
    uint64_t g_heldIn = ~0ull; // (the frame in which 1:1 had the ship: put, or held where it was)
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        if (!Steered(board)) {
            g_pending = {};
            g_asked = false;
            return false;
        }
        const int32_t camera = Long(board, kCameraPlace);
        const int32_t fromAlong = Long(board, kPlayer1 + kAlongOffset), fromAcross = Long(board, kPlayer1 + kAcrossOffset);
        if (!put) {
            const int32_t across = AcrossFor(camera, y, Long(board, kPlayer1 + kAcrossOffset));
            double along = std::clamp(static_cast<double>(x) + kPictureX, Least(kAlongEdges[0]) / 65536.0,
                                      Most(kAlongEdges[1]) / 65536.0);
            const uint8_t shake = Byte(board, kPlayer1 + kShakeOffset);
            const double shaken = Least(kAlongEdges[0] + kShake) / 65536.0;
            if (Byte(board, kPlayer1 + kStateOffset) == kFlying && shake != 0 && shake % 2 == 0 && along < shaken) {
                // (the edge, or the least place past the shake)
                along = along - kAlongEdges[0] < shaken - along ? kAlongEdges[0] : shaken;
            }
            g_to[0] = along - kPictureX;
            g_to[1] = (across - Whole(CameraMoved(camera, across)) * 65536) / 65536.0 + 0.5;
            x = static_cast<float>(g_to[0]);
            y = static_cast<float>(g_to[1]);
            g_asked = true;
            g_pending = {false, true, {g_to[0], g_to[1]}, 0, 0, board.frame, fromAlong, fromAcross};
            return true;
        }
        const double to[2] = {g_asked ? g_to[0] : x, g_asked ? g_to[1] : y};
        g_asked = false;
        const auto way = [](double d) { return d > 1 / 16.0 ? 1 : d < -1 / 16.0 ? -1 : 0; };
        g_pending = {true, false, {to[0], to[1]}, way(to[0] - x), way(to[1] - y), board.frame, fromAlong, fromAcross};
        return true;
    }
    // As the ship's step begins: the ship put a step short of where 1:1 asked for it, or, held, where the camera's move
    // keeps it in the picture
    void PutShip(Board &board) {
        const Pending pending = Asked(board);
        g_heldIn = ~0ull;
        if (!Steered(board) || Byte(board, kPlayer1 + kStateOffset) != kFlying || !(pending.put || pending.hold)) {
            return;
        }
        g_heldIn = board.frame;
        const int32_t camera = Long(board, kCameraPlace), now = Long(board, kPlayer1 + kAcrossOffset);
        if (pending.hold) {
            PutLong(board, kPlayer1 + kAcrossOffset, AcrossFor(camera, (now - Whole(camera) * 65536) / 65536.0 + 0.5, now));
            return;
        }
        const int32_t speed = Long(board, kPlayer1 + kSpeedOffset);
        const int32_t step = pending.along && pending.across ? static_cast<int32_t>((int64_t{speed} * 181) >> 8) : speed;
        const int32_t along = std::clamp(Fixed(pending.to[0] + kPictureX), Least(kAlongEdges[0]), Most(kAlongEdges[1]));
        const int32_t across = AcrossFor(camera, pending.to[1], now);
        PutLong(board, kPlayer1 + kAlongOffset, along - pending.along * step);
        PutLong(board, kPlayer1 + kAcrossOffset, across - pending.across * step);
    }
    // A spinning ship, as the camera's routine begins: put where 1:1 asked for it (or, held, kept there)
    void PutSpinning(Board &board) {
        if (!Steered(board) || Byte(board, kPlayer1 + kStateOffset) != kSpinning) {
            return;
        }
        // (its own move has been made by now: asked in this frame or the one before, wherever it is)
        const Pending pending = board.frame >= g_pending.asked && board.frame <= g_pending.asked + 1 ? g_pending : Pending{};
        if (!(pending.put || pending.hold)) {
            return;
        }
        const int32_t along = std::clamp(Fixed(pending.to[0] + kPictureX), Least(kAlongEdges[0]), Most(kAlongEdges[1]));
        const int32_t across = AcrossFor(Long(board, kCameraPlace), pending.to[1], Long(board, kPlayer1 + kAcrossOffset));
        PutLong(board, kPlayer1 + kAlongOffset, along);
        PutLong(board, kPlayer1 + kAcrossOffset, across);
    }

    void InstallHooks(Board &board) {
        board.cpu.SetHook(kShipMoves, [](V60 &cpu, void *on) {
            if (cpu.Reg(8) == kPlayer1) {
                PutShip(*static_cast<Board *>(on));
            }
        }, &board);
        board.cpu.SetHook(kCameraFollows, [](V60 &, void *on) {
            PutSpinning(*static_cast<Board *>(on));
        }, &board);
        board.cpu.SetHook(kRecoil, [](V60 &cpu, void *on) {
            Board &board = *static_cast<Board *>(on);
            if (cpu.Reg(8) == kPlayer1 && g_heldIn == board.frame) {
                // (the pixel it takes off)
                PutLong(board, kPlayer1 + kAlongOffset, Long(board, kPlayer1 + kAlongOffset) + 65536);
            }
        }, &board);
        for (const auto &safe : kSafe) {
            board.cpu.SetHook(safe[0], [](V60 &cpu, void *next) {
                if (g_safe) {
                    cpu.SetPc(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(next)));
                }
            }, reinterpret_cast<void *>(static_cast<uintptr_t>(safe[1])));
        }
        g_seen.clear();
        g_seenFrame = ~0ull;
        board.cpu.SetHook(kObjectTest, SeeThing<HitBox::Bullet>, &board);
        board.cpu.SetHook(kBodyTest, SeeThing<HitBox::Body>, &board);
    }

    // (the board's picture's, before it is stood up (336 x 240): twineag2.h's kPictureX and kCamera)
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        const int camera = Signed(board, kCamera);
        // (a rectangle of the game's: X from low to high, Y from low to high, the high ends not in it)
        auto box = [&](int x0, int y0, int x1, int y1, HitBox::Kind kind) {
            out.push_back({static_cast<float>(x0 - kPictureX), static_cast<float>(y0 - camera), static_cast<float>(x1 - kPictureX),
                           static_cast<float>(y1 - camera), kind});
        };
        for (uint32_t p = 0; p < 2; p++) {
            const uint32_t record = kPlayer1 + p * kPlayerSize;
            if (InGame(board, record) && Byte(board, record + kStateOffset) == kFlying) {
                const int x = Signed(board, record + kX), y = Signed(board, record + kY);
                box(x - kShipHalf, y - kShipHalf, x + kShipHalf, y + kShipHalf + 1, HitBox::Ship);
            }
        }
        if (g_seenFrame + 1 >= board.frame && g_seenFrame <= board.frame) {
            for (const Seen &s : g_seen) {
                box(s.x - s.w / 2, s.y - s.h / 2, s.x + s.w / 2, s.y + s.h / 2 + 1, s.kind);
            }
        }
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        for (int stage = 1; stage <= 3; stage++) {
            f.stages.push_back("Stage " + std::to_string(stage));
        }
        f.scriptStage = kStageMap;
        f.toStage = ToStage;
        f.shipFlown = Flown;
        f.bossOn = BossOn;
        f.ships = kPlayer1 + kShipsOffset;
        f.shipsKept = 1; // (the count is of the ships besides the one flown)
        f.bombs = kPlayer1 + kBombsOffset;
        f.bombsHeld = 3;
        f.safeSwitch = OutOfHarm;
        f.hitBoxes = HitBoxes;
        // (free play is the board's switch: shmup's own, by the credits, is not used)
        Game g = shmup::MakeGame(0, f);
        // (the score by stage: a game, its continue too; not the attract show's demonstrations, which score. The loop, which
        // a game over leaves as it was, is asked too: the memory test at power on fills the other byte)
        static constexpr auto playing = [](const Board &board) {
            const uint8_t loop = Byte(board, kPlayer1 + kLoopOffset);
            return Byte(board, kPlayer1 + kInGameOffset) != 0 && loop >= 1 && loop <= 2;
        };
        g.score = [](const Board &board) -> long long {
            const uint32_t score = static_cast<uint32_t>(Byte(board, kScore1)) | static_cast<uint32_t>(Byte(board, kScore1 + 1)) << 8 |
                                   static_cast<uint32_t>(Byte(board, kScore1 + 2)) << 16 | static_cast<uint32_t>(Byte(board, kScore1 + 3)) << 24;
            return playing(board) ? static_cast<long long>(score) : -1;
        };
        g.stage = [](const Board &board) {
            const int stage = Byte(board, kStage), loop = Byte(board, kPlayer1 + kLoopOffset);
            return playing(board) && stage < 3 ? (loop - 1) * 3 + stage : -1;
        };
        // (the bombs' bonus is paid after the game has moved on to the next stage)
        g.stagePaying = [](const Board &board) { return playing(board) && Byte(board, kStageShown) != Byte(board, kStage) + 1; };
        g.stageNames = f.stages;
        for (int stage = 1; stage <= 3; stage++) {
            g.stageNames.push_back("Loop 2, stage " + std::to_string(stage));
        }
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) { ar.Pod(g_pending); ar.Pod(g_heldIn); };
        g.shipAt = ShipAt;
        static void (*const before)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            board.dipsOn[kFreePlayDips] = !values.empty() && values[0] != 0 ? kFreePlayBit : 0;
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

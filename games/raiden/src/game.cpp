// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Raiden: the game's own features (free play and the training features, from its facts: runtime/shmup.h)
#include "../../../runtime/shmup.h"
#include "raiden.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace spelunk {

namespace {
    using namespace raiden;

    uint16_t Word(const Board &board, uint32_t address) {
        return static_cast<uint16_t>(board.ram[address] | board.ram[address + 1] << 8);
    }

    // --- In play: a player in the game with the ship there and the controls the player's ---
    bool Flown(const Board &board) {
        if (Word(board, kDemo) != 0 || Word(board, kPhase) == 0 || Word(board, kControlsHeld) != 0) {
            return false;
        }
        for (uint32_t p = 0; p < 2; p++) {
            if (Word(board, kPlayer1 + p * kPlayerSize) != 0 && board.ram[kShip1 + p * kObjectSize] != 0) {
                return true;
            }
        }
        return false;
    }

    // --- A game begun at a later stage: the part of the game it begins with put there as the new game's was ---
    bool ToStage(Board &board, int stage) {
        if (stage < 0 || stage >= kStages) {
            return false;
        }
        board.ram[kPart] = kStageParts[stage];
        board.ram[kPart + 1] = 0;
        board.cpu.SetReg(V30::AW, kStageParts[stage]);
        return true;
    }

    // --- The boss: its tune playing (every stage's is the same one), the ship there (a tune left from the game before is
    // still the Z80's last as a new game begins) ---
    bool BossOn(const Board &board) {
        return Flown(board) && board.sound.Ram()[kTune - 0x2000] == kBossTune;
    }

    // --- Out of harm: the sub CPU's two tests of a ship (with what flies, and with the bullets) passed over ---
    bool g_safe = false;
    void OutOfHarm(Board &, bool on) {
        g_safe = on;
    }
    void InstallHooks(Board &board) {
        for (uint32_t test : {kShipBodiesTest, kShipBulletsTest}) {
            board.sub.SetHook(test, [](V30 &cpu, void *) {
                if (g_safe) {
                    cpu.GoTo(kNothingHit);
                }
            }, nullptr);
        }
    }

    // --- Touch movement 1:1 (Game::moveShip, Game::shipAt) ---
    // Where the finger has player 1's ship is kept as the game reads its controls, as seen (its place less the view's), and
    // the ship put there as the game has taken the stick's step (kStepTaken): the view has moved by then, and the game's
    // edges come next. Frames are run in between that are then taken back (run-ahead's, the input lag readout's looks): what
    // was asked is not used up by a step, and the last step's frame can be ahead of the board's. It holds for a ship about
    // where it was as it was asked, or where it was put: not another as that frame comes again after rewind or Reset
    constexpr uint64_t kNever = ~uint64_t(0), kLateMost = 8; // (the game's own frame can take a few of the board's)
    constexpr int kAbout = 8;
    uint64_t g_steeredIn = kNever, g_askedIn = kNever; // (the board's frames of the last step, and of the last asking)
    double g_to[2];                                    // (where: up the picture and across it, as seen)
    int g_from[2], g_put[2];                           // (the ship's places as it was asked, and as it was last put)
    // A place up the picture or across it, its fraction (sixteenths) with it, less the view's: as the game reads the ship's
    // controls the view has made its move of the frame, and the ship not yet its own, so that move is taken off
    double Seen(const Board &board, uint32_t place, uint32_t fraction, uint32_t view, uint32_t viewMoved) {
        const int moved = board.cpu.Pc() == kControlsRead ? Word(board, viewMoved) : 0;
        return static_cast<int16_t>(Word(board, kShip1 + place) - Word(board, view) + moved) +
               static_cast<int16_t>(Word(board, kShip1 + fraction)) / 16.0;
    }
    void PutWord(Board &board, uint32_t address, int value) {
        board.ram[address] = static_cast<uint8_t>(value);
        board.ram[address + 1] = static_cast<uint8_t>(value >> 8);
    }
    bool Steered(const Board &board) {
        return Word(board, kDemo) == 0 && Word(board, kPhase) != 0 && Word(board, kControlsHeld) == 0 && Word(board, kPlayer1) != 0 &&
               board.ram[kShip1] != 0 && g_steeredIn != kNever && board.frame + kLateMost >= g_steeredIn &&
               board.frame <= g_steeredIn + kLateMost;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        if (!Steered(board)) {
            return false;
        }
        x = static_cast<float>(Seen(board, kUpOffset, kUpFraction, kCameraAlong, kMovedAlong) - kBoxBelow);
        y = static_cast<float>(Seen(board, kAcrossOffset, kAcrossFraction, kCameraAcross, kMovedAcross) - kFirstLine);
        return true;
    }
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        if (!Steered(board)) {
            g_askedIn = kNever;
            return false;
        }
        if (put) {
            // (where kStepTaken will put it, whatever the step: to the sixteenth the game keeps)
            x = static_cast<float>(std::lround(g_to[0] * 16) / 16.0 - kBoxBelow);
            y = static_cast<float>(std::lround(g_to[1] * 16) / 16.0 - kFirstLine);
            return true;
        }
        g_to[0] = std::clamp(static_cast<double>(x) + kBoxBelow, double(kUpEdges[0]), double(kUpEdges[1]));
        g_to[1] = std::clamp(static_cast<double>(y) + kFirstLine, double(kAcrossEdges[0]), double(kAcrossEdges[1]));
        x = static_cast<float>(g_to[0] - kBoxBelow);
        y = static_cast<float>(g_to[1] - kFirstLine);
        g_from[0] = Word(board, kShip1 + kUpOffset);
        g_from[1] = Word(board, kShip1 + kAcrossOffset);
        g_askedIn = board.frame;
        return true;
    }
    void StepTaken(V30 &cpu, void *context) {
        Board &board = *static_cast<Board *>(context);
        if (cpu.Reg(V30::BP) != kShip1) {
            return;
        }
        g_steeredIn = board.frame;
        const int now[2] = {Word(board, kShip1 + kUpOffset), Word(board, kShip1 + kAcrossOffset)};
        const auto about = [&now](const int at[2]) {
            return std::abs(static_cast<int16_t>(now[0] - at[0])) <= kAbout && std::abs(static_cast<int16_t>(now[1] - at[1])) <= kAbout;
        };
        if (g_askedIn == kNever || board.frame < g_askedIn || board.frame > g_askedIn + kLateMost || !(about(g_from) || about(g_put))) {
            return;
        }
        const long up = std::lround(g_to[0] * 16), across = std::lround(g_to[1] * 16);
        PutWord(board, kShip1 + kUpOffset, Word(board, kCameraAlong) + static_cast<int>(up >> 4));
        PutWord(board, kShip1 + kUpFraction, static_cast<int>(up & 15));
        PutWord(board, kShip1 + kAcrossOffset, Word(board, kCameraAcross) + static_cast<int>(across >> 4));
        PutWord(board, kShip1 + kAcrossFraction, static_cast<int>(across & 15));
        g_put[0] = Word(board, kShip1 + kUpOffset);
        g_put[1] = Word(board, kShip1 + kAcrossOffset);
    }

    // --- The hit boxes: the lists the sub CPU tests, as they stay in its RAM until the next frame's ---
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        if (Word(board, kPhase) == 0) {
            return; // (nothing is tested: the lists are the last ones)
        }
        const int across = static_cast<int16_t>(Word(board, kCameraAcross)) + kFirstLine, along = static_cast<int16_t>(Word(board, kCameraAlong));
        for (const BoxList &list : kBoxLists) {
            const uint32_t count = std::min<uint32_t>(Word(board, SeibuV30::kSub + list.count), list.most);
            for (uint32_t i = 0; i < count; i++) {
                const uint32_t box = SeibuV30::kSub + list.boxes + i * kBoxSize;
                // (the game's places are across the screen, then up it from its foot: the board's picture is on its side)
                const int y = static_cast<int16_t>(Word(board, box)) - across, x = static_cast<int16_t>(Word(board, box + 2)) - along;
                const int width = static_cast<int16_t>(Word(board, box + 0xE)), height = static_cast<int16_t>(Word(board, box + 0x10));
                if (width > 0 && height > 0) {
                    out.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + width),
                                   static_cast<float>(y + height), list.kind});
                }
            }
        }
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        for (int stage = 1; stage <= kStages; stage++) {
            f.stages.push_back("Stage " + std::to_string(stage));
        }
        f.scriptStage = kNewGameBegins;
        f.toStage = ToStage;
        f.shipFlown = Flown;
        f.bossOn = BossOn;
        f.ships = kPlayer1 + kShipsOffset;
        f.shipsKept = 2; // (the count has the ship flown in it: the game ends as it goes to 0)
        f.bombs = kPlayer1 + kBombsOffset;
        f.bombsHeld = 3;
        f.safeSwitch = OutOfHarm;
        f.hitBoxes = HitBoxes;
        Game g = shmup::MakeGame(0, f);
        // (the score by stage: player 1 in a real game)
        static constexpr auto playing = [](const Board &board) { return Word(board, kDemo) == 0 && Word(board, kPlayer1) != 0; };
        g.score = [](const Board &board) -> long long {
            const uint32_t score = Word(board, kPlayer1 + kScoreOffset) | static_cast<uint32_t>(Word(board, kPlayer1 + kScoreOffset + 2)) << 16;
            return playing(board) ? static_cast<long long>(score) : -1;
        };
        g.stage = [](const Board &board) {
            const int part = Word(board, kPart), loop = Word(board, kLoop);
            return playing(board) && part < kParts && loop < kLoops ? loop * kStages + kPartStages[part] : -1;
        };
        g.stageNames = f.stages;
        for (int stage = 1; stage <= kStages; stage++) {
            g.stageNames.push_back("Loop 2, stage " + std::to_string(stage));
        }
        // (free play: the board's own, its switches read as set so as the game reads them)
        static void (*const before)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            board.dipsOn[0] = !values.empty() && values[0] != 0 ? kFreePlayBits : 0;
            before(board, values);
        };
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            InstallHooks(board);
            board.cpu.SetHook(kStepTaken, StepTaken, &board);
        };
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) {
            ar.Pod(g_steeredIn);
            ar.Pod(g_askedIn);
            ar.Pod(g_to);
            ar.Pod(g_from);
            ar.Pod(g_put);
        };
        g.shipAt = ShipAt;
        return g;
    }();
    return game;
}

} // namespace spelunk

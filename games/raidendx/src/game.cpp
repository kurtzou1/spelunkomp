// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Raiden DX: the game's own features (free play and the training features, from its facts: runtime/shmup.h)
#include "../../../runtime/shmup.h"
#include "raidendx.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace spelunk {

namespace {
    using namespace raidendx;

    uint16_t Word(const Board &board, uint32_t address) {
        return static_cast<uint16_t>(board.ram[address] | board.ram[address + 1] << 8);
    }

    // --- In play: a player in the game with the ship there and the controls the player's ---
    bool Flown(const Board &board) {
        if (Word(board, kAttract) != 0 || Word(board, kPhase) != kPhasePlayed || Word(board, kControlsHeld) != 0) {
            return false;
        }
        for (uint32_t p = 0; p < 2; p++) {
            const uint32_t player = kPlayer1 + p * kPlayerSize;
            const uint32_t ship = Word(board, player + kShipOffset);
            if (Word(board, player) != 0 && ship != 0 && Word(board, ship + kObjectLeft) != 0) {
                return true;
            }
        }
        return false;
    }

    // --- A game begun at a later stage: its mission (in place of the one picked) and part put there as the new game's were ---
    bool ToStage(Board &board, int stage) {
        if (stage < 0 || stage >= kStages) {
            return false;
        }
        board.ram[kMission] = kStarts[stage].mission;
        board.ram[kMission + 1] = 0;
        board.ram[kPart] = kStarts[stage].part;
        board.ram[kPart + 1] = 0;
        return true;
    }

    // --- The boss: its tune playing (the extra stage's is its own), the ship there (a tune left from the game before is
    // still the Z80's last as a new game begins) ---
    bool BossOn(const Board &board) {
        const uint8_t tune = board.sound.Ram()[kTune - 0x2000];
        return Flown(board) && (tune == kBossTune || tune == kExtraBossTune);
    }

    // --- Out of harm: the test of a ship passed on to the game's own for one that nothing can hurt ---
    bool g_safe = false;
    void OutOfHarm(Board &, bool on) {
        g_safe = on;
    }
    void InstallHooks(Board &board) {
        board.cpu.SetHook(kShipTest, [](V30 &cpu, void *) {
            if (g_safe) {
                cpu.GoTo(kShipItemsTest);
            }
        }, nullptr);
    }

    // --- The touch controls' shot Start too where the mission is picked, which nothing else does (Game::touchButtons) ---
    uint32_t TouchButtons(const Board &board, uint32_t bits) {
        const bool picking = Word(board, kAttract) == 0 && Word(board, kPhase) == kPhaseShown && Word(board, kPlayer1) == 0 &&
                             Word(board, kPlayer1 + kPlayerSize) == 0;
        return picking && (bits & kInButton1) ? bits | Game::kTouchStart : bits;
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
    uint32_t Ship1(const Board &board) {
        return Word(board, kPlayer1 + kShipOffset);
    }
    // A place of the ship's (16.16), less the view's
    double Seen(const Board &board, uint32_t place, uint32_t view) {
        const uint32_t at = Ship1(board) + place;
        return static_cast<int16_t>(Word(board, at) - Word(board, view)) + Word(board, at - 2) / 65536.0;
    }
    void PutWord(Board &board, uint32_t address, int value) {
        board.ram[address] = static_cast<uint8_t>(value);
        board.ram[address + 1] = static_cast<uint8_t>(value >> 8);
    }
    bool Steered(const Board &board) {
        return Word(board, kAttract) == 0 && Word(board, kPhase) == kPhasePlayed && Word(board, kControlsHeld) == 0 &&
               Word(board, kPlayer1) != 0 && Ship1(board) != 0 && Word(board, Ship1(board) + kObjectLeft) != 0 && g_steeredIn != kNever &&
               board.frame + kLateMost >= g_steeredIn && board.frame <= g_steeredIn + kLateMost;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        if (!Steered(board)) {
            return false;
        }
        x = static_cast<float>(Seen(board, kObjectAcross, kViewUp) - kBoxBelow);
        y = static_cast<float>(Seen(board, kObjectDown, kViewAcross));
        return true;
    }
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        if (!Steered(board)) {
            g_askedIn = kNever;
            return false;
        }
        if (!put) {
            g_to[0] = std::clamp(static_cast<double>(x) + kBoxBelow, double(kUpEdges[0]), double(kUpEdges[1]));
            g_to[1] = std::clamp(static_cast<double>(y), double(kAcrossEdges[0]), double(kAcrossEdges[1]));
            g_from[0] = Word(board, Ship1(board) + kObjectAcross);
            g_from[1] = Word(board, Ship1(board) + kObjectDown);
            g_askedIn = board.frame;
        }
        // (put: where kStepTaken will have it, whatever the step)
        x = static_cast<float>(g_to[0] - kBoxBelow);
        y = static_cast<float>(g_to[1]);
        return true;
    }
    void StepTaken(V30 &cpu, void *context) {
        Board &board = *static_cast<Board *>(context);
        const uint32_t ship = cpu.Reg(V30::BP);
        if (ship != Ship1(board)) {
            return;
        }
        g_steeredIn = board.frame;
        const int now[2] = {Word(board, ship + kObjectAcross), Word(board, ship + kObjectDown)};
        const auto about = [&now](const int at[2]) {
            return std::abs(static_cast<int16_t>(now[0] - at[0])) <= kAbout && std::abs(static_cast<int16_t>(now[1] - at[1])) <= kAbout;
        };
        if (g_askedIn == kNever || board.frame < g_askedIn || board.frame > g_askedIn + kLateMost || !(about(g_from) || about(g_put))) {
            return;
        }
        const auto place = [&board, ship](uint32_t offset, uint32_t view, double to) {
            const long whole = std::lround(to * 65536);
            PutWord(board, ship + offset, Word(board, view) + static_cast<int>(whole >> 16));
            PutWord(board, ship + offset - 2, static_cast<int>(whole & 0xFFFF));
        };
        place(kObjectAcross, kViewUp, g_to[0]);
        place(kObjectDown, kViewAcross, g_to[1]);
        g_put[0] = Word(board, ship + kObjectAcross);
        g_put[1] = Word(board, ship + kObjectDown);
    }

    // --- The hit boxes: the objects of the lists the game tests, as they stay in its RAM until the next frame's ---
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        if (Word(board, kPhase) != kPhasePlayed) {
            return; // (nothing is tested: the lists are the last ones)
        }
        const int across = Word(board, kCornerAcross), down = Word(board, kCornerDown);
        for (const ObjectList &list : kLists) {
            const uint32_t count = std::min<uint32_t>(Word(board, list.count), list.most);
            for (uint32_t i = 0; i < count; i++) {
                const uint32_t object = Word(board, list.objects + i * 2);
                if (Word(board, object + kObjectLeft) == 0) {
                    continue;
                }
                const uint32_t box = kBoxes + Word(board, kBoxes + (Word(board, object + kObjectBox) * 4u & 0xFFFF));
                const int y = static_cast<int16_t>(Word(board, object + kObjectDown) - down) + static_cast<int8_t>(board.ram[box & 0x1FFFF]);
                const int x = static_cast<int16_t>(Word(board, object + kObjectAcross) - across) + static_cast<int8_t>(board.ram[(box + 2) & 0x1FFFF]);
                const int height = board.ram[(box + 1) & 0x1FFFF], width = board.ram[(box + 3) & 0x1FFFF];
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
        for (const Start &start : kStarts) {
            f.stages.push_back(start.name);
        }
        f.scriptStage = kNewGameBegins;
        f.toStage = ToStage;
        f.shipFlown = Flown;
        f.bossOn = BossOn;
        f.bossTrip = kBossTrip;
        f.ships = kPlayer1 + kShipsOffset;
        f.shipsKept = 2; // (the count has the ship flown in it: the game ends as it goes to 0)
        f.bombs = kPlayer1 + kBombsOffset + kBombsAtStart - 1; // (the third there again as it is used: a red one)
        f.bombsHeld = 1;
        f.safeSwitch = OutOfHarm;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground;
        Game g = shmup::MakeGame(0, f);
        // (the score by stage: player 1 in a real game)
        static constexpr auto playing = [](const Board &board) { return Word(board, kAttract) == 0 && Word(board, kPlayer1) != 0; };
        g.score = [](const Board &board) -> long long {
            const uint32_t score = Word(board, kPlayer1 + kScoreOffset) | static_cast<uint32_t>(Word(board, kPlayer1 + kScoreOffset + 2)) << 16;
            return playing(board) ? static_cast<long long>(score) : -1;
        };
        g.stage = [](const Board &board) {
            const int part = Word(board, kPart), loop = Word(board, kLoop);
            if (!playing(board) || loop >= kLoops) {
                return -1;
            }
            int stage = -1; // (the last begun with at or before this part)
            for (int i = 0; i < kStages; i++) {
                stage = kStarts[i].mission == Word(board, kMission) && kStarts[i].part <= part ? i : stage;
            }
            return stage < 0 ? -1 : loop * kStages + stage;
        };
        // (LEVEL CLEAR's bonus is paid on the way to the next stage, which the game has moved on to: the ships fly themselves)
        g.stagePaying = [](const Board &board) { return playing(board) && Word(board, kControlsHeld) != 0; };
        g.stageNames = f.stages;
        for (const Start &start : kStarts) {
            g.stageNames.push_back(std::string("Loop 2, ") + start.name);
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
        g.touchButtons = TouchButtons;
        return g;
    }();
    return game;
}

} // namespace spelunk

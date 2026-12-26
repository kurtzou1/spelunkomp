// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Sorcer Striker: the game's own features (free play and hit boxes: runtime/shmup.h, runtime/raizing_boxes.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/raizing_boxes.h"
#include "../../../runtime/shmup.h"
#include "../../../runtime/toaplan_touch.h"
#include "sstriker.h"

namespace spelunk {

namespace {
    const raizing::Places kPlaces = raizing::Places{sstriker::kSideBoxes, false, sstriker::kSideCount, sstriker::kPlayer1, sstriker::kPlayer2,
                                    sstriker::kObjects, sstriker::kObjectsEnd, sstriker::kBoxTables, sstriker::kShotTestBoxes};
    const Board *g_board = nullptr;

    // Touch movement 1:1 (runtime/toaplan_touch.h)
    bool Steered(const Board &board) {
        using namespace sstriker;
        const uint32_t first = raizing::Word(board, kPlayer1);
        return (first & 0x8000) && !(first & 0x0080) && raizing::Word(board, kPlayer1 + kShipControl) == kShipPlayers &&
               !(board.ram[kDemonstration & 0xFFFF] & 0x80);
    }
    const toaplan_touch::Ship kTouchShip{sstriker::kPlayer1, 0xFFFF, sstriker::kShipAlong, sstriker::kShipAcross,
                                         {sstriker::kShipAlongEdges[0], sstriker::kShipAlongEdges[1]},
                                         {sstriker::kShipAcrossEdges[0], sstriker::kShipAcrossEdges[1]}, Steered, nullptr,
                                         sstriker::kPictureAlong, sstriker::kPictureAcross};
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        // (a credit put in its memory leaves it at "insert coin": a coin as the board sees one wakes it)
        f.coinAtStart = true;
        f.hitBoxes = [](const Board &board, std::vector<HitBox> &out) { raizing::HitBoxes(board, kPlaces, out); };
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(sstriker::kCredits, f);
        // (the score by stage: player 1 in the game (the attract show's demonstrations set other bits) and the BCD score)
        static constexpr auto playing = [](const Board &board) { return (board.ram[sstriker::kPlayer1State & 0xFFFF] & 0x84) == 0x04; };
        g.score = [](const Board &board) -> long long { return playing(board) ? FromBcd(raizing::Long(board, sstriker::kScore1)) : -1; };
        g.stage = [](const Board &board) {
            const int stage = static_cast<int>(raizing::Word(board, sstriker::kStage));
            return playing(board) && stage < sstriker::kStages ? (raizing::Word(board, sstriker::kLoop) ? sstriker::kStages : 0) + stage : -1;
        };
        for (int i = 0; i < 2 * sstriker::kStages; i++) {
            g.stageNames.push_back((i < sstriker::kStages ? "Stage " : "Loop 2, stage ") + std::to_string(i % sstriker::kStages + 1));
        }
        // (the shared hooks, then the game's own: which boxes each enemy's shot test used)
        static void (*const shared)(Board &) = g.start;
        g.start = [](Board &board) {
            shared(board);
            g_board = &board;
            raizing::g_testedFrame = ~0ull;
            AddHook(shmup::HookAt(sstriker::kShotTest), "sstriker: an enemy's shot test", [](M68K &cpu) {
                raizing::Tested(*g_board, cpu, kPlaces);
                return false; // (the routine itself runs)
            });
        };
        g.moveShip = [](Board &board, float &x, float &y, bool put) { return toaplan_touch::MoveShip(board, kTouchShip, x, y, put); };
        g.shipAt = [](const Board &board, float &x, float &y) { return toaplan_touch::ShipAt(board, kTouchShip, x, y); };
        return g;
    }();
    return game;
}

} // namespace spelunk

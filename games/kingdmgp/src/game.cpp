// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Kingdom Grandprix: the game's own features (free play and hit boxes: runtime/shmup.h, runtime/raizing_boxes.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/raizing_boxes.h"
#include "../../../runtime/shmup.h"
#include "../../../runtime/toaplan_touch.h"
#include "kingdmgp.h"

namespace spelunk {

namespace {
    const raizing::Places kPlaces = raizing::Places{kingdmgp::kSideList, true, kingdmgp::kSideCount, kingdmgp::kPlayer1, kingdmgp::kPlayer2,
                                    kingdmgp::kObjects, kingdmgp::kObjectsEnd, kingdmgp::kBoxTables, kingdmgp::kShotTestBoxes};
    const Board *g_board = nullptr;
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        // (a credit put in its memory leaves it at "insert coin": a coin as the board sees one wakes it)
        f.coinAtStart = true;
        f.hitBoxes = [](const Board &board, std::vector<HitBox> &out) { raizing::HitBoxes(board, kPlaces, out); };
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(kingdmgp::kCredits, f);
        // (the score by stage: player 1 in the game (the attract show's demonstrations set other bits) and the BCD score)
        static constexpr auto playing = [](const Board &board) { return (board.ram[kingdmgp::kPlayer1State & 0xFFFF] & 0x84) == 0x04; };
        g.score = [](const Board &board) -> long long { return playing(board) ? FromBcd(raizing::Long(board, kingdmgp::kScore1)) : -1; };
        g.stage = [](const Board &board) {
            const int stage = board.ram[kingdmgp::kCourse & 0xFFFF];
            return playing(board) && stage < kingdmgp::kStages ? stage : -1;
        };
        // (the ship from its record: the touch controls look for it as the game reads its inputs, when the list the boxes
        // come from has just been swapped for an empty one)
        g.shipAt = [](const Board &board, float &x, float &y) {
            static const toaplan_touch::Ship ship{kingdmgp::kPlayer1, 0xFFFF, kingdmgp::kShipAlong, kingdmgp::kShipAcross, {}, {},
                                                  [](const Board &b) { return playing(b) && (raizing::Word(b, kingdmgp::kPlayer1) & 0x8000); },
                                                  nullptr, kingdmgp::kPictureAlong, kingdmgp::kPictureAcross};
            return toaplan_touch::ShipAt(board, ship, x, y);
        };
        for (int i = 0; i < kingdmgp::kStages; i++) {
            g.stageNames.push_back("Course " + std::to_string(i + 1));
        }
        // (the shared hooks, then the game's own: which boxes each enemy's shot test used)
        static void (*const shared)(Board &) = g.start;
        g.start = [](Board &board) {
            shared(board);
            g_board = &board;
            raizing::g_testedFrame = ~0ull;
            AddHook(shmup::HookAt(kingdmgp::kShotTest), "kingdmgp: an enemy's shot test", [](M68K &cpu) {
                raizing::Tested(*g_board, cpu, kPlaces);
                return false; // (the routine itself runs)
            });
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Japhei, Tommy McLeroy. Part of spelunkomp.
// Pink Sweets, Japhei Label: an arrangement of the game by Japhei, who made it for their own port (what it changes, the
// places in the program and the numbers are theirs); here as hooks of this toolkit's.
//
//   - The rank is held at the easiest the board's own settings go to, and never rises: fewer and slower bullets.
//   - Every hit on an enemy does twice the damage.
//   - An extend comes each 600 of the Zan counter, not 2,500, and an item carrier always leaves its item (4 in 6).
//   - Bombs, as Ibara has them, on Button 4 (which the game does not use): the items taken give pieces, 40 to a bomb. A
//     bomb is the game's own Rose Cracker at full power, whatever the gauge has, the ship out of harm for 3 seconds.
//   - The bombs held and the pieces are drawn over the game's status bar, and the title has its label.
//
// The bombs are kept in a piece of the board's memory the game never uses (kJaphei), so rewind, save states, run-ahead
// and online play have them with the rest of the board. The game's shows of play (the attract show's, the choice of
// ship's) have none. Off, no hook does anything and nothing is written.
#include "japhei.h"
#include "pinkswts.h"

#include <algorithm>

namespace spelunk::pinkswts {

namespace {
#include "japhei_label.inc"

    constexpr uint32_t kDamageTimes = 2, kExtendEvery = 600;
    constexpr int kPiecesABomb = 40, kPiecesAtStart = 20, kBombsAtStart = 3, kMostBombs = 4, kOutOfHarm = 180;
    constexpr int kFlash = 70, kCounterStays = 300;

    // A player's bombs, in the board's memory from kJaphei + 16 + 16 * player: a byte each, the last two words
    enum : uint32_t { kBombs = 0, kPieces = 1, kHas = 2, kHeld = 3, kFlashLeft = 4, kIdle = 6, kSafe = 8 };
    // ... and before them, while the game's Rose Cracker is called for a bomb: the ship's update's own R4 and PR, and
    // whether it is
    constexpr uint32_t kSavedR4 = kJaphei, kSavedPr = kJaphei + 4, kCalling = kJaphei + 8;

    bool g_on = false;
    Board *g_board = nullptr;

    uint32_t Get(const Board &board, uint32_t address, int bytes) {
        uint32_t value = 0;
        for (int i = 0; i < bytes; i++) {
            value = value << 8 | board.ram[(address + i) & (SH3::kRamSize - 1)];
        }
        return value;
    }
    void Put(Board &board, uint32_t address, uint32_t value, int bytes) {
        board.cpu.NoteRamWrite(address); // (run-ahead's keeps: the pages written)
        board.cpu.NoteRamWrite(address + bytes - 1);
        for (int i = 0; i < bytes; i++) {
            board.ram[(address + i) & (SH3::kRamSize - 1)] = static_cast<uint8_t>(value >> (8 * (bytes - 1 - i)));
        }
    }
    uint32_t Of(int player) {
        return kJaphei + 16 + 16 * static_cast<uint32_t>(player);
    }
    bool Flown(const Board &board, int player) {
        return (Get(board, kShipRecord + player * kRecordSize, 4) & (kInPlay | kFalling)) == kInPlay;
    }
    // The game's own show of a ship: the attract show's demonstration, or the one behind the choice of ship
    bool Shown(const Board &board) {
        return Get(board, kAttract, 1) || Get(board, kShow, 1);
    }

    // Whether the changes are to be made now: on, and a player's game
    bool Acts() {
        return g_on && !Shown(*g_board);
    }

    void AddPieces(Board &board, int player, int count) {
        const uint32_t at = Of(player);
        int bombs = static_cast<int>(Get(board, at + kBombs, 1));
        int pieces = static_cast<int>(Get(board, at + kPieces, 1)) + count;
        while (pieces >= kPiecesABomb && bombs < kMostBombs) {
            pieces -= kPiecesABomb;
            bombs++;
        }
        Put(board, at + kBombs, static_cast<uint32_t>(bombs), 1);
        Put(board, at + kPieces, static_cast<uint32_t>(std::min(pieces, kPiecesABomb)), 1);
    }
    void NewStock(Board &board, int player) {
        const uint32_t at = Of(player);
        for (uint32_t i = 0; i < 16; i += 4) {
            Put(board, at + i, 0, 4);
        }
        Put(board, at + kBombs, kBombsAtStart, 1);
        Put(board, at + kHas, 1, 1);
        // (the button held as the ship comes in is no bomb: it is pressed anew)
        Put(board, at + kHeld, 1, 1);
        AddPieces(board, player, kPiecesAtStart);
    }

    // An item taken (the player in R4), by its kind's routine: a medal is a piece, the others 3, an extend none
    template <int Pieces> bool ItemTaken(SH3 &cpu, void *) {
        const int player = static_cast<int>(cpu.R[4] & 1);
        if (Acts() && Get(*g_board, Of(player) + kHas, 1)) {
            AddPieces(*g_board, player, Pieces);
        }
        return false; // (the routine itself runs)
    }

    // The ship's update, a player's each frame (R4): Button 4 pressed releases a Rose Cracker, and the update goes on
    // from its beginning when that returns
    bool ShipUpdate(SH3 &cpu, void *) {
        Board &board = *g_board;
        if (Get(board, kCalling, 1)) {
            cpu.R[4] = Get(board, kSavedR4, 4);
            cpu.PR = Get(board, kSavedPr, 4);
            Put(board, kCalling, 0, 1);
            return false;
        }
        if (!Acts()) {
            return false;
        }
        const int player = static_cast<int>(cpu.R[4] & 1);
        const uint32_t at = Of(player);
        // (the controls as the game last read them)
        const bool held = board.inputs[player] & kInButton4, pressed = held && !Get(board, at + kHeld, 1);
        Put(board, at + kHeld, held, 1);
        const uint32_t bombs = Get(board, at + kBombs, 1), pieces = Get(board, at + kPieces, 1);
        if (!pressed || !Get(board, at + kHas, 1) || !Flown(board, player) || (!bombs && !pieces)) {
            return false;
        }
        // (without a whole bomb, the pieces there are: the flash is the shorter)
        Put(board, at + (bombs ? kBombs : kPieces), bombs ? bombs - 1 : 0, 1);
        Put(board, at + kFlashLeft, bombs ? kFlash : kFlash - kPiecesABomb + pieces, 1);
        Put(board, at + kSafe, kOutOfHarm, 2);
        Put(board, kSavedR4, cpu.R[4], 4);
        Put(board, kSavedPr, cpu.PR, 4);
        Put(board, kCalling, 1, 1);
        cpu.PR = cpu.PC;
        cpu.PC = (cpu.PC & 0xE0000000u) | (kFireRoseCracker & 0x1FFFFFFFu);
        return true;
    }
} // namespace

recomp::FeatureInfo JapheiFeature() {
    return {"japhei_label", spelunk::kModsPage, "Japhei Label",
            "An arrangement by Japhei: bombs on Button 4, earned by taking items, "
            "with a counter over the status bar; the rank held at its easiest; shots twice as strong; an item from "
            "every carrier, and extends four times as often. Off: the game as the board has it.",
            // (kept to the game it is chosen in: the launcher's Japhei Label, this program too, must not turn the
            // plain game's on or off)
            recomp::kFeatureOwn, {}};
}

void JapheiFrame(Board &board, bool on) {
    g_on = on;
    if (!on) {
        return;
    }
    for (int player = 0; player < 2; player++) {
        const uint32_t at = Of(player);
        const bool flown = Flown(board, player);
        if (Shown(board)) {
            if (Get(board, at + kHas, 1)) {
                Put(board, at + kHas, 0, 1);
            }
            continue;
        }
        if (flown && !Get(board, at + kHas, 1)) {
            NewStock(board, player); // (the feature turned on with a game going)
        }
        if (!Get(board, at + kHas, 1)) {
            continue;
        }
        const uint32_t idle = flown ? 0 : std::min<uint32_t>(Get(board, at + kIdle, 2) + 1, 0xFFFF);
        Put(board, at + kIdle, idle, 2);
        if (const uint32_t flash = Get(board, at + kFlashLeft, 1)) {
            Put(board, at + kFlashLeft, flash - 1, 1);
        }
        if (const uint32_t safe = Get(board, at + kSafe, 2)) {
            Put(board, at + kSafe, safe - 1, 2);
        }
        // (the rank the board's difficulty began the game at, brought to the easiest; it counts down as it rises, and
        // what is under this range is no game's)
        if (const uint32_t rank = Get(board, kRank, 4); flown && rank >= 0x00A00000u && rank < kRankEasiest) {
            Put(board, kRank, kRankEasiest, 4);
        }
    }
}

void InstallJaphei(Board &board) {
    g_board = &board;
    SH3 &cpu = board.cpu;
    // The rank raised by R4: by nothing
    cpu.SetNativeCall(kRaiseRank, [](SH3 &c, void *) {
        if (Acts()) {
            c.R[4] = 0;
        }
        return false;
    }, nullptr);
    // An enemy hurt by R7 (a signed word)
    cpu.SetNativeCall(kHurtEnemy, [](SH3 &c, void *) {
        if (Acts()) {
            const int damage = static_cast<int16_t>(c.R[7]) * static_cast<int>(kDamageTimes);
            c.R[7] = static_cast<uint32_t>(std::min(damage, 0x7FFF));
        }
        return false;
    }, nullptr);
    // The item maker, where the Zan counter (still in R2) was not over 2,500: over ours, on as if it had been. (Come to
    // from the test of the rank after it, R2 is the rank's bound, far over)
    cpu.SetNativeCall(kNoExtend, [](SH3 &c, void *) {
        const int32_t zan = static_cast<int32_t>(c.R[2]);
        if (!Acts() || zan <= static_cast<int32_t>(kExtendEvery) || zan > static_cast<int32_t>(kExtendZan)) {
            return false;
        }
        c.PC = (c.PC & 0xE0000000u) | (kExtendDue & 0x1FFFFFFFu);
        return true;
    }, nullptr);
    // A carrier's item: a number from 0 to 5 (R0), an item for 0 to 3
    cpu.SetNativeCall(kCarrierRoll, [](SH3 &c, void *) {
        if (Acts() && c.R[0] > 3) {
            c.R[0] &= 3;
        }
        return false;
    }, nullptr);
    cpu.SetNativeCall(kTakeShot, ItemTaken<3>, nullptr);
    cpu.SetNativeCall(kTakeOption, ItemTaken<3>, nullptr);
    cpu.SetNativeCall(kTakeMedal, ItemTaken<1>, nullptr);
    cpu.SetNativeCall(kTakeRose, ItemTaken<3>, nullptr);
    // A game begun, joined or continued, by the player in R9
    cpu.SetNativeCall(kPlayerBegins, [](SH3 &c, void *) {
        if (Acts()) {
            NewStock(*g_board, static_cast<int>(c.R[9] & 1));
        }
        return false;
    }, nullptr);
    // A ship lost, by the player in R8: pieces, and the bombs back to those of a start
    cpu.SetNativeCall(kShipLost, [](SH3 &c, void *) {
        const int player = static_cast<int>(c.R[8] & 1);
        const uint32_t at = Of(player);
        if (Acts() && Get(*g_board, at + kHas, 1)) {
            AddPieces(*g_board, player, kPiecesAtStart);
            if (Get(*g_board, at + kBombs, 1) < kBombsAtStart) {
                Put(*g_board, at + kBombs, kBombsAtStart, 1);
            }
        }
        return false;
    }, nullptr);
    // The ship hit (the player in R4): not while a bomb keeps it out of harm
    cpu.SetNativeCall(kShipHit, [](SH3 &c, void *) {
        if (!Acts() || !Get(*g_board, Of(static_cast<int>(c.R[4] & 1)) + kSafe, 2)) {
            return false;
        }
        c.PC = c.PR;
        return true;
    }, nullptr);
    cpu.SetNativeCall(kShipUpdate, ShipUpdate, nullptr);
}

namespace {
    // The picture over the board's, stood up: x 0 to 239 across, y 0 to 319 down
    struct Upright {
        std::vector<uint32_t> &picture;
        void Dot(int x, int y, uint32_t colour) {
            if (x >= 0 && x < 240 && y >= 0 && y < 320) {
                picture[static_cast<size_t>(x) * 320 + (319 - y)] = colour;
            }
        }
    };
    constexpr uint32_t Rgb(uint32_t rgb, uint32_t alpha = 255) {
        return alpha << 24 | (rgb & 0xFF) << 16 | (rgb & 0xFF00) | rgb >> 16;
    }
    constexpr uint32_t kPink = Rgb(0xFF4FA8), kDim = Rgb(0x5A2A40), kWhite = Rgb(0xFFFFFF), kBlack = Rgb(0);

    void Figure(Upright &to, int x, int y, int figure, uint32_t colour) {
        // (0 to 9, and an x: 3 dots across a row, 2 of the board's pixels each)
        static const uint8_t kFigures[11][5] = {{7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 3, 1, 7},
                                                {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7},
                                                {7, 4, 7, 5, 7}, {7, 1, 1, 2, 2}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7},
                                                {0, 5, 2, 5, 0}};
        for (int i = 0; i < 6 * 10; i++) {
            if (kFigures[figure][i / 12] & (4 >> (i % 6 / 2))) {
                to.Dot(x + i % 6, y + i / 6, colour);
            }
        }
    }
    void Bomb(Upright &to, int x, int y, uint32_t fill) {
        static const char *const kBomb[9] = {"     ww  ", "    w    ", "  ooooo  ", " offfffo ", "offwffffo",
                                             "offfffffo", "offfffffo", " offfffo ", "  ooooo  "};
        for (int i = 0; i < 81; i++) {
            if (const char c = kBomb[i / 9][i % 9]; c != ' ') {
                to.Dot(x + i % 9, y + i / 9, c == 'o' ? Rgb(0x200818) : c == 'w' ? Rgb(0xFFFFC0) : fill);
            }
        }
    }
} // namespace

bool DrawJaphei(const Board &board, std::vector<uint32_t> &picture) {
    static int shown = 0; // (the label's fade in, over 16 pictures: only drawn, no part of the game)
    if (!g_on) {
        shown = 0;
        return false;
    }
    bool any = false;
    Upright to{picture};
    int flash = 0;
    for (int player = 0; player < 2; player++) {
        const uint32_t at = Of(player);
        if (Get(board, at + kHas, 1) && !Shown(board)) {
            flash = std::max(flash, static_cast<int>(Get(board, at + kFlashLeft, 1)));
        }
    }
    if (flash) {
        std::fill(picture.begin(), picture.end(), Rgb(0xFFC8FF, static_cast<uint32_t>(std::min(flash, 32) * 3)));
        any = true;
    }
    for (int player = 0; player < 2; player++) {
        const uint32_t at = Of(player);
        if (Shown(board) || !Get(board, at + kHas, 1) || Get(board, at + kIdle, 2) > kCounterStays) {
            continue;
        }
        // Just over the status bar, player 1's at the left and player 2's at the right: a bomb and how many, a bomb for
        // each that can be held (those that are, lit), and the pieces
        const int bombs = static_cast<int>(Get(board, at + kBombs, 1));
        const int pieces = static_cast<int>(Get(board, at + kPieces, 1));
        const int width = 28 + 11 * kMostBombs + 3 + 42, y = 288, x = player ? 240 - 3 - width : 3;
        Bomb(to, x, y, kPink);
        Figure(to, x + 11, y, 10, kBlack);
        Figure(to, x + 10, y - 1, 10, kWhite);
        Figure(to, x + 19, y, bombs % 10, kBlack);
        Figure(to, x + 18, y - 1, bombs % 10, kWhite);
        for (int i = 0; i < kMostBombs; i++) {
            Bomb(to, x + 28 + i * 11, y, i < bombs ? kPink : kDim);
        }
        const int gx = x + 28 + 11 * kMostBombs + 3, gy = y + 2;
        for (int i = -1; i <= kPiecesABomb; i++) {
            for (int j = -1; j <= 5; j++) {
                const bool rim = i < 0 || i == kPiecesABomb || j < 0 || j == 5;
                to.Dot(gx + i, gy + j, rim ? kBlack : i < pieces ? Rgb(0xFFB0E0) : Rgb(0x301828));
            }
        }
        any = true;
    }
    // The title's label, under the logo at the right
    const bool title = Get(board, kScreen, 2) == 0x0911 && Get(board, kScreen + 5, 1) == 7;
    shown = title ? std::min(shown + 1, 16) : 0;
    if (shown) {
        int at = 0;
        for (const uint32_t run : kLabel) {
            // (so many pixels of a colour: the count, then red, green, blue and alpha, 4 bits each)
            const uint32_t alpha = (run & 15) * 17 * static_cast<uint32_t>(shown) / 16;
            const uint32_t red = (run >> 12 & 15) * 17, green = (run >> 8 & 15) * 17, blue = (run >> 4 & 15) * 17;
            const uint32_t colour = Rgb(red << 16 | green << 8 | blue, alpha);
            for (uint32_t n = run >> 16; n; n--, at++) {
                if (alpha) {
                    to.Dot(236 - kLabelWidth + at % kLabelWidth, 70 + at / kLabelWidth, colour);
                }
            }
        }
        any = true;
    }
    return any;
}

} // namespace spelunk::pinkswts

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Mushihimesama Matsuri Ver 1.5: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/shmup.h"
#include "matsuri15.h"

#include <algorithm>
#include <cmath>

namespace spelunk {

namespace {
    uint32_t Long(const Board &board, uint32_t address) {
        const uint8_t *p = &board.ram[address & (SH3::kRamSize - 1)];
        return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3];
    }
    float Fixed(const Board &board, uint32_t address) {
        return static_cast<int32_t>(Long(board, address)) / 65536.0f;
    }
    // A box of the game's (16.16, up from the bottom of the picture stood up) as the board's pixels: the board's
    // across is the game's up, its down the game's across
    void Box(const Board &board, uint32_t box, HitBox::Kind kind, std::vector<HitBox> &out) {
        const float x = Fixed(board, box + 12), y = Fixed(board, box + 16);
        out.push_back({y - Fixed(board, box + 32), x - Fixed(board, box + 24), y + Fixed(board, box + 28), x + Fixed(board, box + 20), kind});
    }
    uint16_t Word(const Board &board, uint32_t address) {
        const uint8_t *p = &board.ram[address & (SH3::kRamSize - 1)];
        return static_cast<uint16_t>(p[0] << 8 | p[1]);
    }
    // Each record of a list of lists (headers of 8 bytes: the count at +0, the first record at +4, records 80 bytes)
    template <typename Each> void Records(const Board &board, uint32_t headers, uint32_t headerCount, Each each) {
        using namespace matsuri15;
        const uint32_t count = Long(board, headerCount);
        for (uint32_t h = 0; h < count && h < 256; h++) {
            const uint32_t header = headers + h * kHeaderStride, records = Long(board, header), first = Long(board, header + kHeaderFirst);
            for (uint32_t n = 0; n < records && n < 1024; n++) {
                each(first + n * 80);
            }
        }
    }
    // At the game's hit test: what it is about to test
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace matsuri15;
        for (int list = 0; list < 2; list++) {
            Records(board, kBodyHeaders[list], kBodyHeaderCounts[list], [&](uint32_t record) {
                const uint16_t shot = Word(board, record);
                if (Word(board, record + 4)) {
                    Box(board, record, HitBox::Body, out);
                } else if (list == 0 ? shot == kHurtByShotsFirst : shot != 0) {
                    Box(board, record, HitBox::Ground, out);
                }
            });
        }
        Records(board, kShotHeaders, kShotHeaderCount, [&](uint32_t record) {
            if (Word(board, record)) {
                Box(board, record, HitBox::Shot, out);
            }
        });
        // (the lasers: one record an entry)
        const uint32_t lasers = Long(board, kLaserCount);
        for (uint32_t n = 0; n < lasers && n < 256; n++) {
            Box(board, Long(board, kLasers + n * 8 + 4), HitBox::Shot, out);
        }
        if (const uint32_t block = Long(board, kBullets)) {
            const uint32_t count = Long(board, block + kBulletCount);
            for (uint32_t n = 0; n < count && n < 4096; n++) {
                const uint32_t bullet = Long(board, block + kBulletList + n * kBulletStride + kBulletRecord);
                const float x = Fixed(board, bullet + 12), y = Fixed(board, bullet + 16);
                out.push_back({y, x, y + 1 / 65536.0f, x + 1 / 65536.0f, HitBox::Bullet});
            }
        }
        if (const uint32_t box = Long(board, kShipBox)) {
            Box(board, box, HitBox::Ship, out);
        } else if (Long(board, kShipX) != 0) { // (0 while the mode, the shot and the ship are chosen: no ship of the player's)
            // (out of harm the game makes no box: drawn where it would be, its size as the game's)
            const float x = Fixed(board, kShipAt), y = Fixed(board, kShipAt + 4), r = 2.625f;
            out.push_back({y - r, x - r, y + r, x + r, HitBox::Ship});
        }
    }
    // A game is being played (as Mushihimesama's: player 1's record set up and the ship put in place)
    bool Playing(const Board &board) {
        return Long(board, matsuri15::kShipRecord) != 0 && Long(board, matsuri15::kShipX) != 0;
    }
    // Touch movement 1:1 (Game::moveShip): the ship's place written where the game keeps it (kShipAt), as the hit
    // boxes read it back (the board's across is the game's up, its down the game's across); while the player has the
    // ship (never as it falls after a hit: held up, the loss would never end), and within where the game's own
    // steering takes it. As Mushihimesama's
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        using namespace matsuri15;
        if (!Playing(board) || Long(board, kShipFalling) != 0) {
            return false;
        }
        const float across = std::clamp(y, kShipAcross[0], kShipAcross[1]), up = std::clamp(x, kShipUp[0], kShipUp[1]);
        x = up;
        y = across;
        if (put) {
            auto write = [&board](uint32_t address, float value) {
                const uint32_t fixed = static_cast<uint32_t>(static_cast<int32_t>(std::lround(value * 65536.0f)));
                for (int i = 0; i < 4; i++) {
                    board.cpu.NoteRamWrite(address + i); // (kept and put back with the rest: rewind, the practice point)
                    board.ram[(address + i) & (SH3::kRamSize - 1)] = static_cast<uint8_t>(fixed >> (24 - i * 8));
                }
            };
            write(kShipAt, across);
            write(kShipAt + 4, up);
        }
        return true;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5"};
        f.stageArguments = {{matsuri15::kNewGame, 4, matsuri15::kNewGameCaller}, {matsuri15::kBeginStage, 5}};
        f.ships = matsuri15::kShips;
        f.bombs = matsuri15::kBombs;
        f.safeFrames = matsuri15::kSafeFrames;
        f.safeFramesHeld = 0x97;
        f.bossTunes.assign(std::begin(matsuri15::kBossTunes), std::end(matsuri15::kBossTunes));
        f.shipState = matsuri15::kShipState;
        f.hitTest = matsuri15::kHitTest;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(matsuri15::kCredits, f);
        // (the stage shown, for Side art's Follow the stage: while a ship is set up, as Mushihimesama's, the attract
        // show's demonstrations too)
        g.stagePicture = [](const Board &board) {
            const bool playing = Long(board, matsuri15::kShipRecord) != 0 && Long(board, matsuri15::kShipX) != 0;
            return playing ? static_cast<int>(std::min<uint32_t>(Long(board, matsuri15::kStage), 4)) : -1;
        };
        // (the score by stage: a real game's, from the ship's choice through the continue offer)
        g.stage = [](const Board &board) {
            return board.ram[matsuri15::kInGame & (SH3::kRamSize - 1)] == 1 ? static_cast<int>(std::min<uint32_t>(Long(board, matsuri15::kStage), 4)) : -1;
        };
        g.stagePaying = [](const Board &board) { return (Long(board, matsuri15::kResults) >> 16) == 1; };
        g.score = [](const Board &board) -> long long {
            if (board.ram[matsuri15::kInGame & (SH3::kRamSize - 1)] != 1) {
                return -1;
            }
            long long n = 0;
            for (int i = matsuri15::kScoreDigits - 1; i >= 0; i--) {
                n = n * 10 + board.ram[(matsuri15::kScore1 + static_cast<uint32_t>(i)) & (SH3::kRamSize - 1)] % 10;
            }
            return n;
        };
        g.stageNames = f.stages;
        g.moveShip = MoveShip;
        return g;
    }();
    return game;
}

} // namespace spelunk

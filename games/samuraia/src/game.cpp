// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Samurai Aces: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/native68k.h"
#include "../../../runtime/psikyo_touch.h"
#include "../../../runtime/shmup.h"
#include "samuraia.h"

namespace spelunk {

namespace {
    // The "Out of harm" switch as it was told before this frame (shmup::Facts::safeSwitch, every frame, before the game runs):
    // a copy of the feature's value, not state of the game's own, so a state loaded or rolled back is right from the
    // next frame's start
    bool g_outOfHarm = false;

    int16_t Word(const Board &board, uint32_t address) {
        const uint8_t *p = &board.ram[address & 0x1FFFF];
        return static_cast<int16_t>((p[0] << 8) | p[1]);
    }
    uint32_t Long(const Board &board, uint32_t address) {
        return (static_cast<uint32_t>(static_cast<uint16_t>(Word(board, address))) << 16) | static_cast<uint16_t>(Word(board, address + 2));
    }
    // A box of the game's pixels (inclusive of its edges: 224 across and 320 up the picture stood up, y rising towards
    // the top) as the board's (320 across, 224 down: the picture turned a quarter, rotate = 270 in game.cfg): the
    // game's y is the board's x, and its x the board's y
    HitBox Box(int x0, int y0, int x1, int y1, HitBox::Kind kind) {
        return {static_cast<float>(y0), static_cast<float>(x0), static_cast<float>(y1 + 1), static_cast<float>(x1 + 1), kind};
    }

    // What the game's tests were entered with this frame (only drawn: no part of the game's state, nothing the game reads;
    // a state loaded shows the boxes of the frames after it)
    std::vector<HitBox> g_tested;
    uint64_t g_testedFrame = ~0ull;
    const Board *g_board = nullptr;
    void Fresh() {
        if (g_testedFrame != g_board->frame) {
            g_tested.clear();
            g_testedFrame = g_board->frame;
        }
    }

    // Game::hitBoxes: the boxes the frame's tests used (the game runs none on a frame it is late for: the last ones stay
    // for the few frames that can last), and the ship's and the shots' as the board is
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        using namespace samuraia;
        if (board.frame - g_testedFrame - 1 < 4) {
            out.insert(out.end(), g_tested.begin(), g_tested.end());
        }
        for (uint32_t player : {kPlayer1, kPlayer2}) {
            const int x0 = Word(board, player + kBoxX0), y0 = Word(board, player + kBoxY0);
            const int x1 = Word(board, player + kBoxX1), y1 = Word(board, player + kBoxY1);
            if (static_cast<uint16_t>(Word(board, player + kActive)) == 0xFFFF && x0 >= 0 && x0 <= x1 && y0 <= y1) {
                out.push_back(Box(x0, y0, x1, y1, HitBox::Ship));
            }
        }
        for (int n = 0; n < kShotCount; n++) {
            const uint32_t at = kShots + static_cast<uint32_t>(n) * kShotSize;
            if (Word(board, at + kShotUse) != 0) {
                out.push_back(Box(Word(board, at + kShotBox), Word(board, at + kShotBox + 2), Word(board, at + kShotBox + 4),
                                  Word(board, at + kShotBox + 6), HitBox::Shot));
            }
        }
    }

    // Whether a stage's boss is on: an enemy of the kind that is each stage's boss exists (see kBosses)
    bool BossOn(const Board &board) {
        using namespace samuraia;
        for (int n = 0; n < kEnemyCount; n++) {
            const uint32_t at = kEnemies + static_cast<uint32_t>(n) * kEnemySize;
            if (Long(board, at) != kEnemyTask) {
                continue;
            }
            const int type = Word(board, at + kEnemyType);
            if ((type != 1 && type != 2) || Word(board, at + kEnemyHp) <= 0) {
                continue;
            }
            const uint32_t kind = Long(board, at + kEnemyKind);
            for (uint32_t boss : kBosses) {
                if (kind == boss) {
                    return true;
                }
            }
        }
        return false;
    }

    // Touch movement 1:1 (runtime/psikyo_touch.h): player 1's ship, while the player steers it
    bool TouchShip(const Board &board, psikyo::TouchShip &s) {
        using namespace samuraia;
        const int character = Word(board, kPlayer1 + kCharacter);
        if (static_cast<uint16_t>(Word(board, kPlayer1 + kActive)) != 0xFFFF || Long(board, kPlayer1 + kSteering) != 0 ||
            Word(board, kPlayer1 + kNotSteered) == -1 || (Word(board, kPlayer1 + kShipFlags) & kShipHeld) || character < 0 ||
            character >= kCharactersCount) {
            return false;
        }
        const uint32_t table = kCharacters + static_cast<uint32_t>(character) * kCharacterSize + kCharacterBox;
        if (table + 8 > board.program.size()) {
            return false;
        }
        const auto box = [&](int at) {
            return static_cast<int>(static_cast<int16_t>(board.program[table + at] << 8 | board.program[table + at + 1]));
        };
        s = {kPlayer1 + kY, kPlayer1 + kX, {box(2), box(6)}, {box(0), box(4)}, {kEdgesUp[0], kEdgesUp[1]}, {kEdgesAcross[0], kEdgesAcross[1]}};
        return true;
    }
    bool ShipAt(const Board &board, float &x, float &y) {
        psikyo::TouchShip s;
        if (!TouchShip(board, s)) {
            return false;
        }
        psikyo::TouchShipAt(board, s, x, y);
        return true;
    }
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        psikyo::TouchShip s;
        if (!TouchShip(board, s)) {
            return false;
        }
        psikyo::TouchMoveShip(board, s, x, y, put);
        return true;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace samuraia;
        shmup::Facts f;
        f.startAgain = 30;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Stage 7",
                    "Loop 2, stage 1", "Loop 2, stage 2", "Loop 2, stage 3", "Loop 2, stage 4", "Loop 2, stage 5",
                    "Loop 2, stage 6", "Loop 2, stage 7"};
        f.newGame = shmup::HookAt(kNewGame);
        f.stageWord = kStage;
        f.beginStage = shmup::HookAt(kBeginStage);
        f.newGameStage = [](M68K &, Board &board, int stage) {
            // (as the game sets it at 06A17E, a word: the stage from 1)
            board.ram[kStage & 0x1FFFF] = 0;
            // (the stages are 1 to 7, then 9 to 15: the second loop's first is 9)
            board.ram[(kStage + 1) & 0x1FFFF] = static_cast<uint8_t>(stage < 7 ? stage + 1 : stage + 2);
        };
        f.bossOn = BossOn;
        f.ships = kShips;
        f.shipsBytes = 2;
        f.shipsKept = 2;
        f.bombs = kBombs;
        f.bombsHeld = 2;
        f.safeSwitch = [](Board &, bool on) { g_outOfHarm = on; };
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(kCredits, f);
        // (the score by stage, while a stage is played (kState FFFF) or the game goes on to the next (FFFD to FFFB); the
        // attract show and the title have FFFA, the choice of character DD)
        static constexpr auto playing = [](const Board &board) {
            const uint16_t state = static_cast<uint16_t>(Word(board, kState));
            return state >= 0xFFFB && state != 0xFFFE && Word(board, kStage) >= 1;
        };
        g.score = [](const Board &board) -> long long { return playing(board) ? static_cast<long long>(Long(board, kScore1)) : -1; };
        g.stage = [](const Board &board) { return playing(board) ? Word(board, kStage) - 1 : -1; };
        g.stageNames = f.stages;
        static void (*const shared)(Board &) = g.start;
        g.start = [](Board &board) {
            shared(board);
            g_board = &board;
            g_testedFrame = ~0ull;
            AddHook(shmup::HookAt(kShipHit), "samuraia: out of harm", [](M68K &cpu) {
                if (g_outOfHarm) {
                    const uint32_t at = (cpu.a[2] - cpu.ramBase + kHit) & 0x1FFFF;
                    if (cpu.ram[at] == 0xFF && cpu.ram[at + 1] == 0xFF) {
                        cpu.ram[at] = cpu.ram[at + 1] = 0; // (the hit is dropped as the game drops one on a ship it cannot hit)
                    }
                }
                return false;
            });
            // A new game's first stage begins with the table's script for the stage; the stages 4 to 7 (and 12 to 15) have
            // their own, which is the stage's number (069F3C)
            AddHook(shmup::HookAt(kScriptPush), "samuraia: the stage's script", [](M68K &cpu) {
                const int stage = Word(*g_board, kStage);
                const uint32_t at = (cpu.a[7] - cpu.ramBase) & 0x1FFFF;
                if (stage & 4) {
                    cpu.ram[at] = 0;
                    cpu.ram[at + 1] = static_cast<uint8_t>(stage);
                } else if (stage & 8) {
                    cpu.ram[at + 1] |= 8;
                }
                return false;
            });
            AddHook(shmup::HookAt(kScriptTimer), "samuraia: the stage's timer", [](M68K &cpu) {
                const int stage = Word(*g_board, kStage);
                if (stage & 4) {
                    cpu.d[0] = (cpu.d[0] & 0xFFFF0000u) | static_cast<uint32_t>(stage);
                }
                return false;
            });
            AddHook(shmup::HookAt(kBulletBox), "samuraia: a bullet's box", [](M68K &) {
                const Board &b = *g_board;
                const uint32_t record = Long(b, kBulletRecord);
                if (Word(b, record + kBulletUse) != 0) {
                    Fresh();
                    g_tested.push_back(Box(Word(b, kBulletX0), Word(b, kBulletY0), Word(b, kBulletX1), Word(b, kBulletY1), HitBox::Bullet));
                }
                return false;
            });
            AddHook(shmup::HookAt(kEnemyBox), "samuraia: an enemy's box", [](M68K &cpu) {
                const Board &b = *g_board;
                const uint32_t enemy = cpu.a[2], scratch = kEnemyScratch + (cpu.d[2] & 0xFFFF) * 8;
                const int type = Word(b, enemy + kEnemyType);
                if (type == 1 || type == 2) {
                    Fresh();
                    g_tested.push_back(Box(Word(b, scratch), Word(b, scratch + 2), Word(b, scratch + 4), Word(b, scratch + 6),
                                           type == 2 ? HitBox::Body : HitBox::Ground));
                }
                return false;
            });
        };
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        // (CHARGE held as long as the character takes)
        g.touchCharged = [](const Board &board) {
            const int character = Word(board, kPlayer1 + kCharacter);
            if (character < 0 || character >= kCharactersCount) {
                return false;
            }
            const uint32_t at = kCharacters + static_cast<uint32_t>(character) * kCharacterSize + kCharacterCharge;
            return Word(board, kPlayer1 + kHeldFor) > (board.program[at] << 8 | board.program[at + 1]);
        };
        return g;
    }();
    return game;
}

} // namespace spelunk

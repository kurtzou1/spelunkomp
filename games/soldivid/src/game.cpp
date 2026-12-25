// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Sol Divide: the game's own features (free play and the training features).
#include "../../../runtime/psikyosh_game.h"
#include "soldivid.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace spelunk {

namespace {
using namespace soldivid;

// The stages and the parts they are in, by the names on the game's map
struct Part {
    const char *name;
    uint8_t stage, part;
};
constexpr Part kParts[] = {
    {"Stage 1", 1, 0},
    {"Mattium", 3, 0},
    {"Mattium, the boss", 3, 1},
    {"Pandione", 4, 0},
    {"Pandione, the boss", 4, 1},
    {"Enhilt Nerva", 5, 0},
    {"Enhilt Nerva, the boss", 5, 1},
    {"Hell Island, part 1", 6, 0},
    {"Hell Island, part 2", 6, 1},
    {"Hell Island, part 3", 6, 2},
    {"The last battle, part 1", 7, 0},
    {"The last battle, part 2", 7, 1},
    {"The last battle, part 3", 7, 2},
};

// A new game, its first stage about to be played: the number is put at the stage chosen, and the routine over at once, so
// that the game goes on as from a first stage's end: by the map, which loads the stage. (Not as the game begins, state 1:
// that sets the players up for the first stage only, and a later one would have nobody in it)
bool ToStage(Board &board, int stage) {
    if (stage < 0 || stage >= static_cast<int>(std::size(kParts))) {
        return false;
    }
    auto byte = [&](uint32_t address) -> uint8_t & {
        board.cpu.NoteRamWrite(address);
        return board.ram[address & (SH3::kRamSize - 1)];
    };
    if (byte(kSecondOfTwo) && byte(kFirstOfTwo) == byte(kStage)) {
        byte(kSecondOfTwo) = 0; // (as was put below, and never the game's own doing)
        return false;
    }
    if (!byte(kPlayers) || byte(kStage) != 1 || byte(kStage + 1) != 0) {
        return false;
    }
    if (stage == 0) {
        return true;
    }
    byte(kStage) = kParts[stage].stage;
    byte(kStage + 1) = kParts[stage].part;
    // The two stages the players choose between: the map asks which unless the first of them is done, so it is said to
    // be until the stage is on, and the other one still comes after it
    if (kParts[stage].stage < kTwoDone) {
        byte(kSecondOfTwo) = 1;
        byte(kFirstOfTwo) = kParts[stage].stage;
    }
    for (uint32_t player : {kPlayer, kPlayer + kPlayerBytes}) {
        uint8_t &flags = byte(player + kFlags + 1);
        flags |= (flags & 1) ? kInStage : 0;
    }
    board.cpu.R[0] = kMap;
    board.cpu.PC = board.cpu.PR;
    return true;
}

void HitBoxes(const Board &board, std::vector<HitBox> &out) {
    const psikyosh::Ram m{board};
    for (int i = 0; i < std::min<int>(m.W(kBoxCount), 128); i++) {
        const uint32_t box = kBoxes + 24 * m.W(kBoxList + 2 * i), owner = m.L(box + 4);
        const int as = m.W(box + 22) >> 8, of = m.W(owner + 40);
        HitBox::Kind kind;
        if (as & kHits) {
            const bool players = of == kAPlayer || (of == kAShot && board.cpu.Sh2Code(m.L(owner + 84)) < kAnEnemysShot);
            kind = players ? HitBox::Shot : of == kAShot ? HitBox::Bullet : HitBox::Body;
        } else if ((as & kIsHit) && of != kAnItem) {
            kind = of == kAPlayer ? HitBox::Ship : HitBox::Ground;
        } else {
            continue;
        }
        const int size = m.W(box + 20);
        psikyosh::Add(out, m.S(m.L(box + 8)) + m.S(box + 16), m.S(m.L(box + 12)) + m.S(box + 18), size >> 8, size & 0xFF, kind);
    }
}

uint32_t LifeMost(const Board &board) {
    return psikyosh::Ram{board}.L(kLifeMost);
}
uint32_t MagicMost(const Board &board) {
    return psikyosh::Ram{board}.L(kMagicMost);
}
// Player 1's place exactly (Game::shipAt): the middle of the pixel it is at, as the board's pixels; none unless the
// player steers it (in a real game's stage played, in the stage and with life left)
bool ShipAt(const Board &board, float &x, float &y) {
    const psikyosh::Ram m{board};
    const unsigned flags = m.W(kPlayer + kFlags);
    if (m.L(kState) != kPlaying || !board.ram[kPlayers & (SH3::kRamSize - 1)] || (flags & kSteered) != kSteered ||
        (flags & kNotSteered)) {
        return false;
    }
    x = psikyosh::Fixed(board, kPlayer + 4) + 0.5f;
    y = psikyosh::Fixed(board, kPlayer) + 0.5f;
    return true;
}
// Touch movement 1:1 (Game::moveShip). Unlike the others, this game steps the player by the stick as it was the frame
// before (it is read as the frame ends), so the player is put where the finger says less the step the game is about to
// take by that stick, at the game's own speeds (the record's +8 and +12 straight, +16 and +20 each way at a slant, down
// then across). The port asks for where the finger says first (put false), then puts the ship a step short of it: that
// gives the way the stick is pushed now, which moves it the frame after
struct Steering {
    float to[2] = {0, 0};
    int pushed[2] = {0, 0}; // (the frame before's)
    uint64_t frame = 0;
};
Steering g_steering;
bool MoveShip(Board &board, float &x, float &y, bool put) {
    Steering &s = g_steering;
    float nowX = 0, nowY = 0;
    if (!ShipAt(board, nowX, nowY)) {
        s.pushed[0] = s.pushed[1] = 0;
        return false;
    }
    x = std::clamp(x, kAcross[0] + 0.5f, kAcross[1] + 0.5f);
    y = std::clamp(y, kDown[0] + 0.5f, kDown[1] + 0.5f);
    if (board.frame <= s.frame || board.frame > s.frame + 4) { // (not steered since, or wound back: nothing pushed)
        s.pushed[0] = s.pushed[1] = 0;
    }
    // (held still where it is, the port puts nothing and pushes nothing: the step the game is about to take is undone
    // here)
    const bool still = !put && std::fabs(x - nowX) < 1 / 64.0f && std::fabs(y - nowY) < 1 / 64.0f;
    if (!put && !still) {
        s.to[0] = x, s.to[1] = y;
        return true;
    }
    if (still) {
        s.to[0] = x, s.to[1] = y;
    }
    const bool slant = s.pushed[0] && s.pushed[1];
    const float speed[2] = {psikyosh::Fixed(board, kPlayer + (slant ? 20 : 12)), psikyosh::Fixed(board, kPlayer + (slant ? 16 : 8))};
    const float at[2] = {x, y};
    float place[2];
    for (int a = 0; a < 2; a++) {
        place[a] = s.to[a] - static_cast<float>(s.pushed[a]) * speed[a];
        s.pushed[a] = still ? 0 : s.to[a] - at[a] > 1 / 64.0f ? 1 : s.to[a] - at[a] < -1 / 64.0f ? -1 : 0;
    }
    s.frame = board.frame;
    auto write = [&board](uint32_t address, float value) {
        const uint32_t fixed = static_cast<uint32_t>(static_cast<int32_t>(std::lround(value * 65536.0f)));
        for (int i = 0; i < 4; i++) {
            board.cpu.NoteRamWrite(address + i); // (kept and put back with the rest: rewind, the practice point)
            board.ram[(address + i) & (SH3::kRamSize - 1)] = static_cast<uint8_t>(fixed >> (24 - i * 8));
        }
    };
    write(kPlayer, place[1] - 0.5f);
    write(kPlayer + 4, place[0] - 0.5f);
    return true;
}
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        for (const Part &part : kParts) {
            f.stages.push_back(part.name);
        }
        f.scriptStage = kPlayStage;
        f.toStage = ToStage;
        f.shipState = kState;
        f.shipStateFlown = kPlaying;
        f.beginWaitsFlown = true; // (the map comes first)
        f.safeFrames = kSafeFrames;
        f.safeFramesBytes = 1;
        f.safeFramesHeld = 30;
        f.fullGauges.push_back({"endless_life", "Life never runs out", "The life bar is filled again after each hit.", kLife, 0, 4, LifeMost});
        f.fullGauges.push_back({"endless_magic", "Magic never runs out", "The magic bar is filled again as it is used.", kMagic, 0, 4, MagicMost});
        f.bossWord = kBoss;
        f.hitBoxes = HitBoxes;
        f.hitTest = kHitTest;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(kCredits, f);
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) { ar.Pod(g_steering); };
        g.shipAt = ShipAt;
        // (the score by stage: a real game's (kPlayers 0 in the attract show's demonstrations, which score too), while a
        // stage begins or is played, the map between stages or the continue's count is up; stages by their place in the
        // game: the third and fourth come in the order the player picks)
        static constexpr auto playing = [](const Board &board) {
            const uint32_t state = psikyosh::Ram{board}.L(kState);
            return board.ram[kPlayers & (SH3::kRamSize - 1)] != 0 && (state == kBegun || state == kPlaying || state == kMap || state == kContinueCount);
        };
        g.score = [](const Board &board) -> long long { return playing(board) ? static_cast<long long>(psikyosh::Ram{board}.L(kScore1)) : -1; };
        g.stage = [](const Board &board) {
            const int stage = board.ram[kStage & (SH3::kRamSize - 1)];
            if (!playing(board) || stage < 1 || stage == 2 || stage > 7) {
                return -1;
            }
            return stage == 1 ? 0 : stage == 3 || stage == 4 ? (stage == board.ram[kFirstOfTwo & (SH3::kRamSize - 1)] ? 1 : 2) : stage - 2;
        };
        for (int place = 1; place <= 6; place++) {
            g.stageNames.push_back("Stage " + std::to_string(place));
        }
        g.stageFollowed = false; // (the third and fourth stages come in the order the player picks)
        return g;
    }();
    return game;
}

} // namespace spelunk

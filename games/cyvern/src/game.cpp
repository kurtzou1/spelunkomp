// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Cyvern: The Dragon Weapons — free play, stage select, boss skip, training features and hit boxes.
#include "cyvern.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace spelunk {

namespace {
uint32_t Ram32(const Board &b, uint32_t a) {
    const size_t o = a & (SH3::kRamSize - 1);
    return (uint32_t(b.ram[o]) << 24) | (uint32_t(b.ram[o + 1]) << 16) | (uint32_t(b.ram[o + 2]) << 8) | b.ram[o + 3];
}
uint8_t Ram8(const Board &b, uint32_t a) {
    return b.ram[a & (SH3::kRamSize - 1)];
}
void WriteRam32(Board &b, uint32_t a, uint32_t v) {
    const size_t o = a & (SH3::kRamSize - 1);
    b.ram[o] = static_cast<uint8_t>(v >> 24);
    b.ram[o + 1] = static_cast<uint8_t>(v >> 16);
    b.ram[o + 2] = static_cast<uint8_t>(v >> 8);
    b.ram[o + 3] = static_cast<uint8_t>(v);
    b.cpu.NoteRamWrite(a);
}
uint32_t Rom32(const Board &b, uint32_t a) {
    if (a < 0x04000000u || a + 4 > 0x04000000u + b.program.size()) {
        return 0;
    }
    const size_t o = a - 0x04000000u;
    return (uint32_t(b.program[o]) << 24) | (uint32_t(b.program[o + 1]) << 16) | (uint32_t(b.program[o + 2]) << 8) | b.program[o + 3];
}
bool InRam(uint32_t a) {
    return a >= 0x06000000u && a + 0x40 <= 0x06000000u + SH3::kRamSize;
}

bool ToStage(Board &board, int stage) {
    using namespace cyvern;
    const bool playing = Ram32(board, kStateP1) == 1 || Ram32(board, kStateP2) == 1;
    if (!playing || Ram32(board, kStage) != 1) {
        return false;
    }
    WriteRam32(board, kStage, static_cast<uint32_t>(stage + 1));
    return true;
}

void EmitObjBox(const Board &b, uint32_t obj, uint32_t boxWordOff, int32_t camX, int32_t camY,
                HitBox::Kind kind, bool checkHurtPlayer, bool &outHurtsPlayer, std::vector<HitBox> &out) {
    const uint32_t word = Ram32(b, obj + boxWordOff);
    const uint32_t idx = word & 0xFFFFu;
    const uint32_t flip = word >> 16;
    const int32_t entryPtr = static_cast<int32_t>(Rom32(b, cyvern::kHitboxTable + idx * 4u));
    if (entryPtr <= 0x04000000 || static_cast<uint32_t>(entryPtr) + 16u > 0x04000000u + b.program.size()) {
        return;
    }
    const uint32_t e = static_cast<uint32_t>(entryPtr);
    const int32_t rawY = static_cast<int32_t>(Rom32(b, e + 0));
    const int32_t rawX = static_cast<int32_t>(Rom32(b, e + 4));
    const uint32_t hitMask = Rom32(b, e + 12);
    outHurtsPlayer = (hitMask & 1u) != 0;
    if (checkHurtPlayer && !outHurtsPlayer) {
        return;
    }
    const float halfH = static_cast<float>(rawY & 0xFFFF);
    const float halfW = static_cast<float>(rawX & 0xFFFF);
    if (halfH <= 0.0f || halfW <= 0.0f) {
        return;
    }
    const int32_t wx = static_cast<int32_t>(Ram32(b, obj + 0x30));
    const int32_t wy = static_cast<int32_t>(Ram32(b, obj + 0x34));
    const int32_t cy = wy + ((flip & 2u) ? -rawY : rawY);
    const int32_t cx = wx + ((flip & 1u) ? -rawX : rawX);
    const float bx = static_cast<float>(cy - camY) / 65536.0f;
    const float by = static_cast<float>(cx - camX) / 65536.0f;
    out.push_back({bx - halfH, by - halfW, bx + halfH, by + halfW, kind});
}

void HitBoxes(const Board &b, std::vector<HitBox> &out) {
    using namespace cyvern;
    if (Ram32(b, kStateP1) != 1 && Ram32(b, kStateP2) != 1) {
        return;
    }
    const int32_t camX = static_cast<int32_t>(Ram32(b, kEngine + 0x10));
    const int32_t camY = static_cast<int32_t>(Ram32(b, kEngine + 0x14));
    bool hurts = false;

    // Enemies and ground targets
    auto walkEnemies = [&](uint32_t listAddr) {
        for (int i = 0; i < 256; i++) {
            const int32_t ptr = static_cast<int32_t>(Ram32(b, listAddr + static_cast<uint32_t>(i) * 4u));
            if (ptr <= 0 || !InRam(static_cast<uint32_t>(ptr))) {
                break;
            }
            const uint32_t obj = static_cast<uint32_t>(ptr);
            const uint8_t fl = Ram8(b, obj);
            if (!(fl & 0x20u)) {
                continue;
            }
            if (fl & 0x02u) {
                const size_t before = out.size();
                EmitObjBox(b, obj, 0x24, camX, camY, HitBox::Body, false, hurts, out);
                if (out.size() > before && !hurts) {
                    out.back().kind = HitBox::Ground;
                }
            }
            if (fl & 0x04u) {
                EmitObjBox(b, obj, 0x28, camX, camY, HitBox::Ground, false, hurts, out);
            }
        }
    };
    walkEnemies(kEnemyList1);
    walkEnemies(kEnemyList2);

    // Player shots and bombs
    auto walkPool = [&](uint32_t base, int count) {
        for (int i = 0; i < count; i++) {
            const uint32_t obj = base + static_cast<uint32_t>(i) * 0x100u;
            if (Ram32(b, obj + 0x10) != 0 && (Ram8(b, obj) & 0x22u) == 0x22u) {
                EmitObjBox(b, obj, 0x24, camX, camY, HitBox::Shot, false, hurts, out);
            }
        }
    };
    walkPool(kShotsP1, 66);
    walkPool(kShotsP2, 66);
    if (Ram32(b, kEngine + 0x04) != 0) {
        walkPool(kBombsPool, 6);
    }

    // Enemy bullets
    for (int i = 0; i < 256; i++) {
        const int32_t ptr = static_cast<int32_t>(Ram32(b, kBulletList + static_cast<uint32_t>(i) * 4u));
        if (ptr <= 0 || !InRam(static_cast<uint32_t>(ptr))) {
            break;
        }
        const uint32_t obj = static_cast<uint32_t>(ptr);
        if ((Ram8(b, obj) & 0x22u) == 0x22u) {
            EmitObjBox(b, obj, 0x24, camX, camY, HitBox::Bullet, true, hurts, out);
        }
    }

    // Player ships
    for (uint32_t ship : {kShipP1, kShipP2}) {
        if (Ram32(b, ship + 0x10) != 0) {
            EmitObjBox(b, ship, 0x24, camX, camY, HitBox::Ship, false, hurts, out);
        }
    }
}

int32_t RamS32(const Board &b, uint32_t a) {
    return static_cast<int32_t>(Ram32(b, a));
}
// Touch movement 1:1. Player 1's ship steered by the player: player 1 alone in, its object there, in a state steered by
// the stick, and in the picture (not as a stage's camera is set anew, a frame before the ship's next state)
bool Steered(const Board &b) {
    using namespace cyvern;
    const auto in = [&](uint32_t a) { return Ram8(b, a) == 1 || Ram8(b, a) == 5; };
    const uint32_t state = Ram32(b, kShipP1 + kShipState) >> 16;
    const auto within = [&](uint32_t field, uint32_t camera, float most) {
        const float at = static_cast<float>(RamS32(b, kShipP1 + field) - RamS32(b, kEngine + camera)) / 65536.0f;
        return at > -32.0f && at < most + 32.0f;
    };
    return Ram32(b, kStateP1) == 1 && Ram32(b, kStateP2) != 1 && in(kCameraP1) && !in(kCameraP2) && Ram32(b, kShipP1 + 0x10) != 0 &&
           state % 4 == 0 && state / 4 < 32 && ((kStatesSteered >> (state / 4)) & 1) && within(kFieldAlong, kCameraAlong, 320) &&
           within(kFieldAcross, kCameraAcross, 240);
}
// Whether the camera's script, at its step, follows the ship across
bool Following(const Board &b) {
    using namespace cyvern;
    const uint32_t script = Ram32(b, kScript), step = Ram32(b, kScriptStep);
    return script < 6 && step % 4 == 0 && step / 4 < 32 && ((kFollowing[script] >> (step / 4)) & 1);
}
// Where the camera, following, comes to rest with the ship `across` in the field (0x04030788)
int32_t Rest(const Board &b, int32_t across) {
    using namespace cyvern;
    const int32_t middle = RamS32(b, kCameraMiddle);
    return ((across - middle) >> 2) + middle - kCameraLess;
}
// Player 1's ship's place (Game::shipAt), in the board's picture (on its side: x along, y across)
bool ShipAt(const Board &b, float &x, float &y) {
    using namespace cyvern;
    if (!Steered(b)) {
        return false;
    }
    x = static_cast<float>(RamS32(b, kShipP1 + kFieldAlong) - RamS32(b, kEngine + kCameraAlong)) / 65536.0f;
    y = static_cast<float>(RamS32(b, kShipP1 + kFieldAcross) - RamS32(b, kEngine + kCameraAcross)) / 65536.0f;
    return true;
}
// Touch movement 1:1 (Game::moveShip): player 1's ship put where (x, y) is in the picture, within the steering's edges.
// While the camera follows the ship, a frame behind and at most a pixel a frame, it is put as well: where it rests
// with the ship after the frame's step (the stick held as the port holds it: towards a place further than a step,
// otherwise as the frame before), so that it holds still and the ship stays where it was put in the picture
bool MoveShip(Board &b, float &x, float &y, bool put) {
    using namespace cyvern;
    if (!Steered(b)) {
        return false;
    }
    const int32_t cameraAcross = RamS32(b, kEngine + kCameraAcross), cameraAlong = RamS32(b, kEngine + kCameraAlong);
    const auto fixed = [](float f) { return static_cast<int32_t>(std::lround(f * 65536.0f)); };
    const int32_t along = cameraAlong + fixed(std::clamp(x, kAlongEdges[0], kAlongEdges[1]));
    int32_t across = cameraAcross + fixed(std::clamp(y, kAcrossEdges[0], kAcrossEdges[1])), camera = cameraAcross;
    if (Following(b)) {
        int32_t step = 0;
        if (put) {
            float nowX = 0, nowY = 0;
            ShipAt(b, nowX, nowY);
            const int32_t before = RamS32(b, kStepAcross);
            const float least = static_cast<float>(kDiagonal) / 65536.0f - 0.5f, way = y - nowY;
            const int ways = way >= least ? 1 : way <= -least ? -1 : (before > 0) - (before < 0);
            const bool diagonal = std::fabs(x - nowX) >= least || std::abs(before) == kDiagonal;
            step = ways * (diagonal ? kDiagonal : kStraight);
        }
        // (the place after the step, and the camera resting there: of those near, the one leaving the ship where it was
        // asked to be in the picture)
        const int32_t middle = RamS32(b, kCameraMiddle), asked = across - cameraAcross + step;
        const int32_t guess = middle + static_cast<int32_t>((static_cast<int64_t>(asked) - kCameraLess) * 4 / 3);
        int32_t after = guess;
        for (int32_t u = guess - 4; u <= guess + 4; u++) {
            if (std::abs(u - Rest(b, u) - asked) < std::abs(after - Rest(b, after) - asked)) {
                after = u;
            }
        }
        camera = Rest(b, after);
        across = after - step;
    }
    x = static_cast<float>(along - cameraAlong) / 65536.0f;
    y = static_cast<float>(across - camera) / 65536.0f;
    if (put) {
        WriteRam32(b, kShipP1 + kFieldAcross, static_cast<uint32_t>(across));
        WriteRam32(b, kShipP1 + kFieldAlong, static_cast<uint32_t>(along));
        if (camera != cameraAcross) {
            WriteRam32(b, kEngine + kCameraAcross, static_cast<uint32_t>(camera));
        }
    }
    return true;
}
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace cyvern;
        shmup::Facts f;
        f.stages = {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5"};
        f.scriptStage = kBeginStage;
        f.toStage = ToStage;
        f.shipState = kStateP1;
        f.shipStateFlown = 1;
        f.ships = kShips;
        f.shipsBytes = 4;
        f.shipsKept = 1;
        f.bombs = kBombs;
        f.bombsHeld = 2;
        f.safeFrames = kSafeFrames;
        f.safeFramesBytes = 4;
        f.safeFramesHeld = 0x40;
        f.tuneByte = kTune;
        f.bossTunes.assign(std::begin(kBossTunes), std::end(kBossTunes));
        f.hitTest = kHitTest;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= (1u << HitBox::Ground) | (1u << HitBox::Shot);
        Game g = shmup::MakeGame(kCredits, f);
        // (the score by stage: while player 1's state is not the title's 0, a stage of the five begun; the attract show's
        // demonstration has it 0)
        static constexpr auto playing = [](const Board &board) {
            const uint32_t stage = Ram32(board, kStage);
            return Ram32(board, kStateP1) != 0 && stage >= 1 && stage <= 5;
        };
        g.score = [](const Board &board) -> long long { return playing(board) ? FromBcd(Ram32(board, kScore1)) : -1; };
        g.stage = [](const Board &board) { return playing(board) ? static_cast<int>(Ram32(board, kStage)) - 1 : -1; };
        g.stageNames = f.stages;
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        return g;
    }();
    return game;
}

} // namespace spelunk

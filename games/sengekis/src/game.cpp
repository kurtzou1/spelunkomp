// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Japhei, Tommy McLeroy. Part of spelunkomp.
// Sengeki Striker — free play, stage select, boss skip, training features and hit boxes.
#include "sengekis.h"
#include <algorithm>
#include <cmath>

namespace spelunk {

namespace {
uint32_t Ram32(const Board &b, uint32_t a) {
    const size_t o = a & (SH3::kRamSize - 1);
    return (uint32_t(b.ram[o]) << 24) | (uint32_t(b.ram[o + 1]) << 16) | (uint32_t(b.ram[o + 2]) << 8) | b.ram[o + 3];
}
uint16_t Ram16(const Board &b, uint32_t a) {
    const size_t o = a & (SH3::kRamSize - 1);
    return static_cast<uint16_t>((b.ram[o] << 8) | b.ram[o + 1]);
}
int16_t RamS16(const Board &b, uint32_t a) {
    return static_cast<int16_t>(Ram16(b, a));
}
void WriteRam32(Board &b, uint32_t a, uint32_t v) {
    const size_t o = a & (SH3::kRamSize - 1);
    b.ram[o] = static_cast<uint8_t>(v >> 24);
    b.ram[o + 1] = static_cast<uint8_t>(v >> 16);
    b.ram[o + 2] = static_cast<uint8_t>(v >> 8);
    b.ram[o + 3] = static_cast<uint8_t>(v);
    b.cpu.NoteRamWrite(a);
}
void WriteRam16(Board &b, uint32_t a, uint16_t v) {
    const size_t o = a & (SH3::kRamSize - 1);
    b.ram[o] = static_cast<uint8_t>(v >> 8);
    b.ram[o + 1] = static_cast<uint8_t>(v);
    b.cpu.NoteRamWrite(a);
}

bool ToStage(Board &board, int stage) {
    using namespace sengekis;
    if (Ram32(board, kInGame) != 1 || Ram32(board, kStage) != 0 || Ram32(board, kLoop) != 0) {
        return false;
    }
    const uint32_t st = static_cast<uint32_t>(stage % kStagesPerLoop);
    WriteRam32(board, kStage, st);
    WriteRam32(board, kLoop, static_cast<uint32_t>(stage / kStagesPerLoop));
    board.cpu.R[4] = st;
    return true;
}

void SafeSwitch(Board &board, bool on) {
    using namespace sengekis;
    if (Ram32(board, kInGame) != 1) {
        return;
    }
    const int16_t hp = RamS16(board, kShipP1 + 0x1C);
    if (on) {
        if (hp > 0) {
            WriteRam16(board, kShipP1 + 0x1C, 0x0100u);
        }
    } else if (hp > 1) {
        WriteRam16(board, kShipP1 + 0x1C, 1u);
    }
}

void EmitSlot(const Board &b, int slot, HitBox::Kind kind, bool pointMin, std::vector<HitBox> &out) {
    const uint32_t obj = sengekis::kObjects + static_cast<uint32_t>(slot) * sengekis::kObjectStride;
    const uint16_t flag = Ram16(b, obj + 0x00);
    if (flag == 0 || RamS16(b, obj + 0x1C) <= 0) {
        return;
    }
    if (kind == HitBox::Body && flag >= 0x006Cu && flag <= 0x006Fu) {
        return; // powerup items (P/L/V/B)
    }
    const int gx0 = RamS16(b, obj + 0x1E);
    const int gx1 = RamS16(b, obj + 0x20);
    const int gy1 = RamS16(b, obj + 0x22);
    const int gy0 = RamS16(b, obj + 0x24);
    if ((gx0 | gx1 | gy0 | gy1) == 0) {
        return;
    }
    float bx0 = static_cast<float>(320 - gy1);
    float bx1 = static_cast<float>(320 - gy0);
    float by0 = static_cast<float>(240 - gx1);
    float by1 = static_cast<float>(240 - gx0);
    if (pointMin && bx1 - bx0 < 2.0f && by1 - by0 < 2.0f) {
        bx0 -= 1.0f;
        bx1 += 1.0f;
        by0 -= 1.0f;
        by1 += 1.0f;
    }
    if (bx1 > bx0 && by1 > by0) {
        out.push_back({bx0, by0, bx1, by1, kind});
    }
}

void HitBoxes(const Board &b, std::vector<HitBox> &out) {
    if (Ram32(b, sengekis::kInGame) != 1) {
        return;
    }
    for (int s = 422; s <= 501; s++) {
        EmitSlot(b, s, HitBox::Body, false, out);
    }
    for (int s = 32; s <= 175; s++) {
        EmitSlot(b, s, HitBox::Shot, false, out);
    }
    for (int s = 176; s <= 421; s++) {
        EmitSlot(b, s, HitBox::Bullet, true, out);
    }
    EmitSlot(b, 510, HitBox::Ship, false, out);
    EmitSlot(b, 511, HitBox::Ship, false, out);
}
bool BossOn(const Board &b) {
    // Scan all 8 sound driver channels (0x060DADE0, stride 0x40) for Boss BGM 0x8006
    for (int ch = 0; ch < 8; ch++) {
        if (Ram16(b, 0x060DADE0u + static_cast<uint32_t>(ch) * 0x40u) == 0x8006u) {
            return true;
        }
    }
    return false;
}

// Respawn in place, by Japhei, who made it for their own port (there the branch at 0x0600CAFC taken out; here a hook
// where it goes, which sets what it skips). From stage 3 on the game then goes on as it does in stages 1 and 2
bool g_respawn = false;

recomp::FeatureInfo RespawnFeature() {
    return {"respawn_in_place", spelunk::kModsPage, "Respawn in place",
            "From stage 3 on, a ship lost is replaced where it was lost and the stage goes on, as the game does in "
            "stages 1 and 2 and against the bosses; a continue too. Off: as the board, back to the start of the section. By "
            "Japhei.",
            0, {}};
}

// Touch movement 1:1. Player 1's ship steered by the player: in a stage, in the game, its object there and not lost
bool Steered(const Board &b) {
    using namespace sengekis;
    return Ram32(b, kInGame) == 1 && Ram32(b, kPlaying) == 1 && Ram32(b, kPlayersIn) == 1 && Ram16(b, kShipP1) != 0 &&
           RamS16(b, kShipP1 + 0x1C) > 0;
}
int32_t RamS32(const Board &b, uint32_t a) {
    return static_cast<int32_t>(Ram32(b, a));
}
// The camera's goal (0x060059E0), player 1's ship across at `across` (16.16)
int CameraGoal(const Board &b, int32_t across) {
    using namespace sengekis;
    const int camera = RamS32(b, kCamera);
    const bool one = Ram32(b, kPlayersIn) == 1, two = Ram32(b, kPlayersIn + 4) == 1;
    if (Ram32(b, kCameraSet)) {
        return one && two ? 0x9800 : RamS16(b, kShipP1 + 0x1C) > 0 ? 0x5000 : RamS16(b, kShipP2 + 0x1C) > 0 ? 0xD800 : camera;
    }
    if (one && two) {
        return ((across + RamS32(b, kShipP2 + kFieldAcross)) >> 1) >> 8;
    }
    return one ? across >> 8 : two ? RamS32(b, kShipP2 + kFieldAcross) >> 8 : camera;
}
// The camera a frame on (0x060064E6), and the view's whole pixels from it
int CameraStep(int camera, int goal) {
    using namespace sengekis;
    if (goal > camera) {
        return std::min(camera + std::min(((goal - camera) >> 2) + 1, kCameraMost), goal);
    }
    if (goal < camera) {
        return std::max(camera - std::min(((camera - goal) >> 2) + 1, kCameraMost), goal);
    }
    return camera;
}
int ViewWhole(int camera) {
    return (camera / 4) >> 8;
}
// Whether the camera is where kCamera says (the view its quarter, as the frame set it): the main loop's own, not some
// other use of its stack, before it is read or put
bool CameraThere(const Board &b) {
    using namespace sengekis;
    return ((RamS32(b, kCamera) / 4) << 8) == RamS32(b, kView);
}
// Player 1's ship's place exactly (Game::shipAt), in the board's picture (on its side: x 320 less down, y 240 less
// across): the field's place less the view's whole pixels as the next frame's camera will have them
bool ShipAt(const Board &b, float &x, float &y) {
    using namespace sengekis;
    if (!Steered(b)) {
        return false;
    }
    const int32_t across = RamS32(b, kShipP1 + kFieldAcross), down = RamS32(b, kShipP1 + kFieldDown);
    const int view = CameraThere(b) ? ViewWhole(CameraStep(RamS32(b, kCamera), CameraGoal(b, across))) : RamS32(b, kView) >> 16;
    x = 320.0f - static_cast<float>(down) / 65536.0f;
    y = 240.0f - (static_cast<float>(across) / 65536.0f - static_cast<float>(view));
    return true;
}
// Touch movement 1:1 (Game::moveShip): player 1's ship put where (x, y) is in the picture, within the steering's edges.
// The camera follows the ship a frame behind and a little at a time, so it is put as well: where it leaves the view's
// whole pixels as they will be once it has come to the ship, from this frame on (the ship's place is put by them), and
// from where the frame's step towards the place put keeps it there. The ship's place then is the one put and the
// game's own step in the frame (the stick held as the port holds it: towards a place further than a step, otherwise
// as the frame before)
bool MoveShip(Board &b, float &x, float &y, bool put) {
    using namespace sengekis;
    if (!Steered(b)) {
        return false;
    }
    const auto sign = [](int32_t n) { return (n > 0) - (n < 0); };
    const float acrossAsked = 240.0f - y;
    const int32_t down = std::clamp(static_cast<int32_t>(std::lround((320.0f - x) * 65536.0f)), kDownEdges[0] * 65536,
                                    (kDownEdges[1] + 1) * 65536 - 1);
    int32_t step = 0;
    if (put) {
        float nowX = 0, nowY = 0;
        ShipAt(b, nowX, nowY);
        const float least = static_cast<float>(kDiagonal) / 65536.0f - 0.5f;
        const auto way = [least](float asked, float now, int before) { return asked - now >= least ? 1 : now - asked >= least ? -1 : before; };
        const int acrossWay = way(acrossAsked, 240.0f - nowY, sign(RamS32(b, kShipP1 + kSpeedAcross)));
        const int downWay = way(static_cast<float>(down) / 65536.0f, 320.0f - nowX, sign(RamS32(b, kShipP1 + kSpeedDown)));
        step = acrossWay * (downWay ? kDiagonal : kStraight);
    }
    const auto acrossBy = [acrossAsked](int view) {
        return std::clamp(static_cast<int32_t>(std::lround((acrossAsked + static_cast<float>(view)) * 65536.0f)),
                          kAcrossEdges[0] * 65536, (kAcrossEdges[1] + 1) * 65536 - 1);
    };
    // (the view's whole pixels once the camera has come to the ship after the step: of those near, the one the place put
    // by them leads to; the nearest the view now, where two do)
    const int viewNow = RamS32(b, kView) >> 16;
    const bool there = CameraThere(b), set = !there || Ram32(b, kCameraSet) != 0;
    int view = viewNow;
    if (set) {
        view = there ? ViewWhole(CameraStep(RamS32(b, kCamera), CameraGoal(b, 0))) : viewNow;
    } else {
        const int guess = static_cast<int>(std::floor((acrossAsked + static_cast<float>(step) / 65536.0f) / 3.0f));
        bool found = false;
        for (int v = guess - 3; v <= guess + 3; v++) {
            if (ViewWhole(CameraGoal(b, acrossBy(v) + step)) == v && (!found || std::abs(v - viewNow) < std::abs(view - viewNow))) {
                view = v;
                found = true;
            }
        }
    }
    const int32_t across = acrossBy(view);
    x = 320.0f - static_cast<float>(down) / 65536.0f;
    y = 240.0f - (static_cast<float>(across) / 65536.0f - static_cast<float>(view));
    if (put) {
        if (!set) {
            // (the camera: at the ship after the step, or past it, away from the place put, as far as keeps the frame's
            // step towards that place within the view's pixel)
            const int start = CameraGoal(b, across), end = CameraGoal(b, across + step);
            const int away = end >= start ? 1 : -1;
            int camera = end;
            for (int c = end; ViewWhole(c) == view; c += away) {
                if (ViewWhole(CameraStep(c, start)) == view) {
                    camera = c;
                    break;
                }
            }
            WriteRam32(b, kCamera, static_cast<uint32_t>(camera));
        }
        WriteRam32(b, kShipP1 + kFieldAcross, static_cast<uint32_t>(across));
        WriteRam32(b, kShipP1 + kFieldDown, static_cast<uint32_t>(down));
        WriteRam16(b, kShipP1 + 4, static_cast<uint16_t>((across >> 16) - view));
        WriteRam16(b, kShipP1 + 6, static_cast<uint16_t>(down >> 16));
    }
    return true;
}
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        using namespace sengekis;
        shmup::Facts f;
        for (int i = 0; i < kStagesPerLoop * 2; i++) {
            f.stages.push_back("Stage " + std::to_string(i / kStagesPerLoop + 1) + "-" + std::to_string(i % kStagesPerLoop + 1));
        }
        f.scriptStage = kBeginStage;
        f.toStage = ToStage;
        f.shipState = kInGame;
        f.shipStateFlown = 1;
        f.ships = kShips;
        f.shipsBytes = 2;
        f.shipsKept = 2;
        f.bombs = kBombs;
        f.bombsHeld = 3;
        f.safeSwitch = SafeSwitch;
        f.bossOn = BossOn;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= (1u << HitBox::Shot);
        Game g = shmup::MakeGame(kCredits, f);
        // (the score by stage: from a game's start to its end; 0 all through the attract show)
        g.score = [](const Board &board) -> long long { return Ram32(board, kInGame) == 1 ? static_cast<long long>(Ram32(board, kScore1)) : -1; };
        g.stage = [](const Board &board) {
            const uint32_t stage = Ram32(board, kStage), loop = Ram32(board, kLoop);
            return Ram32(board, kInGame) == 1 && stage < kStagesPerLoop && loop < 2 ? static_cast<int>(loop * kStagesPerLoop + stage) : -1;
        };
        g.stageNames = f.stages;
        static const size_t respawnAt = g.features.size();
        g.features.push_back(RespawnFeature());
        static void (*const shared)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            g_respawn = respawnAt < values.size() && values[respawnAt] != 0;
            shared(board, values);
        };
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            board.cpu.SetNativeCall(kSectionStage, [](SH3 &, void *context) {
                Board &b = *static_cast<Board *>(context);
                if (g_respawn && Ram32(b, kPlaying) == 0) {
                    WriteRam32(b, kPlaying, 1);
                }
                return false; // (the game's own code goes on)
            }, &board);
        };
        g.moveShip = MoveShip;
        g.shipAt = ShipAt;
        return g;
    }();
    return game;
}

bool BossOn(const Board &b) {
    // Scan all 8 sound driver channels (0x060DADE0, stride 0x40) for Boss BGM 0x8006
    for (int ch = 0; ch < 8; ch++) {
        if (Ram16(b, 0x060DADE0u + static_cast<uint32_t>(ch) * 0x40u) == 0x8006u) {
            return true;
        }
    }
    return false;
}
} // namespace spelunk

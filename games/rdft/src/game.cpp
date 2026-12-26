// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Raiden Fighters: the game's own features (free play and the training features, from its facts: runtime/shmup.h).
#include "../../../runtime/shmup.h"
#include "rdft.h"

#include <algorithm>
#include <cmath>

namespace spelunk {

namespace {
    using namespace rdft;

    uint8_t Byte(const Board &board, uint32_t address) {
        return board.ram[address & (board.ram.size() - 1)];
    }
    uint16_t Word(const Board &board, uint32_t address) {
        return static_cast<uint16_t>(Byte(board, address) | Byte(board, address + 1) << 8);
    }
    int16_t Signed(const Board &board, uint32_t address) {
        return static_cast<int16_t>(Word(board, address));
    }
    uint32_t Dword(const Board &board, uint32_t address) {
        return Word(board, address) | static_cast<uint32_t>(Word(board, address + 2)) << 16;
    }
    // An object's place in the work RAM (the first 0x3B000 bytes hold them: the pointers are checked)
    bool IsObject(uint32_t at) {
        return at >= 0x1000 && at + 0x150 <= 0x3B000;
    }

    // --- Free play: the game's own setting (the test mode's FREE PLAY), held in its flags byte in RAM ---
    // Put on by the feature, and given back from the battery RAM (the game's copy, which the test mode keeps) when the
    // feature is turned off; with it off the byte is the game's, so that the test mode can still change it
    bool g_freePlayWas = false;
    void FreePlay(Board &board, bool on) {
        if (board.frame < 10) {
            return; // (the game has not made its settings yet: 0x201AB6, at the second frame)
        }
        uint8_t &flags = board.ram[kFlags];
        if (on) {
            flags |= kFreePlayBit;
        } else if (g_freePlayWas) {
            flags = static_cast<uint8_t>((flags & ~kFreePlayBit) | (board.Nvram()[kFlags - kSettings] & kFreePlayBit));
        }
        g_freePlayWas = on;
    }

    // --- A game begun at a later stage ---
    // At kNewGame the stage is chosen from where it will be played in the order: the stage's place and the loop are put
    // as the game itself would have them, and the stage's number as 0x205789 makes it from them
    bool ToStage(Board &board, int stage) {
        const int index = stage % kStagesPerLoop, loop = stage / kStagesPerLoop;
        const uint32_t row = board.ram[kChoice] & 7;
        const uint32_t order = kStageOrder - 0x200000 + row * 8 + static_cast<uint32_t>(index);
        board.ram[kStageIndex] = static_cast<uint8_t>(index);
        board.ram[kLoop] = static_cast<uint8_t>(loop);
        board.ram[kStageId] = board.program[order];
        return true;
    }

    // --- Out of harm ---
    // The ship (while its routine is the flying one) put in group 1, the group a ship just born is in: only pick-ups
    // touch it. Put back in group 2 when the feature is turned off (only a ship we put there is in group 1 with the
    // flying routine: the game's own safe time is another routine's)
    void OutOfHarm(Board &board, bool on) {
        for (uint32_t player = 0; player < 2; player++) {
            const uint32_t record = kPlayer1 + player * kPlayerSize;
            if (Byte(board, record) != 2) {
                continue;
            }
            const uint32_t ship = Dword(board, record + kShipObjectOffset);
            if (!IsObject(ship) || Dword(board, ship) != kShipFlying) {
                continue;
            }
            uint8_t &group = board.ram[ship + kObjectGroup];
            if (on && group == 2) {
                group = 1;
            } else if (!on && group == 1) {
                group = 2;
            }
        }
    }

    // --- The hit boxes ---
    // The game's lists of what can be hit, as each frame leaves them (the groups are in rdft.h); the boxes' places are
    // the game's (x across its 240, y along its 320 plus the scroll), which on the board's raw 320 x 240 picture are
    // x along (the game's y less the scroll) and y down (the game's x less the scroll's)
    constexpr uint32_t kLists[10] = {0, 0x29D44, 0x29D4C, 0x29D54, 0x2A3B4, 0x2A54C, 0x2A80C, 0x2A9B4, 0x2AACC, 0x2AB44};
    void HitBoxes(const Board &board, std::vector<HitBox> &out) {
        const int scrollX = Signed(board, kScrollX), scrollY = Signed(board, kScrollY);
        for (uint32_t group = 1; group <= 9; group++) {
            if (group == 8) {
                continue; // (pick-ups)
            }
            const uint32_t count = std::min<uint32_t>(Word(board, kGroupCounts + group * 2), 255);
            for (uint32_t i = 1; i <= count; i++) {
                const uint32_t object = Dword(board, kLists[group] + i * 4);
                if (!IsObject(object)) {
                    continue;
                }
                const int left = Signed(board, object + 0x24), top = Signed(board, object + 0x26);
                const int right = Signed(board, object + 0x28), bottom = Signed(board, object + 0x2A);
                HitBox::Kind kind;
                switch (group) {
                case 1: // (a ship born just now: only counted if it is a player's)
                    if (object != Dword(board, kPlayer1 + kShipObjectOffset) &&
                        object != Dword(board, kPlayer1 + kPlayerSize + kShipObjectOffset)) {
                        continue;
                    }
                    kind = HitBox::Ship;
                    break;
                case 2: kind = HitBox::Ship; break;
                case 3:
                case 4:
                case 9: kind = HitBox::Shot; break;
                case 5:
                case 7:
                    if (Dword(board, object + 0x2C) < 1) {
                        continue;
                    }
                    kind = group == 7 || (right - left <= 4 && bottom - top <= 4) ? HitBox::Bullet : HitBox::Body;
                    break;
                default: // (6)
                    if (Dword(board, object + 0x2C) < 1) {
                        continue;
                    }
                    kind = HitBox::Ground;
                    break;
                }
                out.push_back({static_cast<float>(top - scrollY), static_cast<float>(left - scrollX),
                               static_cast<float>(bottom + 1 - scrollY), static_cast<float>(right + 1 - scrollX), kind});
            }
        }
    }
    // --- Touch movement 1:1 ---
    int32_t Long(const Board &board, uint32_t address) {
        return static_cast<int32_t>(Dword(board, address));
    }
    void PutLong(Board &board, uint32_t address, int32_t value) {
        for (uint32_t i = 0; i < 4; i++) {
            board.ram[(address + i) & (board.ram.size() - 1)] = static_cast<uint8_t>(static_cast<uint32_t>(value) >> (8 * i));
        }
    }
    // Player 1's ship steered by the player: in a game (not the attract show's), player 1 alone in (with both, the camera
    // follows their middle), the stick steering its ship, the camera there
    uint32_t SteeredShip(const Board &board) {
        if (Byte(board, kDemonstration) != 0 || Byte(board, kPlayer1) != 2 || Byte(board, kPlayer1 + kPlayerSize) == 2 ||
            Byte(board, kCamera + kCameraDrawn) != 1) {
            return 0;
        }
        const uint32_t ship = Dword(board, kPlayer1 + kShipObjectOffset);
        return IsObject(ship) && Dword(board, ship + kShipControl) == kShipSteered ? ship : 0;
    }
    // Whether the camera follows the players across: its routine of the moment calls kFollowing first
    bool Following(const Board &board) {
        const uint32_t at = Dword(board, kCamera + kCameraRoutine) - 0x200000;
        if (at + 5 > board.program.size() || board.program[at] != 0xE8) {
            return false;
        }
        uint32_t by = 0;
        for (uint32_t i = 0; i < 4; i++) {
            by |= static_cast<uint32_t>(board.program[at + 1 + i]) << (8 * i);
        }
        return at + 0x200000 + 5 + by == kFollowing;
    }
    // Player 1's ship's place (Game::shipAt), in the board's picture (on its side: x along, y across)
    bool ShipAt(const Board &board, float &x, float &y) {
        const uint32_t ship = SteeredShip(board);
        if (!ship) {
            return false;
        }
        x = static_cast<float>(Long(board, ship + kShipAlong)) / 65536.0f - static_cast<float>(Signed(board, kCamera + kCameraAlong));
        y = static_cast<float>(Long(board, ship + kShipAcross)) / 65536.0f - static_cast<float>(Long(board, kCamera + kCameraAcross) >> 16);
        return true;
    }
    // The camera's step across as the game keeps it (kCameraWent), where 1:1 has put it since: from where it was drawn last
    // (kScrollX), the way it was put counted in, so that the backgrounds that go by that step go with it. Told by the
    // board's own RAM: a frame run unseen and taken back changes nothing
    constexpr uint64_t kNever = ~uint64_t(0), kLateMost = 8; // (the game's own frame can take a few of the board's)
    uint64_t g_cameraPutIn = kNever;
    void CameraWent(I386 &cpu, void *context) {
        const Board &board = *static_cast<const Board *>(context);
        if (g_cameraPutIn != kNever && board.frame <= g_cameraPutIn + kLateMost && g_cameraPutIn <= board.frame + kLateMost &&
            cpu.Reg(I386::EBP) == kCamera) {
            const uint16_t went = static_cast<uint16_t>(Word(board, kCamera + kCameraAcross + 2) - Word(board, kScrollX));
            cpu.SetReg(I386::EAX, (cpu.Reg(I386::EAX) & 0xFFFF0000u) | went);
        }
    }
    // Touch movement 1:1 (Game::moveShip): player 1's ship put where (x, y) is in the picture, within the steering's
    // edges. While the camera follows, it is put as well, the ship by it: as far along its way as the ship's place
    // after the frame's step is along its own (as the stick keeps them; the stick held as the port holds it: towards a
    // place further than a step, otherwise as the frame before). The camera takes its step by the stick a frame late
    // (it moves before the stick is read): it is put a step back from there by the stick as the frame before left it,
    // and where a step more by this frame's stick, which it takes the frame after (with the finger held still, the
    // port puts nothing then), leaves its whole pixels as they are
    bool MoveShip(Board &board, float &x, float &y, bool put) {
        const uint32_t ship = SteeredShip(board);
        if (!ship) {
            return false;
        }
        const auto fixed = [](float f) { return static_cast<int32_t>(std::lround(f * 65536.0f)); };
        const int left = static_cast<int>(Dword(board, kCameraEdges[0])), right = static_cast<int>(Dword(board, kCameraEdges[1]));
        const float along = std::clamp(x, static_cast<float>(kAlongEdges[0]), static_cast<float>(kAlongEdges[1]));
        const float across = std::clamp(y, static_cast<float>(kFieldEdges[0]), static_cast<float>(kFieldEdges[0] + kPictureAcross));
        const auto ways = [&](uint32_t stick) { return (stick & kStickRight) ? 1 : (stick & kStickLeft) ? -1 : 0; };
        const int late = ways(Dword(board, kPlayer1 + kStickOffset));
        const int32_t cameraStep = Long(board, kCamera + kCameraStep);
        int32_t camera = Long(board, kCamera + kCameraAcross), after = camera;
        if (late < 0) {
            after = (after - cameraStep) >> 16 < left ? left * 65536 : after - cameraStep;
        } else if (late > 0) {
            after = (after + cameraStep) >> 16 > right ? right * 65536 : after + cameraStep;
        }
        if (put && Following(board) && right > left) {
            float nowX = 0, nowY = 0;
            ShipAt(board, nowX, nowY);
            const float step = static_cast<float>(Long(board, ship + kShipStepAcross)) / 65536.0f, least = step - 0.5f;
            const int way = across - nowY >= least ? 1 : nowY - across >= least ? -1 : late;
            const float to = std::clamp(across + step * static_cast<float>(way), static_cast<float>(kFieldEdges[0]),
                                        static_cast<float>(kFieldEdges[0] + kPictureAcross));
            const int32_t rest = std::clamp(fixed(static_cast<float>(left) + (to - static_cast<float>(kFieldEdges[0])) *
                                                                                   static_cast<float>(right - left) / kPictureAcross),
                                            left * 65536, right * 65536);
            after = (rest & ~0xFFFF) | (way > 0 ? 0 : way < 0 ? 0xFFFF : rest & 0xFFFF);
            camera = after - cameraStep * late;
        }
        const int32_t shipAcross = fixed(across) + (after >> 16) * 65536;
        const int32_t shipAlong = fixed(along) + Signed(board, kCamera + kCameraAlong) * 65536;
        x = along;
        y = static_cast<float>(shipAcross) / 65536.0f - static_cast<float>(after >> 16);
        if (put) {
            if (camera != Long(board, kCamera + kCameraAcross)) {
                PutLong(board, kCamera + kCameraAcross, camera);
                g_cameraPutIn = board.frame;
            }
            PutLong(board, ship + kShipAcross, shipAcross);
            PutLong(board, ship + kShipAlong, shipAlong);
        }
        return true;
    }
} // namespace

const Game &ThisGame() {
    static const Game game = [] {
        shmup::Facts f;
        for (int loop = 1; loop <= 2; loop++) {
            for (int stage = 1; stage <= kStagesPerLoop; stage++) {
                f.stages.push_back(loop == 1 ? "Stage " + std::to_string(stage)
                                             : "2nd loop, stage " + std::to_string(stage));
            }
        }
        f.scriptStage = shmup::HookAt(kNewGame);
        f.toStage = ToStage;
        f.shipFlown = [](const Board &board) { return Byte(board, kPlayer1) == 2; };
        f.bossOn = [](const Board &board) { return Byte(board, kMusic) == kBossMusic1 || Byte(board, kMusic) == kBossMusic2; };
        f.ships = kPlayer1 + kShipsOffset;
        f.shipsBytes = 1;
        f.shipsKept = 2; // (the count has the ship flown in it: the game ends as it goes to 0)
        f.bombs = kPlayer1 + kBombsOffset;
        f.bombsHeld = 2;
        f.safeSwitch = OutOfHarm;
        f.hitTest = kCollisions;
        f.hitBoxes = HitBoxes;
        f.hitKinds |= 1u << HitBox::Ground | 1u << HitBox::Shot;
        Game g = shmup::MakeGame(0, f);
        // (the score by stage: player 1 in a game or its continue, while the attract show's steps are not running: its
        // demonstrations score in the same record)
        static constexpr auto playing = [](const Board &board) {
            const uint8_t state = Byte(board, kPlayer1);
            return Byte(board, kAttractStep) == 0 && (state == 1 || state == 2);
        };
        g.score = [](const Board &board) -> long long {
            const uint32_t at = kPlayer1 + kScoreOffset;
            const uint32_t score = static_cast<uint32_t>(Byte(board, at)) | static_cast<uint32_t>(Byte(board, at + 1)) << 8 |
                                   static_cast<uint32_t>(Byte(board, at + 2)) << 16 | static_cast<uint32_t>(Byte(board, at + 3)) << 24;
            return playing(board) ? static_cast<long long>(score) : -1;
        };
        g.stage = [](const Board &board) {
            const int stage = Byte(board, kStageIndex), loop = Byte(board, kLoop);
            return playing(board) && stage < kStagesPerLoop && loop < 2 ? loop * kStagesPerLoop + stage : -1;
        };
        g.stageNames = f.stages;
        static void (*const before)(Board &, const std::vector<int> &) = g.beforeFrame;
        g.beforeFrame = [](Board &board, const std::vector<int> &values) {
            before(board, values);
            FreePlay(board, values[0] != 0);
        };
        static void (*const install)(Board &) = g.start;
        g.start = [](Board &board) {
            install(board);
            board.cpu.SetHook(kCameraWent, CameraWent, &board);
        };
        g.moveShip = MoveShip;
        g.shipKept = [](Archive &ar) { ar.Pod(g_cameraPutIn); };
        g.shipAt = ShipAt;
        return g;
    }();
    return game;
}

} // namespace spelunk

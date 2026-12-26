// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seibu Kaihatsu's two-V30 board, as Raiden (1990) has it: two NEC V30s at 10 MHz, the main one with the game's work RAM,
// the sprites and the text, the sub one with the two scrolling layers and the colours, 4 KB of RAM between them; and a
// Z80 with a YM3812 and an OKI M6295 for sound (machine/seibuv30_sound.h), which also reads the coins. The picture is
// 256 x 224, on a monitor on its side.
//
//   the main CPU                                      the sub CPU
//   00000  work RAM (28 KB)                           00000  work RAM (8 KB)
//   07000  the sprites (4 KB)                         02000  the back layer, 02800 the front one (2 KB each)
//   08000  the shared RAM (4 KB)                      03000  the colours (2,048 of 12 bits)
//   0A000  the sound link                             04000  the shared RAM
//   0C000  the text layer (2 KB, write only)          C0000  the program (256 KB)
//   0E000  the players' controls, the switches,
//          the layers' switches
//   0F000  the layers' places (write only)
//   A0000  the program (384 KB)
//
// The memory map, the switches and the layers are as MAME's raiden.cpp has them (BSD-3-Clause; Oliver Bergmann, Bryan
// McPhail, Randy Mongenel). The frame's times are those of rmonic79's Arcade-Raiden_MiSTer (the facts only), which the
// board's measured 59.60 Hz agrees with. docs/SEIBUV30.md.
#pragma once

#include "inputs.h"
#include "scene_tap.h"
#include "seibuv30_sound.h"
#include "v30.h"

#include <cstring>
#include <vector>

namespace spelunk {

class Archive;

class SeibuV30 {
public:
    static constexpr int kWidth = 256, kHeight = 224;

    SeibuV30();
    SeibuV30(const SeibuV30 &) = delete;
    SeibuV30 &operator=(const SeibuV30 &) = delete;

    // --- the two CPUs' sides of the board ---
    struct MainBus : V30Bus {
        SeibuV30 &board;
        explicit MainBus(SeibuV30 &board)
            : board(board) {}
        uint8_t Read8(uint32_t address) override;
        uint16_t Read16(uint32_t address) override;
        void Write8(uint32_t address, uint8_t value) override;
        void Write16(uint32_t address, uint16_t value) override;
        uint8_t Fetch8(uint32_t address) override;
        uint8_t InterruptAck() override;
    } mainBus{*this};
    struct SubBus : V30Bus {
        SeibuV30 &board;
        explicit SubBus(SeibuV30 &board)
            : board(board) {}
        uint8_t Read8(uint32_t address) override;
        uint16_t Read16(uint32_t address) override;
        void Write8(uint32_t address, uint8_t value) override;
        void Write16(uint32_t address, uint16_t value) override;
        uint8_t Fetch8(uint32_t address) override;
        uint8_t InterruptAck() override;
    } subBus{*this};
    V30 cpu{mainBus}; // the main one
    V30 sub{subBus};
    SeibuV30Sound sound;

    // The set (runtime/romset_seibuv30.cpp fills these, then Reset)
    std::vector<uint8_t> program, subProgram; // 384 KB from A0000 and 256 KB from C0000, unscrambled, low byte first
    // One byte a pixel: 8 x 8 (text) and 16 x 16
    std::vector<uint8_t> text, back, front, sprites;

    // All the board's RAM but the sound's, low byte first: the main CPU's first 36 KB where it sees them (work RAM, the
    // sprites, the shared RAM), then the sub CPU's first 16 KB from kSub (work RAM, the layers, the colours), then the text
    // and the layers' places
    static constexpr uint32_t kSprites = 0x7000, kShared = 0x8000, kSub = 0xA000, kBack = kSub + 0x2000, kFront = kSub + 0x2800,
                              kColours = kSub + 0x3000, kText = 0xE000, kPlaces = 0xF000;
    std::vector<uint8_t> ram;

    void Reset();

    uint32_t inputs[2] = {0, 0};
    uint32_t system = 0;
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;
    // The DIP switches as the port reads them (0: on): SW1 in the low byte, SW2 in the high one
    uint16_t dips[1] = {0xFFFF};
    // Switches a feature turns on as the game reads them, the settings left as they are: these bits read as 0. Set before
    // each frame by the game's features, and so not kept with the state
    uint16_t dipsOn[1] = {0};

    // One frame of the board's time, from one vertical blank's start to the next: 262 lines of 320 pixels at 5 MHz, 38
    // lines of it the blank. As the blank starts both CPUs have their interrupt, and the sprites are copied for the
    // picture. The layers are drawn a line at a time from what their RAM holds as the beam gets there.
    void RunFrame();
    static constexpr unsigned kCpuHz = 10000000, kLines = 262, kLineCycles = 640, kBlankLines = 38;
    static constexpr uint64_t kFrameCycles = uint64_t{kLines} * kLineCycles; // 167,680: 59.637 Hz
    static constexpr uint64_t kFrameNanoseconds = kFrameCycles * 100;
    static constexpr unsigned kSoundSteps = 32;
    uint64_t frame = 0;
    // Frames in which the game wrote to the sprites (its own speed: one a frame when it keeps up)
    uint32_t pictures = 0;

    // The picture on show: 256 x 224, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const {
        std::memcpy(out, m_picture.data(), m_picture.size() * 4);
    }
    void Redraw(); // (from the RAM as it is now)
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    // One frame less (Input latency): the sprites as the game leaves them this frame shown in this frame's picture, not
    // the next one's; nothing the game sees changed
    bool oneFrameLess = false;
    std::vector<int16_t> &SoundOut() {
        return sound.out;
    }

    uint64_t StateHash() const;
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    static constexpr int kKept = 4;
    void KeepNow(bool exact = false, int which = 0);
    void PutBack(int which = 0);
    struct Aside {
        std::vector<uint8_t> state;
        std::vector<uint32_t> picture;
    };
    void SetAside(Aside &to);
    void Trade(Aside &with, bool hold);

    // (for the tools: writes to `ram` in lo..hi printed, SPELUNK_WATCH)
    uint32_t watchLo = 1, watchHi = 0;

private:
    std::vector<uint8_t> m_shown; // the sprites the picture is drawn from (4 KB)
    uint8_t m_control = 0;        // the layers off (bits 0 to 3) and the picture turned over (bit 6)
    bool m_spritesWritten = false;
    bool m_subRuns = false; // (the sub CPU being caught up, from within the main one's access)
    std::vector<uint32_t> m_picture;
    std::vector<uint8_t> m_kept[kKept], m_traded;
    int m_lines = 0; // of the picture drawn so far

    static uint64_t FrameStart(uint64_t frame) {
        return frame * kFrameCycles;
    }
    void SubTo(uint64_t time);
    uint8_t Controls(int player);
    uint8_t MainRead(uint32_t address);
    void MainWrite(uint32_t address, uint8_t value);
    // A write to `ram` at `at`, by the CPU whose time is `time`
    void Store(uint32_t at, uint8_t value, uint64_t time);
    void BeamTo(uint64_t time); // what the beam has passed by then drawn, before what it shows changes
    // (seibuv30_video.cpp)
    void DrawLinesTo(int line);
    void DrawLine(int y, const uint8_t *list);
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void ComposeLine(int y, const uint8_t *list);
    uint16_t Word(uint32_t at) const {
        return static_cast<uint16_t>(ram[at] | ram[at + 1] << 8);
    }
};

} // namespace spelunk

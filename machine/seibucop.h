// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seibu Kaihatsu's board of 1993 and 1994, as Raiden II has it: one NEC V30 at 16 MHz with 128 KB of RAM; Seibu's
// "COP" (in the SEI1000), which the program has move its objects, turn and aim them, test them against each other, fade the
// colours and copy the picture's memory; three layers of 16 x 16 tiles, a text layer, and the SEI252's sprites, scrambled in
// their ROMs; and a Z80 with a YM2151 and two OKI M6295s (machine/seibuv30_sound.h). The picture is 320 x 240, on a monitor
// on its side.
//
//   00000  work RAM, but for                     0C000  the sprites (4 KB)
//   00400  the registers (1 KB): the COP's,      0D000  the layers as the game writes them: back, front, middle
//          the picture's, the sound link,               (2 KB each) and text (4 KB)
//          the controls and switches             0F800  the stack
//   10000  work RAM, the last 4 KB the colours   20000  the program: a bank of 128 KB, then from 40000 as in the ROM
//
// Raiden DX's (`dx`) has 2 MB of program: the first as above but banked only from 20000 to 2FFFF, by 64 KB of the second, by
// the register that picks the front layer's tiles too (0470). Two of the picture's registers change places on it (0610 to 061F
// and 0620 to 062F), and each player has a third button.
//
// The layers and the colours the picture is made of are copies the COP makes when told to, as the sprites are the SEI252's.
//
// The memory map and the registers are as MAME's raiden2.cpp and seibu_crtc.cpp have them, and what the COP does as
// seibucop.cpp has worked it out (Olivier Galibert, Angelo Salese, David Haywood, Tomasz Slanina: THIRD_PARTY_NOTICES.md).
// docs/SEIBUCOP.md.
#pragma once

#include "inputs.h"
#include "scene_tap.h"
#include "seibuv30_sound.h"
#include "v30.h"

#include <cstring>
#include <vector>

namespace spelunk {

class Archive;

class SeibuCop : V30Bus {
public:
    static constexpr int kWidth = 320, kHeight = 240;

    SeibuCop();
    SeibuCop(const SeibuCop &) = delete;
    SeibuCop &operator=(const SeibuCop &) = delete;

    V30 cpu{*this};
    SeibuV30Sound sound{SeibuV30Sound::Kind::Ym2151};

    // The set (runtime/romset_seibucop.cpp fills these, then Reset)
    std::vector<uint8_t> program; // 1 MB (2 on Raiden DX's), low byte first
    bool dx = false;              // Raiden DX's board
    // One byte a pixel: 8 x 8 (text) and 16 x 16
    std::vector<uint8_t> text, tiles, sprites;

    static constexpr uint32_t kRegisters = 0x400, kSprites = 0xC000, kLayers = 0xD000, kColours = 0x1F000;
    std::vector<uint8_t> ram; // (128 KB; the registers' part holds what was last written to each)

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

    // One frame of the board's time, from one vertical blank's start to the next. The board's syncs were measured at
    // 55.4859 Hz and 15.5586 kHz: lines of 514 dots at 8 MHz, 280 and a half of them, are 55.4875 Hz. As the blank starts
    // the CPU has its interrupt.
    void RunFrame();
    static constexpr unsigned kCpuHz = 16000000, kLineCycles = 1028;
    static constexpr uint64_t kFrameCycles = 288354, kBlankCycles = kFrameCycles - uint64_t{kHeight} * kLineCycles;
    static constexpr uint64_t kFrameNanoseconds = kFrameCycles * 125 / 2;
    static constexpr unsigned kSoundSteps = 32;
    uint64_t frame = 0;
    // Frames in which the game gave the sprite chip a list (its own speed: one a frame when it keeps up)
    uint32_t pictures = 0;

    // The picture on show: 320 x 240, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const {
        std::memcpy(out, m_picture.data(), m_picture.size() * 4);
    }
    void Redraw();
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    bool oneFrameLess = false; // (not offered on this board)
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

    // (for the tools: writes to `ram` in lo..hi printed, SPELUNK_WATCH; COP commands of a number never seen, counted)
    uint32_t watchLo = 1, watchHi = 0;
    uint32_t unknownCommands = 0;
    bool randomByFrame = false; // (the COP's random numbers the same all through a frame: for tools/reference/raiden2)

private:
    std::vector<uint8_t> m_shown;   // the sprite chip's copy (4 KB)
    std::vector<uint8_t> m_layers;  // the COP's copy of the layers (10 KB)
    std::vector<uint8_t> m_colours; // and of the colours (4 KB)
    struct Cop {
        uint16_t dmaSource[0x200], dmaTo[0x200], dmaSize[0x200]; // (one for each mode)
        // A thing's place (three axes) and its box
        struct Thing {
            int16_t place[3], low[3], high[3];
            uint16_t turned; // (the axes its box is turned over on)
        } things[2];
        uint16_t apart[3]; // the two places' differences
        uint16_t miss;     // a bit for each axis they are apart on
        uint16_t status, angle, distance;
        uint16_t spriteTo; // where the next sprite's words go
    } m_cop;
    struct Picked { // the tile banks
        uint8_t back, middle, front, program;
    } m_bank;
    std::vector<uint32_t> m_picture;
    std::vector<uint8_t> m_kept[kKept], m_traded;
    int m_lines = 0; // of the picture drawn so far

    const uint8_t &Rom(uint32_t address) const { // (from 20000)
        if (dx) {
            return program[address >= 0x30000 ? address : 0x100000 + m_bank.program * 0x10000u + (address & 0xFFFF)];
        }
        return program[address >= 0x40000 ? address : address - (m_bank.program ? 0x20000 : 0)];
    }
    uint16_t Crtc(uint32_t offset) const { // (from 0600; bits 4 and 5 of the place change over)
        return Word(0x600 + (dx ? (offset & 0x0F) | (offset & 0x10) << 1 | (offset & 0x20) >> 1 : offset));
    }
    static uint64_t FrameStart(uint64_t frame) {
        return frame * kFrameCycles;
    }
    void BeamTo(uint64_t time);
    uint8_t Read8(uint32_t address) override;
    uint16_t Read16(uint32_t address) override;
    void Write8(uint32_t address, uint8_t value) override;
    void Write16(uint32_t address, uint16_t value) override;
    uint8_t Fetch8(uint32_t address) override;
    uint8_t InterruptAck() override;
    void Store(uint32_t at, uint8_t value);
    uint16_t Register(uint32_t address);
    void Written(uint32_t address, bool low, bool high); // a register (its word's address), by which of its bytes
    uint16_t Controls();
    uint16_t Word(uint32_t at) const {
        return static_cast<uint16_t>(ram[at] | ram[at + 1] << 8);
    }
    // (seibucop_ops.cpp: the COP; its reads and writes are the board's)
    uint32_t CopRegister(int n) const {
        return static_cast<uint32_t>(Word(0x4A0 + n * 2) << 16 | Word(0x4C0 + n * 2));
    }
    uint32_t Long(uint32_t at) {
        return Read16(at) | static_cast<uint32_t>(Read16(at + 2)) << 16;
    }
    void PutLong(uint32_t at, uint32_t value) {
        Write16(at, static_cast<uint16_t>(value));
        Write16(at + 2, static_cast<uint16_t>(value >> 16));
    }
    void Command(unsigned slot, uint16_t command);
    void Aim(uint32_t from, uint32_t to, bool put);
    void Turn(uint32_t thing);
    void TakePlace(int which, uint32_t thing, bool turns);
    void TakeBox(int which, uint32_t box, bool threeAxes);
    void Copy();
    void Fade();
    void Sort(unsigned count);
    void PutSprite(uint32_t thing);
    uint8_t Digit(unsigned which) const;
    // (seibucop_video.cpp)
    void DrawLinesTo(int line);
    void DrawLine(int y);
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void ComposeLine(int y);
};

} // namespace spelunk

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Psikyo's first boards (1993 to 1996), before its SH-2 ones (machine/psikyosh.h): a 68EC020 at 16 MHz (machine/m68k.h,
// M68K::is020) with 128 KB of work RAM, two tile layers and zooming sprites, and a Z80 with a Yamaha chip for sound
// (machine/psikyo_sound.h). game.cfg's `board` says which:
//
//   sh201b  Samurai Aces      the coins at C00008, no tile banks
//   sh302c  Gunbird           the coins in the players' word, a tile bank bit in each layer's control word
//   sh404   Strikers 1945, Tengai   as SH302C, with a PIC that holds the tile banks and (Strikers 1945) a table the
//                             game's code needs. What it answers is written here as MAME has it: the PIC is not run
//
//   000000  the program (1 MB)               400000  the sprites (8 KB), copied by the board at each blank
//   600000  the palette (4,096 colours)      800000, 802000  the two layers' tiles (8 KB each)
//   804000  RAM (16 KB), the layers' scrolls and control words at its start
//   C00000  the players   C00004  the DIP switches and the region jumpers   C00008  SH201B's coins
//   C00006 to C0000B  SH404's PIC   C00011 or C00013  the sound latch       FE0000  work RAM (128 KB)
//
// The memory map, the video, the PIC's answers and the frame's timing are as MAME's psikyo.cpp and psikyo_v.cpp describe
// them (BSD-3-Clause; Luca Elia, Olivier Galibert, Paul Priest): see THIRD_PARTY_NOTICES.md.
#pragma once

#include "inputs.h"
#include "scene_tap.h"
#include "m68k.h"
#include "psikyo_sound.h"

#include <cstring>
#include <string>
#include <vector>

namespace spelunk {

class Archive;

class Psikyo : public M68KBus {
public:
    static constexpr int kWidth = 320, kHeight = 224;

    Psikyo();

    M68K cpu;
    PsikyoSound sound;
    std::vector<uint8_t> ram;     // 128 KB, big-endian as the board holds it
    std::vector<uint8_t> program; // as the CPU sees it (big-endian)
    std::vector<uint8_t> sprites, tiles; // 16 x 16, two pixels a byte, the left one in the high half
    std::vector<uint16_t> spriteTable;   // the sprites' tile numbers looked up
    // The switches as the CPU reads them (0: on): SW1 in the high byte and SW2 in the low; then the region jumpers
    uint16_t dips[2] = {0xFFFF, 0xFFFF};
    std::vector<int16_t> &SoundOut() {
        return sound.out;
    }

    // Sets the board up as game.cfg's `board` names it; false if there is no such board. `table`: the PIC's
    bool SetBoard(const std::string &name, const std::vector<uint8_t> &table);
    M68K::Mode mode = M68K::Mode::Interpreter;
    // After the set is loaded: starts the CPU at the program's reset vector
    void Reset();

    // What is held: each player's stick and buttons, and the coin, start and service switches
    uint32_t inputs[2] = {0, 0};
    uint32_t system = 0;
    uint32_t systemHeld = 0;
    uint32_t featureWords[4] = {};
    // Called when the game reads the players' port (the port's frontend polls the host's devices then)
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;

    // One frame of the board's time: 262 lines of 456 pixels at 7.15909 MHz (59.92 Hz), from one vertical blank's start
    // to the next, 38 lines of it the blank. At its start the board copies the sprites the game has written, to be drawn
    // in the next picture, and raises the CPU's interrupt (level 4). The picture is made as the next blank begins, from
    // the layers as they are then.
    void RunFrame();
    static constexpr uint64_t kCpuHz = 16000000;
    static constexpr unsigned kLines = 262, kLinePixels = 456, kBlankLines = 38;
    static constexpr uint64_t kTwicePixelHz = 14318181;
    static constexpr uint64_t kFrameNanoseconds = uint64_t{kLines} * kLinePixels * 2 * 1000000000 / kTwicePixelHz; // 16,688,154
    // The CPU's cycle at which a frame begins (267,010.45 cycles a frame: counted from the first, so that none is lost)
    static uint64_t FrameStart(uint64_t frame) {
        constexpr uint64_t kTimes = uint64_t{kLines} * kLinePixels * 2 * kCpuHz;
        return frame * (kTimes / kTwicePixelHz) + frame * (kTimes % kTwicePixelHz) / kTwicePixelHz;
    }
    bool InBlank(uint64_t at) const {
        return (at - FrameStart(frame)) * kTwicePixelHz < uint64_t{kBlankLines} * kLinePixels * 2 * kCpuHz;
    }
    // (the sound side brought up to the CPU's time this often in a frame, besides when the CPU writes to it)
    static constexpr unsigned kSoundSteps = 64;
    uint64_t frame = 0;
    // Frames in which the game wrote a new sprite list (its own speed: one a frame when it keeps up)
    uint32_t pictures = 0;
    bool spritesWritten = false;
    // The picture on show: 320 x 224, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const {
        std::memcpy(out, m_picture.data(), m_picture.size() * 4);
    }
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    // One frame less (Input latency): the sprites copied as the frame ends, just before the picture, not as it begins:
    // the ones the game has just written shown a frame sooner, nothing the game sees changed
    bool oneFrameLess = false;

    // A hash of what the game can see, for comparing runs
    uint64_t StateHash() const;
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    void Redraw(); // (psikyo_video.cpp)
    void KeepNow(bool exact = false, int which = 0);
    void PutBack(int which = 0);
    struct Aside {
        std::vector<uint8_t> state;
        std::vector<uint32_t> picture;
    };
    void SetAside(Aside &to);
    void Trade(Aside &with, bool hold);

    // M68KBus
    uint8_t Read8(uint32_t address) override;
    uint16_t Read16(uint32_t address) override;
    void Write8(uint32_t address, uint8_t value) override;
    void Write16(uint32_t address, uint16_t value) override;
    uint16_t Fetch16(uint32_t address) override;
    bool IsMemory(uint32_t address) const override {
        return (address & 0xF00000) != 0xC00000;
    }

private:
    enum class Kind { Sh201b, Sh302c, Sh404 } m_kind = Kind::Sh302c;
    // The video's memory, as bytes in the CPU's order
    std::vector<uint8_t> m_sprites, m_latched, m_palette, m_layers, m_registers;
    std::vector<uint32_t> m_picture;
    std::vector<uint8_t> m_priority;
    std::vector<uint8_t> m_kept[4], m_traded;
    bool m_irq = false, m_spritesWritten = false;
    uint8_t m_tileBank[2] = {0, 1}; // (SH404's: its PIC sets them. SH201B: 0 and 1)
    // SH404's PIC, as far as the games go (psikyo.cpp, PicCommand)
    struct Pic {
        uint8_t direction = 0, inLatch = 0xFF, latch1 = 0xFF, latch2 = 0xFF, latching = 5, control = 0xFF, index = 0, mode = 0;
        uint8_t banks = 0, status = 0;
        uint8_t pad[6] = {};
    } m_pic;
    std::vector<uint8_t> m_picTable;

    std::vector<uint8_t> *Memory(uint32_t address, uint32_t &offset);
    uint32_t ReadPort(unsigned which);
    void WritePort(uint32_t address, uint8_t value);
    void PicCommand(uint8_t value);
    uint8_t PicData();
    void SoundCommand(uint8_t value);
    bool SoundWaits();
    void LatchSprites() {
        m_latched = m_sprites;
    }
    void UpdateIrq(uint64_t at) {
        cpu.SetInterruptLevel(m_irq ? 4 : 0, at);
    }
    void InterruptAck(unsigned) override {
        m_irq = false;
        UpdateIrq(cpu.cycles);
    }
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void DrawLayer(int layer, uint16_t control);
    template <bool kSplit> void DrawSprites();
    template <bool kSplit> void Compose();
};

} // namespace spelunk

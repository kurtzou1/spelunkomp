// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Toaplan's second arcade board (1991 to 1999), which Raizing and Eighting kept for their own games: a 68000 at
// 16 MHz with 64 KB of work RAM, the GP9001 video chip and the text layer (machine/gp9001.h), DIP switches for the
// settings, and for sound (Battle Garegga's board) a Z80 at 4 MHz with a YM2151 and an OKI MSM6295 whose ROM is paged
// in 64 KB banks (machine/cave_z80.h, its Garegga kind). The 68000 gives the Z80 a byte at a time through a latch and
// shares the Z80's 8 KB of RAM.
//
// Battle Garegga's board (board = bgaregga):
//   000000  the program (1 MB)               100000  work RAM (64 KB)
//   218000  the Z80's RAM (8 KB, on the odd bytes)
//   21C020  player 1   21C024  player 2   21C028  coins, starts, test   21C02C, 21C030  the DIP switches
//   21C034  the third bank of switches and the region jumpers          21C03C  the video's line counter
//   300000  the GP9001 (its address, data, register and status)       400000  the palette (4 KB)
//   500000  the text layer's tiles, 502000 its line selects, 503000 its line scrolls, then RAM up to 503FFF
//   600001  the sound latch
//
// Armed Police Batrider's board (board = batrider), as the Raizing FPGA core's batrider core has it:
//   000000  the program (2 MB)               200000  work RAM (64 KB: the text layer, its tiles and the palette
//   300000  the Z80's program, a byte a word          are copied from its first 32 KB by the board, below)
//   400000  the GP9001 (its registers in the other order: scroll data, register, data at 8 and A, address at C)
//   500000  the players   500002  coins, starts, test and the third DIP bank   500004  the first two banks
//   500006  the video's line counter   500008, 50000A  the Z80's answers   50000C  the Z80 bus request as written
//   500020, 500022  the latches to the Z80   500026  the Z80's interrupt cleared   500060  the Z80 bus request
//   500080  the text layer's tiles copied from RAM (once, at power on)
//   500082  the text layer, its line selects and scrolls and the palette copied from RAM (each frame: the 68000 waits)
//   5000C0  the eight banks of 32,768 tiles the sprites' and layers' tile numbers pick from
//   Interrupts: level 2 at the blank's start, level 4 the Z80's; any acknowledgement clears both.
//
// Batsugun's board (board = batsugun, Toaplan's TP-030): two GP9001s mixed, and a NEC V25 for sound and the switches,
// machine/toaplan2_batsugun.cpp has its map.
//
// The memory map, the clocks, the frame's timing and the interrupt are as MAME's raizing.cpp, raizing_batrider.cpp and
// gp9001.cpp describe them (BSD-3-Clause; Quench, Yochizo, David Haywood): see THIRD_PARTY_NOTICES.md.
#pragma once

#include "cave_z80.h"
#include "eeprom93c46.h"
#include "gp9001.h"
#include "inputs.h"
#include "scene_tap.h"
#include "m68k.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace spelunk {

class Archive;

class Toaplan2 : public M68KBus {
public:
    Toaplan2();

    M68K cpu;
    Gp9001 video;
    Gp9001 video2;                // (Batsugun's board: the second chip, its tiles its own, the palette the first's)
    CaveZ80 z80;                  // the sound side (its ROM `z80.rom`; the OKI's, soundRom)
    std::vector<uint8_t> ram;     // 64 KB, big-endian as the board holds it
    std::vector<uint8_t> program; // as the CPU sees it (big-endian)
    std::vector<uint8_t> soundRom;
    // (Battle Bakraid's: a 93C66, 512 bytes, its settings and scores; its contents from game.cfg's `eeprom`)
    Eeprom93c46 eeprom;
    bool Bakraid() const {
        return m_bakraid;
    }
    bool HasEeprom() const {
        return m_bakraid || m_fixeight;
    }
    // The GP9001 chips the board has (two on Batsugun's and Dogyuun's boards, one on the others, V-Five's too), and how
    // two of them mix: 0 one chip, 1 Dogyuun's (the first drawn over the second), 2 Batsugun's (the board's GAL)
    int VideoChips() const {
        return m_batsugun && !m_vfive ? 2 : 1;
    }
    int VideoMix() const {
        return m_dogyuun ? 1 : m_batsugun && !m_vfive ? 2 : 0;
    }
    // The DIP switches and jumpers as the game reads them (1: on): the two banks of eight, the third bank with the region
    uint16_t dips[3] = {0, 0, 0};
    // The sound made, 16 bits, one channel, at 44,100 a second
    std::vector<int16_t> &SoundOut() {
        return z80.out;
    }

    // Sets the board up as game.cfg's `board` names it; false if there is no such board
    bool SetBoard(const std::string &name);
    std::string boardName;
    M68K::Mode mode = M68K::Mode::Interpreter;

    // After the set is loaded: starts the CPU at the program's reset vector
    void Reset();

    // What is held: each player's stick and buttons, and the coin, start and service switches
    uint32_t inputs[2] = {0, 0};
    uint32_t system = 0;
    uint32_t systemHeld = 0;
    uint32_t featureWords[4] = {};
    // Called when the game reads player 1's port (the port's frontend polls the host's devices then)
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;

    // One frame of the board's time, as the Raizing FPGA core (psomashekar/Raizing_FPGA) makes it: 263 lines of 432
    // pixels at 6.75 MHz (64 microseconds a line: 59.41 Hz), from one vertical blank's start to the next. The blank
    // starts at line 239's pixel 319; the video chip copies the sprite list then and the 68000's interrupt (level 4)
    // is raised then, until the game answers it. The picture is made as the next blank begins, from the layers as
    // they are then and the sprite list copied at the last.
    void RunFrame();
    static constexpr uint64_t kCpuHz = 16000000;
    static constexpr uint64_t kLineCycles = 1024; // (64 microseconds)
    static constexpr unsigned kLines = 263, kLinePixels = 432;
    // (the board's own: a line's 68000 cycles, and a frame's: 1,024 and 269,312 at 16 MHz; V-Five's 68000 is at 10
    // MHz, 640 and 168,320. The frame's time is the same)
    uint64_t lineCycles = kLineCycles;
    uint64_t FrameCycles() const {
        return lineCycles * kLines;
    }
    // (the beam at the frame's start: line 239, pixel 319; a line's number steps at its pixel 360)
    static constexpr unsigned kStartPixel = 239 * kLinePixels + 319, kLineStep = 360;
    static constexpr uint64_t kFrameCycles = kLineCycles * kLines; // 269,312
    static constexpr uint64_t kFrameNanoseconds = kFrameCycles * 1000 / 16; // 16,832,000
    // (the Z80's side brought up to the 68000's time this often in a frame, and when a byte is written to it)
    static constexpr unsigned kZ80Steps = 64;
    // (Batrider's: the Z80 raises the 68000's interrupt, seen when its side is brought up: often, 1,024 times a frame)
    static constexpr unsigned kZ80StepsBatrider = 1024;
    // (Batrider's copy of the text layer and palette from RAM, 0x1A00 words at 3 of the core's 94.5 MHz clocks each,
    // holds the 68000 off the bus: in its 16 MHz cycles)
    static constexpr uint64_t kTextCopyCycles = 0x1A00 * 3 * 16 * 2 / 189;
    // (the 68000's bus cycle ends this long after the Z80's acknowledging write, in the FPGA core)
    static constexpr uint64_t kAcknowledgeCycles = 0;
    uint64_t frame = 0;
    // Frames in which the game wrote a new sprite list (its own speed: one a frame when it keeps up)
    uint32_t pictures = 0;
    bool spritesWritten = false;
    // The picture on show: 320 x 240, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const {
        std::memcpy(out, m_picture.data(), m_picture.size() * 4);
    }
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    // Whether the software model draws the picture (off when the GPU draws it, unless the two are being compared; a
    // scene being exported keeps it on, its tap attached)
    bool rasterize = true;
    // One frame less (Input latency): the sprite list copied as the frame ends, just before the picture, not as it
    // begins: the list the game has just written shown a frame sooner, nothing the game sees changed
    bool oneFrameLess = false;

    // A hash of what the game can see (work RAM, the CPU's registers, the video chip, the Z80's side), for comparing runs
    uint64_t StateHash() const;
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    void Redraw();
    // The scene export's: how many video chips' layers the tap's numbers hold, and how (1: one; 2: Dogyuun's two, one
    // over the other; 3: Batsugun's two, in turns)
    int SplitChips() const {
        return !m_batsugun || m_vfive ? 1 : m_dogyuun ? 2 : 3;
    }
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
        if (m_fixeight) {
            return address < 0x104000 || (address >= 0x400000 && address < 0x401000) || (address >= 0x500000 && address < 0x504000) || (address >= 0x600000 && address < 0x610000);
        }
        if (m_truxton2) {
            // (the program, work RAM, palette, text layer and text tile graphics RAM)
            return address < 0x110000 || (address >= 0x300000 && address < 0x301000) || (address >= 0x400000 && address < 0x404000) || (address >= 0x500000 && address < 0x510000);
        }
        if (m_batsugun) {
            // (the program and work RAM; the palette)
            return address < 0x110000 || (address >= 0x400000 && address < 0x401000);
        }
        if (m_batrider) {
            // (the program, work RAM and the Z80's program; everything else is the board's)
            return address < 0x210000 || (address >= 0x300000 && address < 0x380000);
        }
        // (the video chip's data register moves on; the Z80 changes its RAM; the line counter changes with time)
        return address < 0x200000 || (address >= 0x400000 && address < 0x600000);
    }

    // The line the video is on at the CPU's time `at`, and the pixel in it
    unsigned Line(uint64_t at) const {
        const uint64_t pos = Beam(at);
        return static_cast<unsigned>((pos / kLinePixels + (pos % kLinePixels > kLineStep ? 1 : 0)) % kLines);
    }
    unsigned Pixel(uint64_t at) const {
        return static_cast<unsigned>(Beam(at) % kLinePixels);
    }
    uint64_t Beam(uint64_t at) const {
        return kStartPixel + (at - m_frameStart) * kLinePixels / lineCycles;
    }

private:
    std::vector<uint32_t> m_picture;
    std::vector<uint8_t> m_kept[4], m_traded;
    bool m_irq = false;
    uint64_t m_frameStart = 0;
    struct Side {
        uint32_t run = 0;
        uint16_t address = 0;
    } m_side, m_side2;
    bool m_sstriker = false; // (Sorcer Striker's board, board = sstriker, and Kingdom Grandprix's, board = kingdmgp)
    bool m_kingdmgp = false; // (Kingdom Grandprix's: the OKI's ROM in two halves)
    // (Armed Police Batrider's: machine/toaplan2_batrider.cpp)
    bool m_batrider = false;
    // (Battle Bakraid's, board = bbakraid: Batrider's with its own ports, a YMZ280B and an EEPROM; m_batrider is set too)
    bool m_bakraid = false;
    uint16_t BakraidRead16(uint32_t address);
    bool BakraidWrite(uint32_t address, uint16_t value, uint16_t mask);
    // (Batsugun's: machine/toaplan2_batsugun.cpp)
    bool m_batsugun = false;
    // (V-Five's board, Toaplan's TP-027: Batsugun's map with one GP9001 and 16 KB of work RAM, the V25's opcodes
    // scrambled, the 68000 and the V25 at 10 MHz; m_batsugun is set too)
    bool m_vfive = false;
    // (Dogyuun's board, Toaplan's TP-022: Batsugun's map with 16 KB of work RAM, the 68000 and V25 at 12.5 MHz, the
    // V25's opcodes scrambled and the first GP9001 drawn over the second; m_batsugun is set too)
    bool m_dogyuun = false;
    // (Truxton II's board, Toaplan's TP-024: machine/toaplan2_truxton2.cpp)
    bool m_truxton2 = false;
    uint16_t Truxton2Read16(uint32_t address);
    void Truxton2Write(uint32_t address, uint16_t value, uint16_t mask);
    // (FixEight's board, Toaplan's TP-026: machine/toaplan2_fixeight.cpp)
    bool m_fixeight = false;
    uint16_t FixeightRead16(uint32_t address);
    void FixeightWrite(uint32_t address, uint16_t value, uint16_t mask);
    uint16_t BatsugunRead16(uint32_t address);
    void BatsugunWrite(uint32_t address, uint16_t value, uint16_t mask);
    void BatsugunDraw();
    bool m_soundIrq = false;      // (the Z80's interrupt, level 4)
    uint16_t m_busRequest = 0;    // (the Z80 bus request as written at 500060, read back at 50000C)
    uint16_t BatriderRead16(uint32_t address);
    void BatriderWrite(uint32_t address, uint16_t value, uint16_t mask);
    void BatriderCopyText(bool tiles);
    static uint32_t BatriderWait(const void *board, uint32_t address, uint64_t cycles, bool write);
    void TakeSoundIrq();
    void InterruptAck(unsigned level) override;
    // (Batsugun's board: the 68000's RESET holds the V25 in reset, as the line its 20001D lets go)
    void ResetInstruction() override {
        if (m_batsugun || m_fixeight) {
            RunSoundTo(cpu.cycles);
            z80.HoldV25(true, cpu.cycles);
        }
    }
    void UpdateIrq(uint64_t at);
    void UpdateIrq() {
        UpdateIrq(cpu.cycles);
    }
    void RunSoundTo(uint64_t cycles) {
        z80.RunTo(cycles);
    }
    uint16_t LineCounter(uint64_t at) const;
    void WriteByteOrWord(uint32_t address, uint16_t value, uint16_t mask);
};

} // namespace spelunk

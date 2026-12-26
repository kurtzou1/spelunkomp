// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seta's SSV board (1993 to 2001: Storm Blade, Twin Eagle II, Ultra X Weapons, Vasara and twenty others): an NEC V60
// at 16 MHz, Seta's own video chips (sprites and 16 x 8 tiles of up to 8 bits a pixel, its tile layers drawn as
// "sprites" of the sprite list), an Ensoniq ES5506 for sound, and on some games Seta's ST010, a uPD96050 DSP with its
// own program, which the game asks to do sums. The screen is up to 352 x 240 at 60.19 Hz (262 lines).
//
//   0x000000  work RAM (64 KB; Twin Eagle II 256 KB), little-endian as the V60 has it
//   0x100000  the sprite RAM (256 KB: the sprite list, the tile maps), 0x140000 the palette (128 KB), 0x160000 RAM
//   0x1c0000  the video registers (the scrolls, the screen's sizes, the status word at 0x1c0000)
//   0x210000  the DIP switches and controls, 0x230000 the interrupt vectors, 0x240000 the interrupt acknowledges,
//   0x260000  the interrupt enable, 0x300000 the ES5506, 0x480000 the ST010's data register, 0x482000 its RAM
//   0xc00000  the program (4 MB; Twin Eagle II at 0xe00000)
//
// This is the interpreter board: the V60 runs as MAME's interpreter does (third_party/v60: Japhei's standalone port of
// MAME's v60.cpp), as do the ES5506 and the ST010 (third_party/es5506.*, upd96050.*, Japhei's ports of MAME's). The
// memory map, the interrupts and the picture are as Japhei's Storm Blade port has them, after MAME's ssv.cpp and
// ssv_v.cpp (BSD-3-Clause; Luca Elia, David Haywood and others): see THIRD_PARTY_NOTICES.md.
#pragma once

#include "inputs.h"
#include "scene_tap.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class v60_core;
class es5506_core;
class necdsp_core;

namespace spelunk {

class Archive;

// The V60 as the training features see it: its program counter, its registers and hooks
class V60 {
public:
    // Hooks (for a game's training features): `fn` is called just before the instruction at `pc` is run; it may move
    // the program counter on (the instruction there is then not run)
    using Hook = void (*)(V60 &cpu, void *context);
    void SetHook(uint32_t pc, Hook fn, void *context);
    void ClearHooks();
    uint32_t Pc() const;
    void SetPc(uint32_t pc);
    uint32_t Reg(int r) const;
    void SetReg(int r, uint32_t value);

    v60_core *core = nullptr;
    uint64_t instructions = 0;
    // (machine/ssv.cpp: run until the cycles are used, hooks and interrupts as they come)
    void Run(int cycles);

private:
    struct HookEntry {
        uint32_t pc;
        Hook fn;
        void *context;
    };
    std::vector<HookEntry> m_hooks;
    uint64_t m_hookBits = 0; // (bit n: some hook's address has n in its low six bits: a quick test before the list)
    void RunHooks(uint32_t pc);
};

class Ssv {
public:
    Ssv();
    ~Ssv();
    Ssv(const Ssv &) = delete;
    Ssv &operator=(const Ssv &) = delete;

    V60 cpu;

    // The set (runtime/romset_ssv.cpp fills these, then Reset)
    std::vector<uint8_t> program;   // 4 MB, as the V60 sees it from romBase
    std::vector<uint8_t> gfx;       // 0x1800000: the sprites' and tiles' ROMs, three groups of three
    std::vector<uint8_t> sound0, sound1; // the ES5506's banks 0 and 1: 16-bit words, the high byte first
    std::vector<uint8_t> dspProgram, dspData; // the ST010's (0x10000 and 0x1000 bytes; none on boards without one)
    // The board as the game has it (game.cfg: ssv_ram, ssv_rom, ssv_width, ssv_line0_irq)
    uint32_t ramSize = 0x10000, romBase = 0xc00000;
    int screenWidth = kWidth;
    bool line0Irq = false;
    // Tiles made into pixels, once after loading
    void Decode();
    void Reset();

    // What is held (machine/inputs.h): each player's stick and buttons, and the switches
    uint32_t inputs[2] = {0, 0};
    uint32_t system = 0;
    // Called when the game reads the controls
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;
    // The DIP switches as the ports read them (0: on): DSW1, DSW2
    uint16_t dips[2] = {0xFF, 0xFE};
    // Switches a feature turns on as the game reads them, the settings left as they are (Twin Eagle II's free play):
    // the bits read as 0. Set before each frame by the game's features, and so not kept with the state
    uint16_t dipsOn[2] = {0, 0};

    // One frame (60.19 Hz): 262 lines of 16 MHz / 60.18672 / 262 cycles, the picture drawn at line 240 and the
    // vertical blank's interrupt raised there
    void RunFrame();
    static constexpr double kFrameHz = 60.18672;
    static constexpr double kCpuHz = 16000000.0;
    static constexpr int kLines = 262, kVisible = 240;
    uint64_t frame = 0;
    // (the picture's width: game.cfg's screen_width, for a game whose board shows less than Storm Blade's 352: Twin
    // Eagle II's 336)
#ifdef SPELUNK_SCREEN_WIDTH
    static constexpr int kWidth = SPELUNK_SCREEN_WIDTH, kHeight = 240;
#else
    static constexpr int kWidth = 352, kHeight = 240;
#endif
    // The picture on show: 352 x 240, 32 bits a pixel, red in the low byte (beyond screenWidth: black)
    void Picture(uint32_t *out) const;
    // The sound made since the last call: mono 16 bits
    static constexpr uint32_t kSoundHz = 44100;
    std::vector<int16_t> soundOut;
    std::vector<int16_t> &SoundOut() {
        return soundOut;
    }

    uint64_t StateHash() const;
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    void Redraw() {
        Draw();
    }
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    // The frames the game wrote to the sprite RAM in (none in a frame is a late one)
    uint32_t pictures = 0;

    static constexpr int kKept = 4;
    void KeepNow(bool exact = false, int which = 0);
    void PutBack(int which = 0, bool again = true);
    void Drop(int which) {
        m_kept[which].clear();
    }
    struct Aside {
        std::vector<uint8_t> state;
    };
    void SetAside(Aside &to);
    void Trade(Aside &with, bool hold);

    // The V60's bus
    uint8_t Read8(uint32_t address);
    uint16_t Read16(uint32_t address);
    uint32_t Read32(uint32_t address);
    // (a 32-bit word of RAM read with nothing else touched: the debugging tools')
    uint32_t Read32Peek(uint32_t address) const {
        address &= 0xFFFFFF;
        if (address + 3 >= ramSize) {
            return 0;
        }
        return ram[address] | ram[address + 1] << 8 | ram[address + 2] << 16 | static_cast<uint32_t>(ram[address + 3]) << 24;
    }
    void Write8(uint32_t address, uint8_t value);
    void Write16(uint32_t address, uint16_t value);
    void Write32(uint32_t address, uint32_t value);
    int IrqVector() const;

    // Work RAM (ramSize bytes), little-endian as the V60 has it
    std::vector<uint8_t> ram;
    // (for the tools: the writes to RAM in lo..hi printed, SPELUNK_WATCH)
    uint32_t watchLo = 1, watchHi = 0;

private:
    std::unique_ptr<v60_core> m_core;
    std::unique_ptr<es5506_core> m_es;
    std::unique_ptr<necdsp_core> m_dsp;
    std::vector<uint8_t> m_sprites, m_palette, m_ram16, m_nvram;
    uint16_t m_scroll[0x40] = {}, m_irqVectors[0x39] = {};
    uint32_t m_requested = 0, m_enabled = 0;
    int m_line = 0;
    bool m_hblank = false;
    double m_cycleCarry = 0;
    uint32_t m_random = 0x12345678;
    bool m_spritesWritten = false;
    uint32_t m_unmapped = 0;

    uint16_t IoRead(uint32_t address);
    void IoWrite(uint32_t address, uint16_t value, uint16_t mask);
    uint8_t *Direct(uint32_t address);
    void IrqUpdate();
    void LineEvent(int line);
    void RunCpu(int cycles);

    // The ES5506 run at its own rate, caught up to the line before each of the game's accesses, and the frame's
    // samples made to 44.1 kHz at its end (as Japhei's port does)
    std::vector<int32_t> m_chip; // (2 + 2 * 4100: the sample before, then this frame's, left and right)
    int m_chipMade = 0;
    double m_chipPos = 0;
    void SoundCatchUp();
    void SoundFrame();

    std::vector<uint8_t> m_kept[kKept];

    // the picture (machine/ssv_video.cpp)
    std::vector<uint8_t> m_tiles; // decoded 16 x 8 tiles, a byte a pixel
    std::vector<uint16_t> m_indices; // the frame's palette indices, kWidth x kHeight
    std::vector<uint32_t> m_picture;
    int m_shadowMask = 0, m_shadowShift = 0;
    void Draw();
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void Compose();
    uint16_t Sprite(uint32_t index) const;
    uint16_t Scroll(uint32_t byteOffset) const {
        return m_scroll[(byteOffset / 2) & 0x3F];
    }
    struct Rect {
        int minX, maxX, minY, maxY;
    };
    template <bool kSplit> void GfxLine(const Rect &clip, int gfx, uint32_t code, uint32_t color, bool flipX, bool flipY, int baseX, bool shadow,
                 int realLine, int line);
    void TileAt(int x, int y, int size, int page, int &code, int &attr, bool &flipX, bool &flipY) const;
    template <bool kSplit> void RowOf64(const Rect &clip, int inY, int scrollReg);
    template <bool kSplit> void DrawSprites(const Rect &clip);
    uint32_t PaletteColour(uint16_t index) const { // (red in the low byte)
        const uint8_t *p = &m_palette[static_cast<size_t>(index) * 4];
        const uint32_t c = static_cast<uint32_t>(p[2] | p[3] << 8) << 16 | static_cast<uint32_t>(p[0] | p[1] << 8);
        return 0xFF000000u | (c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF);
    }

public:
    // (the scene's runs: what each number in the tap is, a tile layer's scroll set or one of these)
    static constexpr int kSplitSprites = -1, kSplitBack = -2;
    static constexpr size_t kSplitRuns = 32;
    const std::vector<int> &SplitKinds() const {
        return m_splitKinds;
    }

private:
    std::vector<int> m_splitKinds;
    int m_splitRun = 0;
    void SplitRun(int kind);
};

} // namespace spelunk

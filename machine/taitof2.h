// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Taito's F2 system (1989 to 1993), as Gun Frontier's board has it: a 68000 at 12 MHz with 64 KB of work RAM, a TC0100SCN
// (two layers of 8 x 8 tiles and one of text), a TC0200OBJ (zooming sprites, drawn into a frame's buffer), a TC0360PRI
// (which of the two shows, and blending), a TC0260DAR (4,096 colours), a TC0510NIO (the controls and switches), and a Z80
// with a YM2610 behind a TC0140SYT for sound (machine/taitof2_sound.h). Other games' boards have other chips beside these
// and other maps: they are to come.
//
//   000000  the program (768 KB)       100000  work RAM (64 KB)        200000  the palette
//   300000  the TC0510NIO              320000  the TC0140SYT           800000  the TC0100SCN's RAM (64 KB)
//   820000  its registers              900000  the sprites (64 KB)     B00000  the TC0360PRI's registers
//
// The memory map, the switches and the layers' places on the screen are as MAME's taito_f2.cpp, tc0100scn.cpp and
// taitoio.cpp have them (BSD-3-Clause; David Graves, Bryan McPhail, Brad Oliver, Andrew Prime, Brian Troha, Nicola
// Salmoria). When things happen (the frame, the interrupts, when the sprite chip reads its list, and the chips' waits on
// the CPU) is as MiSTer-devel's Arcade-TaitoF2_MiSTer has it (Martin Donlon; the facts only): docs/TAITOF2.md.
#pragma once

#include "inputs.h"
#include "scene_tap.h"
#include "m68k.h"
#include "taitof2_sound.h"

#include <cstring>
#include <vector>

namespace spelunk {

class Archive;

class TaitoF2 : public M68KBus {
public:
    static constexpr int kWidth = 320, kHeight = 224;

    TaitoF2();

    M68K cpu;
    TaitoF2Sound sound;
    std::vector<uint8_t> ram;     // 64 KB, big-endian as the board holds it
    std::vector<uint8_t> program; // as the CPU sees it (big-endian)
    std::vector<uint8_t> tiles;   // 8 x 8, two pixels a byte, the left one in the high half
    std::vector<uint8_t> sprites; // 16 x 16, two pixels a byte, the left one in the low half
    // The switches as the CPU reads them (0: on): SW1 in the high byte and SW2 in the low
    uint16_t dips[1] = {0xFFFF};
    std::vector<int16_t> &SoundOut() {
        return sound.out;
    }
    M68K::Mode mode = M68K::Mode::Interpreter;
    // After the set is loaded: starts the CPU at the program's reset vector
    void Reset();

    // What is held: each player's stick and buttons, and the coin, start and service switches
    uint32_t inputs[2] = {0, 0};
    uint32_t system = 0;
    uint32_t systemHeld = 0;
    uint32_t featureWords[5] = {}; // (the fifth: the game's own)
    // Called when the game reads the players' port (the port's frontend polls the host's devices then)
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;

    // One frame of the board's time, from one vertical blank's start to the next: 262 lines of 424 pixels at 6.6715 MHz
    // (60.056 Hz), 38 lines of it the blank. As the blank starts the CPU has its level 5 interrupt, and the sprite chip
    // takes the bus of its RAM to work out where each sprite goes; when it is done, 614 microseconds on, the CPU has its
    // level 6. Then the chip reads its list, an entry every 19 microseconds, and draws what the next frame shows. The
    // layers are drawn a line at a time from what their RAM holds as the beam gets there.
    void RunFrame();
    static constexpr uint64_t kCpuKHz = 12000, kTickKHz = 13343; // (a tick: half a pixel, the video chips' clock)
    static constexpr unsigned kLines = 262, kLineTicks = 848, kBlankLines = 38;
    static constexpr uint64_t kFrameTicks = uint64_t{kLines} * kLineTicks;
    static constexpr uint64_t kFrameNanoseconds = kFrameTicks * 1000000 / kTickKHz; // 16,651,127
    // When the sprite chip gives its RAM back, in ticks from the frame's start
    static constexpr uint64_t kPlacedTicks = 5 + 8192;
    // The CPU's cycle at which a frame begins (199,813.5 cycles a frame: counted from the first, so that none is lost)
    static uint64_t FrameStart(uint64_t frame) {
        return CycleOf(frame * kFrameTicks);
    }
    // (the first cycle at or after a tick)
    static uint64_t CycleOf(uint64_t tick) {
        return (tick * kCpuKHz + kTickKHz - 1) / kTickKHz;
    }
    // The clock cycles the video chips hold the CPU for in an access begun at `cycles`
    static uint32_t AccessWait(const void *board, uint32_t address, uint64_t cycles, bool write);
    // (the sound side brought up to the CPU's time this often in a frame, besides when the CPU looks at it)
    static constexpr unsigned kSoundSteps = 64;
    uint64_t frame = 0;
    // Frames in which the game wrote to the sprite list (its own speed: one a frame when it keeps up)
    uint32_t pictures = 0;
    bool spritesWritten = false;
    // The picture on show: 320 x 224, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const {
        std::memcpy(out, m_picture.data(), m_picture.size() * 4);
    }
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    // One frame less (Input latency): the sprites the chip has read in this frame shown in this frame's picture, not the
    // next one's; nothing the game sees changed
    bool oneFrameLess = false;

    // A hash of what the game can see, for comparing runs
    uint64_t StateHash() const;
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    void Redraw(); // (taitof2_video.cpp)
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
        return address < 0x300000 || (address >= 0x800000 && address < 0xB00000);
    }

private:
    // The video's memory, as the CPU's words
    std::vector<uint16_t> m_palette, m_layers, m_sprites;
    uint16_t m_scroll[8] = {}; // the TC0100SCN's registers
    uint8_t m_mix[16] = {};    // the TC0360PRI's
    uint8_t m_coins = 0;       // the TC0510NIO's coin counters and locks, as written
    bool m_blankIrq = false, m_placedIrq = false, m_spritesWritten = false;

    // The sprite chip: what it goes on with from one entry, and one frame, to the next
    struct Reader {
        uint16_t masterX = 0, masterY = 0, extraX = 0, extraY = 0; // (what positions are counted from)
        uint16_t control = 0x1000;                                 // the last command's (bit 12: draw nothing)
        uint16_t x = 0, y = 0, baseY = 0;
        uint16_t zoomX = 0x100, zoomY = 0x100; // (256ths of its size)
        uint16_t columnFrom = 0, columnNext = 0, rowFrom = 0; // (the zoom's fractions: this column's, the next's, the next row's)
        uint8_t columns = 0, rows = 0, colour = 0, inGroup = 0;
    } m_reader;
    struct Sprite { // one to draw (code 0: none)
        uint16_t code, x, y, zoomX, zoomY, columnFrom, rowFrom;
        uint8_t colour, flip;
    };
    static constexpr unsigned kListed = 835; // (as many of the list's 1,024 entries as a frame has time for)
    std::vector<Sprite> m_reading, m_shown;  // what this frame's reading gives, and the last's
    uint32_t m_read = 0;                     // (the entries read so far in this frame)
    uint16_t m_flip[2] = {};                 // (the picture turned over: this frame's, the shown one's)

    std::vector<uint32_t> m_picture;
    std::vector<uint16_t> m_spriteDots, m_layerDots;
    int m_lines = 0;             // of the picture drawn so far
    bool m_spritesDrawn = false; // into m_spriteDots
    std::vector<uint8_t> m_kept[4], m_traded;

    uint64_t TickNow() const { // since the frame's start
        const uint64_t tick = cpu.WriteTime() * kTickKHz / kCpuKHz, start = frame * kFrameTicks;
        return tick > start ? tick - start : 0;
    }
    uint8_t ReadPort(uint32_t address);
    void WritePort(uint32_t address, uint8_t value);
    void WriteVideo(uint32_t address, uint16_t value, uint16_t mask);
    void PlaceSprites();
    void ReadSprites(uint64_t tick);
    void ReadSprite(uint32_t entry);
    void DrawSprites(const std::vector<Sprite> &list);
    void DrawLinesTo(int line);
    void DrawLayers(int y, uint16_t *out) const;
    void MixLine(int y);
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void Layers(int y, uint16_t *out) const;
    template <bool kSplit> void Mix(int y);
    void UpdateIrq(uint64_t at) {
        cpu.SetInterruptLevel(m_placedIrq ? 6 : m_blankIrq ? 5 : 0, at);
    }
    void InterruptAck(unsigned level) override {
        (level == 6 ? m_placedIrq : m_blankIrq) = false;
        UpdateIrq(cpu.cycles);
    }
};

} // namespace spelunk

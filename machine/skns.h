// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Kaneko's Super Kaneko Nova System (SKNS: Cyvern, Sengeki Striker): a Hitachi SH-2 (SH7604 at 28.636 MHz), two
// tilemap layers with rotation/zoom and line/column scroll (VIEWIII-A), Kaneko's RLE-compressed scaling sprite
// hardware (SPCII-A/B), a hardware collision/region-protection chip (HIT), an OKI MSM6242 real-time clock, 8 KB of
// battery-backed NVRAM and a Yamaha YMZ280B sound chip (16.667 MHz).
//
//   0x00000000  the motherboard BIOS ROM (512 KB, per region)
//   0x00400000  the controls (active low), DIP/test switches, and I/O outputs
//   0x00800000  battery-backed NVRAM (8 KB)
//   0x00C00000  Yamaha YMZ280B sound chip (address / data ports)
//   0x01000000  OKI MSM6242 real-time clock
//   0x01800000  region protection unlock write
//   0x02000000  sprite RAM (16 KB)
//   0x02100000  sprite registers (64 bytes)
//   0x02400000  tilemap registers (128 bytes)
//   0x02500000  tilemap A RAM (16 KB) and tilemap B RAM (0x02504000, 16 KB)
//   0x02600000  tilemap line/column scroll RAM (32 KB)
//   0x02A00000  palette brightness / enable registers (32 bytes)
//   0x02A40000  palette RAM (32,768 entries x 32 bits = 128 KB)
//   0x02F00000  HIT collision / protection chip
//   0x04000000  the game program ROM (up to 2 MB)
//   0x04800000  RAM-based tiles for tilemap B (256 KB, mirrored into tiles1[0..0x3FFFF])
//   0x05000000  watchdog
//   0x06000000  main RAM (1 MB)
//
// The memory map, the HIT chip, the video layers and the RLE sprite engine are as MAME's suprnova.cpp,
// suprnova_v.cpp and kaneko_rlespr.cpp describe them (BSD-3-Clause, David Haywood, Sylvain Glaize, Paul Priest and
// Olivier Galibert): see THIRD_PARTY_NOTICES.md.
#pragma once

#include "inputs.h"
#include "scene_tap.h"
#include "sh3.h"
#include "ymz280b.h"

#include <array>
#include <cstdint>
#include <vector>

namespace spelunk {

class Archive;

class Skns : public Bus {
public:
    Skns();
    ~Skns() override;

    SH3 cpu;
    Ymz280b ymz;

    std::vector<uint8_t> bios;      // 512 KB motherboard BIOS (big-endian)
    std::vector<uint8_t> program;   // 2 MB game program ROM at 0x04000000 (big-endian)
    std::vector<uint8_t> ram;       // 1 MB main RAM at 0x06000000 (big-endian)
    std::vector<uint8_t> nvram;     // 8 KB battery-backed RAM at 0x00800000
    bool nvramChanged = false;

    std::vector<uint8_t> spriteRom; // RLE-compressed sprite ROMs
    std::vector<uint8_t> tiles0;    // Tilemap A graphics ROMs
    std::vector<uint8_t> tiles1;    // Tilemap B graphics (first 0x40000 bytes are RAM tiles, 0x400000+ is ROM)
    std::vector<uint8_t> soundRom;  // YMZ280B sample ROM

    // Video RAM & registers (stored as host-endian 32-bit words)
    std::vector<uint32_t> spriteram;     // 0x1000 longs (16 KB)
    std::array<uint32_t, 0x10> spcRegs{};
    std::array<uint32_t, 0x20> v3Regs{};
    std::vector<uint32_t> tilemapRam[2]; // 0x1000 longs each (16 KB)
    std::vector<uint32_t> v3slcRam;      // 0x2000 longs (32 KB)
    std::array<uint32_t, 0x08> palRegs{};
    std::vector<uint32_t> paletteRam;    // 0x8000 longs (128 KB)
    std::vector<uint32_t> v3tRam;        // 0x10000 longs (256 KB)

    // Board configuration (from game.cfg)
    char region = 'U';            // 'U', 'A', 'J', 'E', 'K'
    int spriteKludgeX = 0;        // in pixels (shifted << 6 in 10.6 fixed point)
    int spriteKludgeY = 0;

    void Reset();

    // What is held: each player's stick and buttons, and the coin, start and service switches
    uint32_t inputs[2] = {0, 0};
    uint32_t system = 0;
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;

    // One frame (59.5971 Hz, 262 scanlines, 240 visible)
    void RunFrame();
    static constexpr uint64_t kCpuHz = 28636000;
    static constexpr uint64_t kFrameCycles = 480493; // 28636000 / 59.5971
    static constexpr uint32_t kSoundHz = Ymz280b::sampleRate;
    uint64_t frame = 0;
    static constexpr int kWidth = 320, kHeight = 240;

    // The picture on show: 320 x 240, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const;
    const std::vector<uint32_t> &Frame() const {
        return m_picture;
    }

    uint64_t StateHash() const;
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    std::vector<int16_t> &SoundOut() {
        return ymz.out;
    }
    void Redraw() {
        RebuildPalette();
        Draw();
    }
    bool noPicture = false;
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    uint32_t pictures = 0;
    bool oneFrameLess = false;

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

    // Bus
    uint32 Read(uint32 address, unsigned size) override;
    void Write(uint32 address, uint32 value, unsigned size) override;
    uint16 Fetch(uint32 address) override;

private:
    // HIT collision / protection chip
    struct Hit {
        uint16_t x1p = 0, y1p = 0, z1p = 0, x1s = 0, y1s = 0, z1s = 0;
        uint16_t x2p = 0, y2p = 0, z2p = 0, x2s = 0, y2s = 0, z2s = 0;
        uint16_t org = 0;
        uint16_t x1_p1 = 0, x1_p2 = 0, y1_p1 = 0, y1_p2 = 0, z1_p1 = 0, z1_p2 = 0;
        uint16_t x2_p1 = 0, x2_p2 = 0, y2_p1 = 0, y2_p2 = 0, z2_p1 = 0, z2_p2 = 0;
        uint16_t x1tox2 = 0, y1toy2 = 0, z1toz2 = 0;
        int16_t x_in = 0, y_in = 0, z_in = 0;
        uint16_t flag = 0;
        uint8_t disconnect = 0;
        uint32_t rng = 0x12345678u;
    } m_hit;

    void HitRecalc();
    void HitWrite(uint32_t offset, uint32_t data);
    void Hit2Write(uint32_t data);
    uint32_t HitRead(uint32_t offset);

    // Pending external SH-2 IRQ levels (HOLD_LINE semantics: bit L set until acknowledged)
    uint32_t m_irqPending = 0;
    uint64_t m_nextInt15 = 0;
    uint64_t m_nextInt11 = 0;
    uint64_t m_nextInt9 = 0;
    bool m_spriteTouched = false;
    void RaiseIrq(unsigned level);
    void UpdateIrq();
    static void OnExternalAck(void *context, uint32 level);

    // Palette brightness / enable state
    bool m_useSpcBright = true;
    bool m_useV3Bright = true;
    uint8_t m_brightSpcB = 0, m_brightSpcG = 0, m_brightSpcR = 0;
    uint8_t m_brightSpcBTrans = 0, m_brightSpcGTrans = 0, m_brightSpcRTrans = 0;
    uint8_t m_brightV3B = 0, m_brightV3G = 0, m_brightV3R = 0;
    uint8_t m_brightV3BTrans = 0, m_brightV3GTrans = 0, m_brightV3RTrans = 0;
    bool m_spcChanged = false, m_v3Changed = false, m_paletteUpdated = false;
    bool m_altEnableBg = true, m_altEnableSprites = true;

    // Video buffers (skns_video.cpp)
    std::vector<uint32_t> m_clut;            // 32,768 RGBA colors (bit 31 = alpha flag)
    std::vector<uint16_t> m_spriteBitmap[2]; // 512 x 512 double-buffered sprite bitmap
    int m_spriteBuf = 0;
    std::vector<uint8_t> m_decodeBuf;        // 64 KB RLE decode scratch buffer
    std::vector<uint16_t> m_bgLower, m_bgHigher;
    std::vector<uint8_t> m_bgFlagsLower, m_bgFlagsHigher;
    std::vector<uint32_t> m_picture;

    void PalRegsWrite(uint32_t offset, uint32_t data);
    void PaletteSetBrightness(uint32_t offset);
    void PaletteUpdate();
    void RebuildPalette();
    int RleDecode(int romoffset, int size);
    void DrawSprites();
    void DrawTilemap(std::vector<uint16_t> &bmp, std::vector<uint8_t> &flags, int which);
    void Draw();
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void Compose();

    // MSM6242 RTC (deterministic)
    uint8_t RtcRead(uint32_t offset) const;
    uint8_t m_rtcRegs[3] = {0, 0, 4}; // CD, CE, CF (24-hour mode)

    // Save-state snapshots for run-ahead / rollback
    std::vector<uint8_t> m_kept[kKept];
};

} // namespace spelunk

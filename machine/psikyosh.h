// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Psikyo's SH-2 boards, PS3-V1 (Strikers 1945 II, Sol Divide, Daraku Tenshi) and PS5 and PS5V2 (Gunbird 2,
// Strikers 1945 III, Dragon Blaze, Gunbarich): a Hitachi SH-2
// (SH7604 at 28.636 MHz), the PS6406B video chip, a Yamaha YMF278B (OPL4: FM and sample playback, on the same clock)
// and a 93C56 EEPROM.
//
//   0x00000000  the program ROM (two 16-bit EPROMs, 1 MB)
//   0x03000000  the controls (a long word, low when held) and the region jumpers with the EEPROM's data out; a byte
//               write at 0x03000004 drives the EEPROM's lines
//   0x03100000  the sound chip's ports
//   0x04000000  the video chip: its RAM (sprites, sprite list, tile maps, layer and line registers; 32 banks of
//               0x800 bytes), the palette at 0x40000, the sprite zoom table at 0x50000, its registers at 0x5FFE0 and
//               the graphics ROM seen through a window at 0x60000 (the ROM test's)
//   0x05000000  the data ROM (none on these sets)
//   0x06000000  main RAM (1 MB)
//
// The PS3-V1 (game.cfg's board = ps3v1) has the same parts elsewhere: the data ROM at 0x02000000, the video chip at
// 0x03000000 (its ROM window also at 0x04060000), the sound chip at 0x05000000 and the controls and EEPROM at
// 0x05800000. Its addresses are taken to the PS5's as they arrive (Ps3ToPs5).
//
// The vertical blank interrupt is the SH-2's level 4, held until the game writes the interrupt register; the sound
// chip's is level 12. The memory map, the controls and the picture are as MAME's psikyosh.cpp and psikyosh_v.cpp
// describe them (BSD-3-Clause, David Haywood and Paul Priest): see THIRD_PARTY_NOTICES.md. The sound chip is ymfm's
// (BSD-3-Clause, Aaron Giles).
#pragma once

#include "eeprom93c46.h"
#include "inputs.h"
#include "scene_tap.h"
#include "sh3.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace spelunk {

class Archive;

class PsikyoSh : public Bus {
public:
    PsikyoSh();
    ~PsikyoSh() override;

    SH3 cpu;
    Eeprom93c46 eeprom;
    std::vector<uint8_t> ram;      // 1 MB, big-endian as the board holds it
    std::vector<uint8_t> program;  // the program ROM as the CPU sees it (big-endian), then the data ROM
    std::vector<uint8_t> gfx;      // the graphics ROMs as MAME's "gfx" region has them
    std::vector<uint8_t> soundRom; // the sound chip's sample ROM (4 MB of its address space)
    std::vector<uint8_t> eepromDefault; // (the set's, put in at reset if the save has none)
    // The video chip's address space (0x00000-0x5FFFF: its RAM, the palette, the zoom table, the registers), big-endian
    std::vector<uint8_t> video;
    uint32_t jumpers = 0x01000000; // the region jumpers (JP4): International Ver B. as MAME's default
    bool ps3 = false;              // the PS3-V1's memory map (board = ps3v1)

    void Reset();

    // What is held: each player's stick and buttons, and the coin, start and service switches
    uint32_t inputs[2] = {0, 0};
    uint32_t system = 0;
    void (*onInputRead)(void *context) = nullptr;
    void *onInputReadContext = nullptr;

    // One frame (60 Hz): the CPU's frame, then the vertical blank: the sprite list latched, the picture drawn and the
    // interrupt raised
    void RunFrame();
    static constexpr uint64_t kCpuHz = 28636363;
    static constexpr uint64_t kFrameCycles = kCpuHz / 60;
    uint64_t frame = 0;
    static constexpr int kWidth = 320, kHeight = 224;
    // The picture on show: 320 x 224, 32 bits a pixel, red in the low byte
    void Picture(uint32_t *out) const;
    const std::vector<uint32_t> &Frame() const {
        return m_picture;
    }

    // The sound made since the last call: mono 16-bit samples at the chip's rate (kCpuHz / 768)
    static constexpr uint32_t kSoundHz = kCpuHz / 768;
    std::vector<int16_t> sound;

    uint64_t StateHash() const;
    // Part `part` of `parts` of main RAM (part 0 with the CPU's registers): a replay's check, a little each frame
    uint64_t StateHashPart(uint32_t part, uint32_t parts) const;
    void Serialize(Archive &ar);
    std::vector<int16_t> &SoundOut() {
        return sound;
    }
    // The picture drawn again from the state as it is (after a state is put back)
    void Redraw() {
        Draw();
    }
    bool noPicture = false;  // (frames run for their state alone: online play's catching up)
    SceneTap *tap = nullptr; // (a scene wanted: the picture is told to it as it is drawn; scene_tap.h)
    std::vector<uint32_t> &PictureKept() { return m_picture; } // (for the scene export's still, to leave it)
    // The frames the game finished a new sprite list in (it sets bit 0 of the video chip's 0x5FFDD each time): none in a
    // frame is a late one, the board's slowdown
    uint32_t pictures = 0;
    bool oneFrameLess = false;
    // Run-ahead, online play's rollback and the training tools: the whole board kept and put back (`which`: a slot;
    // `exact` and `again` as the other boards' take them: every slot is exact, and stays until kept over)
    static constexpr int kKept = 4;
    void KeepNow(bool exact = false, int which = 0);
    void PutBack(int which = 0, bool again = true);
    void Drop(int which) {
        m_kept[which].clear();
    }
    // The input lag readout's looks: the board set aside, and traded with one set aside
    struct Aside {
        std::vector<uint8_t> state;
    };
    void SetAside(Aside &to);
    void Trade(Aside &with, bool hold);

    // Bus
    uint32 Read(uint32 address, unsigned size) override;
    void Write(uint32 address, uint32 value, unsigned size) override;
    uint16 Fetch(uint32 address) override;

    // The video chip's RAM and registers (big-endian long words)
    uint32_t VideoLong(uint32_t offset) const {
        const uint8_t *p = &video[offset & 0x7FFFC];
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
    }
    uint32_t Reg(int n) const {
        return VideoLong(0x5FFE0 + n * 4);
    }

private:
    static constexpr uint32 kNowhere = 0xFFFFFFFFu;
    uint32 Ps3ToPs5(uint32 a) const;
    std::vector<uint8_t> m_kept[kKept];
    struct Sound;
    std::unique_ptr<Sound> m_sound;
    bool m_vblankIrq = false;
    bool m_listDone = false; // (a sprite list finished since the last vertical blank)
    uint8_t m_eepromLines = 0;
    void UpdateIrq();
    void RunSound(uint64_t until);

    // The picture (machine/psikyosh_video.cpp)
    struct Sprite {
        int32_t y, x;
        uint8_t high, wide, flipY, flipX, sprPri, bgPri, zoomY, zoomX, depth, alpha;
        uint32_t tile;
        uint16_t colour;
    };
    std::vector<Sprite> m_sprites; // (latched at the vertical blank)
    std::vector<uint32_t> m_picture, m_line;
    std::vector<uint16_t> m_z;
    std::vector<uint8_t> m_zoomBuffer;
    void LatchSprites();
    void Draw();
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void Compose();
    int m_splitPriority = 0; // (of the sprite being drawn: the tap's)
    template <bool kSplit> void DrawSprites(int priority);
    template <bool kSplit> void DrawLayer(int layer, int priority);
    template <bool kSplit> void PostBlend(int priority);
    template <bool kSplit> void DrawSprite(const Sprite &s, int alpha, uint32_t zoomX, uint32_t zoomY, uint16_t z);
    uint32_t Pen(uint32_t index) const;
    uint8_t TilePixel(bool eightBit, uint32_t tile, int x, int y) const;
};

} // namespace spelunk

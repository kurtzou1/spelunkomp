// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The video of Toaplan's second boards (1991 to 1999; Raizing's and Eighting's games kept the board): the GP9001
// video chip (L7A0498), three 512 x 512 layers of 16 x 16 tiles and up to 256 sprites a frame of any size from 8 x 8 to
// 128 x 128 in steps of 8, all drawn through one palette of 2,048 colours; and, on the later boards (Truxton II,
// Battle Garegga, Armed Police Batrider, Battle Bakraid and others), a text layer above it all: 64 x 32 tiles of
// 8 x 8 with a row of the layer and a scroll chosen for each line of the screen.
//
// The 68000 reaches the chip's memory through two registers: an address (in words), and the data, read or written
// there with the address moving on one each time. Its eight scroll registers are reached the same way, a register
// chosen and then written. The sprite list the chip draws is the one the game wrote by the last vertical blank (the
// chip keeps a copy, made at each blank); the layers are drawn as they are.
//
//   the chip's memory (in words):  0000 layer 0 (the back)   0800 layer 1   1000 layer 2 (the front)
//                                  1800 the sprite list (1,024 words: 256 sprites of four), again at 1C00
//
// The memory's layout, the scrolls and their offsets, the priorities and the order of drawing are as MAME's gp9001.cpp
// and toaplan_txtilemap.cpp describe them (BSD-3-Clause; Quench, David Haywood, Yochizo): see THIRD_PARTY_NOTICES.md.
#pragma once

#include "scene_tap.h"

#include <cstdint>
#include <vector>

namespace spelunk {

class Archive;

struct Gp9001 {
    static constexpr int kWidth = 320, kHeight = 240;

    // --- what the board is (set once, from the game's set) ---
    // The tiles and sprites' pixels: 8 x 8 tiles, a byte a pixel, 64 bytes a tile (a 16 x 16 tile of the layers is four
    // of them: top left, top right, bottom left, bottom right). The text layer's own, the same way
    std::vector<uint8_t> pixels, textPixels;
    bool hasText = false;
    // Where the text layer's first pixel is read from, against the picture's (MAME's offsets for each board)
    int textDx = 0x1D4;

    // --- the chip, as the game has left it ---
    std::vector<uint16_t> vram;          // 0x2000 words, as above
    // (the last word the game read from the chip's memory: the Raizing FPGA core answers a read of the status with it)
    uint16_t lastRead = 0;
    bool spritePriorityUp = false;       // (Sorcer Striker's board: each sprite's priority one higher, as the FPGA core has it)
    // (Batrider's board: the tiles in 16 banks of 32,768 8 x 8 tiles, eight of them picked by the board's bank
    // registers; a tile number's top three bits say which of the eight, as the FPGA core fetches them, at the time drawn)
    bool banked = false;
    uint8_t objectBank[8] = {};
    // (Batrider's board: the text layer's tiles are RAM, copied from work RAM at power on: 1,024 tiles of 32 bytes)
    void TextTilesFromRam(const uint8_t *bigEndian, size_t bytes);
    // (Truxton II's board: 1,024 text tiles in 64 KB of RAM at 500000, two 4-bit pixels in each word's low byte)
    std::vector<uint16_t> textGfxRam;
    void WriteTextGfx(uint32_t wordIndex, uint16_t value, uint16_t mask);
    std::vector<uint16_t> spriteBuffer;  // the list as copied at the last blank (1,024 words)
    std::vector<uint16_t> palette;       // 2,048 words: xBBBBBGGGGGRRRRR
    std::vector<uint16_t> textRam;       // 4,096 words: the text layer's tiles (64 x 32) and what follows them
    std::vector<uint16_t> lineSelect;    // 2,048 words: the layer's row shown on each line (bit 15 clear: mirrored)
    std::vector<uint16_t> lineScroll;    // 256 words: each of the layer's rows scrolled across
    std::vector<uint16_t> textExtra;     // 1,792 words of RAM after the line scrolls (503200)
    uint16_t address = 0;  // where the next read or write of the data register goes (in words)
    uint16_t reg = 0;      // the scroll register chosen (bit 7: flipped)
    // A display option, not the board's (not kept, not in the state or its hash): the sprites whose first tile is set
    // here (by tile number) drawn in shades of `bulletTint` (0xRRGGBB; 0: in the game's own colours), for a game's
    // bullets to stand out (games/bgaregga)
    std::vector<bool> bulletTiles;
    uint32_t bulletTint = 0;
    // Each layer's scroll as written (x, y); the sprites' as the chip keeps it (the write plus its offset, sign-extended
    // from 9 bits), and which of them are flipped
    uint16_t scroll[3][2] = {};
    uint16_t spriteScroll[2] = {};
    uint8_t flip[4] = {}; // (bit 0: across, bit 1: up and down; the layers', then the sprites')

    Gp9001();
    void Reset();

    // The 68000's side (offsets in bytes within the chip's 16)
    uint16_t Read(uint32_t offset, bool sideRun);
    // Whether a read at `offset` changes anything (the data register's moves the address on)
    void Write(uint32_t offset, uint16_t value, uint16_t mask);

    // At the vertical blank: the sprite list copied for the next picture
    void LatchSprites();
    // The picture: 320 x 240, 32 bits a pixel, red in the low byte
    void Draw(uint32_t *out, SceneTap *tap = nullptr) const;
    // The picture as palette entries (11 bits, and bit 11 for a bullet to be tinted; 0 where nothing was drawn), for a
    // board that mixes two chips' pictures
    // With a tap (the scene export's), each pixel of each layer and of the sprites is put there too, as a palette entry,
    // numbered `base` + `step` * (its priority * 4 + the layer, or 3 for sprites), the text kSplitText; `front` gets the
    // number of what is seen (0 and the rest as they were where nothing was drawn)
    static constexpr int kSplitText = 140;
    void DrawPens(uint16_t *pens, SceneTap *tap = nullptr, int base = 0, int step = 1, int16_t *front = nullptr) const;
    // Palette entries made colours, through a palette of 2,048 words (bit 11 set: in shades of `tint`, if not 0)
    static void Colours(const uint16_t *pens, const uint16_t *palette, uint32_t *out, uint32_t tint = 0);
    // The chip's time for the sprites in a frame, in its own cycles (MAME's guess: the whole screen's, 432 x 262; 8 for
    // each list entry, 32 for each 8 x 8 piece of one)
    static constexpr uint32_t kDefaultSpriteClockBudget = 432 * 262;
    // A display option, not the board's (not kept, not in the state or its hash): an override of the sprites' clock
    // budget. 0 draws no sprites
    void SetSpriteClockBudget(uint32_t clocks);
    uint32_t SpriteClockBudget() const;
    void ResetSpriteClockBudget();
    // The palette's 4,096 colours themselves: the 2,048 entries, then the same entries in shades of `tint` (if not 0),
    // as Colours looks them up (the GPU's palette texture, port/gpu_gp9001.cpp)
    static void PaletteColours(const uint16_t *palette, uint32_t *out, uint32_t tint = 0);
    // (for the tools: how many sprites the last picture had, and what the budget cut)
    mutable uint32_t spritesDrawn = 0;        // (entries that began, whether or not cut short)
    mutable uint32_t spritesTruncated = 0;    // (started sprites cut short by the budget)
    mutable uint32_t spritesNotStarted = 0;   // (enabled entries never reached)
    mutable uint32_t spritePiecesDropped = 0; // (8 x 8 pieces of started sprites left undrawn)
    mutable uint32_t spriteClocksUsed = 0;    // (clocks the last DrawPens charged, never over the budget)

    // Whether the game has written to the sprite list since this was last asked
    uint32_t spriteWrites = 0;

    void Serialize(Archive &ar);

private:
    // (the picture's drawing is compiled twice: with and without telling `tap` of it, so that a game played runs none of
    // the scene export's code)
    template <bool kSplit> void ComposePens(uint16_t *pens, SceneTap *tap, int base, int step, int16_t *front) const;
    uint32_t m_spriteClockBudget = kDefaultSpriteClockBudget;
    void ScrollWrite(uint16_t value, uint16_t mask);
};

} // namespace spelunk

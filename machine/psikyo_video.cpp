// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The picture of Psikyo's 68EC020 boards (psikyo.h), as MAME's psikyo_v.cpp draws it (BSD-3-Clause; Luca Elia, Olivier
// Galibert, Paul Priest).
//
// Two layers of 16 x 16 tiles, each a map of 4,096 tiles in one of four shapes, scrolled whole, a line at a time or 16
// lines at a time. Over, between or under them up to 768 sprites of 1 x 1 to 8 x 8 tiles, shrunk to about half at the
// least, drawn in the order of a list (the last of it in front). All of it is four bits a pixel, with one of them, 0 or
// 15 by a control bit, not drawn.
#include "psikyo.h"

#include <algorithm>

namespace spelunk {

namespace {
    constexpr uint8_t kSpriteHere = 0x80;
    uint32_t Word(const std::vector<uint8_t> &memory, uint32_t at) {
        return static_cast<uint32_t>((memory[at] << 8) | memory[at + 1]);
    }
    uint32_t Colour(uint32_t c) { // (five bits of each, red on top)
        auto wide = [](uint32_t v) { return (v << 3) | (v >> 2); };
        return 0xFF000000u | wide((c >> 10) & 31) | (wide((c >> 5) & 31) << 8) | (wide(c & 31) << 16);
    }
} // namespace

// One layer's control word: bit 0 off, 1 drawn solid, 3 which pixel is not drawn, 6-7 the map's shape, 8 its lines
// scrolled each by itself, 9 sixteen at a time, 10 (SH302C) the tile bank
template <bool kSplit>
void Psikyo::DrawLayer(int layer, uint16_t control) {
    if (control & 1) {
        return;
    }
    const uint32_t scrollX = Word(m_registers, layer ? 0x40E : 0x406), scrollY = Word(m_registers, layer ? 0x40A : 0x402);
    const uint32_t clear = control & 2 ? 0x100 : control & 8 ? 0 : 15;
    const unsigned shape = (control >> 6) & 3;
    static constexpr unsigned kAcross[4] = {6, 7, 8, 5}; // (the map's width in tiles, as a power of two)
    const unsigned across = kAcross[shape];
    const uint32_t wide = (1u << across) - 1, high = 0xFFF >> across;
    const uint32_t bank = (m_kind == Kind::Sh302c ? (control >> 10) & 1u : m_tileBank[layer]) * 0x2000u;
    const uint32_t count = static_cast<uint32_t>(tiles.size() / 128);
    const uint32_t base = 0x800u + static_cast<uint32_t>(layer) * 0x400u;
    if (!count) {
        return;
    }
    for (uint32_t y = 0; y < static_cast<uint32_t>(kHeight); y++) {
        uint32_t x0 = scrollX;
        if (control & 0x300) {
            x0 += Word(m_registers, static_cast<uint32_t>(layer) * 0x200 + ((control & 0x200 ? y >> 4 : y) << 1));
        }
        const uint32_t mapY = y + scrollY;
        const uint32_t row = ((mapY >> 4) & high) << across;
        uint32_t *out = &m_picture[y * kWidth];
        uint8_t *priority = &m_priority[y * kWidth];
        for (uint32_t x = 0; x < static_cast<uint32_t>(kWidth);) {
            const uint32_t mapX = x + x0;
            const uint32_t code = Word(m_layers, static_cast<uint32_t>(layer) * 0x2000 + (row | ((mapX >> 4) & wide)) * 2);
            const uint8_t *pixels = &tiles[((code & 0x1FFF) + bank) % count * 128 + (mapY & 15) * 8];
            const uint32_t colour = base + (code >> 13) * 16;
            for (uint32_t within = mapX & 15; within < 16 && x < static_cast<uint32_t>(kWidth); within++, x++) {
                const uint32_t pixel = within & 1 ? pixels[within >> 1] & 15u : pixels[within >> 1] >> 4;
                if (pixel != clear) {
                    out[x] = Colour(Word(m_palette, (colour + pixel) * 2));
                    priority[x] |= static_cast<uint8_t>(1 << layer);
                    if constexpr (kSplit) {
                        tap->Put(layer * 2, static_cast<size_t>(y) * kWidth + x, out[x]);
                    }
                }
            }
        }
    }
}

// The sprites, from the copy the board made at the last blank. Front to back: where one has been, those after it are not
// seen, even where a layer hides it
template <bool kSplit>
void Psikyo::DrawSprites() {
    const uint32_t control = Word(m_latched, 0x1FFE);
    const uint32_t count = static_cast<uint32_t>(sprites.size() / 128);
    if ((control & 1) || !count || spriteTable.empty()) {
        return;
    }
    const uint32_t clear = (control & 4 ? 1u : 0u) | (control & 8 ? 0x8000u : 0u);
    unsigned listed = 0;
    while (listed < 0x3FF && Word(m_latched, 0x1800 + listed * 2) != 0xFFFF) {
        listed++;
    }
    while (listed-- > 0) {
        const uint32_t at = Word(m_latched, 0x1800 + listed * 2) % 0x300 * 8;
        const uint32_t atY = Word(m_latched, at), atX = Word(m_latched, at + 2), flags = Word(m_latched, at + 4);
        uint32_t code = ((flags & 1) << 16) | Word(m_latched, at + 6);
        const int nx = static_cast<int>((atX >> 9) & 7) + 1, ny = static_cast<int>((atY >> 9) & 7) + 1;
        int zoomX = static_cast<int>(atX >> 12), zoomY = static_cast<int>(atY >> 12);
        int x = static_cast<int>(atX & 0x1FF), y = static_cast<int>(atY & 0xFF) - static_cast<int>(atY & 0x100);
        if (x >= 0x180) {
            x -= 0x200;
        }
        x += (nx * zoomX + 2) / 4;
        y += (ny * zoomY + 2) / 4;
        zoomX = 32 - zoomX;
        zoomY = 32 - zoomY;
        const bool flipX = flags & 0x4000, flipY = flags & 0x8000;
        const uint32_t colour = ((flags >> 8) & 31) * 16;
        // (which of the layers hide it: none; the second; both, and then nothing shows it)
        const unsigned behind = (flags >> 6) & 3;
        // (a tile's size on the screen, and the tile's pixels gone through for each of the screen's, in 65,536ths)
        const int w = (zoomX * 0x8000 + 0x8000) >> 16, h = (zoomY * 0x8000 + 0x8000) >> 16;
        const int stepX = (16 << 16) / w, stepY = (16 << 16) / h;
        // (the codes run along the tiles as they are in the sprite, the first one at the right or bottom when flipped;
        // MAME draws them last to first)
        for (int tile = nx * ny - 1; tile >= 0; tile--) {
            const int row = flipY ? ny - 1 - tile / nx : tile / nx, column = flipX ? nx - 1 - tile % nx : tile % nx;
            const int left = x + column * zoomX / 2, top = y + row * zoomY / 2;
            if (left >= kWidth || top >= kHeight || left + w <= 0 || top + h <= 0) {
                continue;
            }
            const uint32_t number = spriteTable[(code + static_cast<uint32_t>(tile)) & (spriteTable.size() - 1)];
            const uint8_t *pixels = &sprites[number % count * 128];
            for (int sy = std::max(0, -top); sy < h && top + sy < kHeight; sy++) {
                const int fromY = ((flipY ? h - 1 - sy : sy) * stepY) >> 16;
                for (int sx = std::max(0, -left); sx < w && left + sx < kWidth; sx++) {
                    const int fromX = ((flipX ? w - 1 - sx : sx) * stepX) >> 16;
                    const uint8_t two = pixels[fromY * 8 + (fromX >> 1)];
                    const uint32_t pixel = fromX & 1 ? two & 15u : two >> 4;
                    if ((clear >> pixel) & 1) {
                        continue;
                    }
                    const size_t to = static_cast<size_t>(top + sy) * kWidth + static_cast<size_t>(left + sx);
                    uint8_t &priority = m_priority[to];
                    if (!(priority & kSpriteHere) && (behind == 0 || (behind == 1 && priority < 2))) {
                        m_picture[to] = Colour(Word(m_palette, (colour + pixel) * 2));
                    }
                    // (the scene's: behind the second layer or over both, also where that layer then hides it)
                    if (kSplit && !(priority & kSpriteHere) && behind <= 1) {
                        tap->Put(behind ? 1 : 3, to, Colour(Word(m_palette, (colour + pixel) * 2)));
                    }
                    priority |= kSpriteHere;
                }
            }
        }
    }
}

template <bool kSplit>
void Psikyo::Compose() {
    const uint16_t control0 = static_cast<uint16_t>(Word(m_registers, 0x412)), control1 = static_cast<uint16_t>(Word(m_registers, 0x416));
    std::fill(m_picture.begin(), m_picture.end(), Colour(Word(m_palette, (control0 & 8 ? 0x800 : 0x80F) * 2)));
    std::fill(m_priority.begin(), m_priority.end(), 0);
    if constexpr (kSplit) {
        tap->Begin(kWidth, kHeight);
        tap->backdrop = m_picture[0];
    }
    DrawLayer<kSplit>(0, control0);
    DrawLayer<kSplit>(1, control1);
    DrawSprites<kSplit>();
    if (!(dips[0] & 1)) { // (SW2's first switch: the picture turned over)
        std::reverse(m_picture.begin(), m_picture.end());
        if constexpr (kSplit) {
            for (std::vector<uint32_t> &layer : tap->layers) {
                std::reverse(layer.begin(), layer.end());
            }
        }
    }
}

void Psikyo::Redraw() {
    tap ? Compose<true>() : Compose<false>(); // (the scene export's, or the picture alone)
}

} // namespace spelunk

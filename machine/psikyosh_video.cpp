// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The PS6406B's picture (psikyosh.h), drawn in software as MAME's psikyosh_v.cpp draws it (BSD-3-Clause, David
// Haywood and Paul Priest: see THIRD_PARTY_NOTICES.md).
//
// The video RAM is 32 banks of 0x800 bytes. Sprites (four long words each) and the sprite list (bank 7, 0x3800: one
// word a sprite, bit 14 on the last) share it with the tile maps (a bank is 32 x 16 tiles of 16 x 16 pixels, two
// banks for a tall one), the four layers' registers (a bank of scroll words, then at +0x400 one of priority, zoom,
// alpha and the tile map's bank: a layer's own pair at 0x3F0 + 4n, or one per line) and the lines' fill and blend
// colours (the bank in register 7's top byte: fill at 0, blend at +0x400). The picture is made by priority, 0 to 7:
// at each the sprites of that priority (in list order), the layers, then the blend line colour if its priority is it.
// Pens 0xC0-0xFF of a tile can carry their own alpha. Each palette entry is a long word, red in the top byte.
#include "psikyosh.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace spelunk {

namespace {
    uint32_t AlphaBlend(uint32_t d, uint32_t s, uint32_t level) {
        return ((((s & 0x00FF00FF) * level + (d & 0x00FF00FF) * (256 - level)) >> 8) & 0x00FF00FF) |
               ((((s & 0x0000FF00) * level + (d & 0x0000FF00) * (256 - level)) >> 8) & 0x0000FF00);
    }
    constexpr uint32_t Pal6(uint32_t v) {
        return (v << 2) | (v >> 4);
    }
    // (pens 0xC0-0xFF: a gradient of alpha, 0xFF opaque below)
    struct AlphaTable {
        uint8_t v[256];
        constexpr AlphaTable()
            : v() {
            for (int i = 0; i < 0xC0; i++) {
                v[i] = 0xFF;
            }
            for (int i = 0; i < 0x40; i++) {
                v[0xC0 + i] = static_cast<uint8_t>(Pal6(0x3F - i));
            }
        }
    };
    constexpr AlphaTable kAlpha;
    // (a layer's zoom: .10 fixed point, verified against the hardware by MAME)
    struct BgZoom {
        uint16_t v[256];
        constexpr BgZoom()
            : v() {
            for (int i = 0; i < 256; i++) {
                v[i] = static_cast<uint16_t>((64 * 0x400) / (i + 64));
            }
        }
    };
    constexpr BgZoom kBgZoom;
} // namespace

uint32_t PsikyoSh::Pen(uint32_t index) const {
    if (index >= 0x1400) {
        return 0;
    }
    return VideoLong(0x40000 + index * 4) >> 8;
}

// A pixel of a 16 x 16 tile: 4 bits packed (the left pixel in the high half) or 8 bits a byte, as MAME decodes them
uint8_t PsikyoSh::TilePixel(bool eightBit, uint32_t tile, int x, int y) const {
    if (gfx.empty()) {
        return 0;
    }
    if (eightBit) {
        const size_t tiles = gfx.size() / 256;
        return gfx[(tile % tiles) * 256 + y * 16 + x];
    }
    const size_t tiles = gfx.size() / 128;
    const uint8_t b = gfx[(tile % tiles) * 128 + y * 8 + (x >> 1)];
    return (x & 1) ? (b & 15) : (b >> 4);
}

void PsikyoSh::LatchSprites() {
    m_sprites.clear();
    for (uint32_t n = 0; n < 0x400; n++) {
        const uint16_t entry = static_cast<uint16_t>((video[0x3800 + n * 2] << 8) | video[0x3801 + n * 2]);
        const uint32_t at = (entry & 0x3FFu) * 16;
        const uint32_t w0 = VideoLong(at), w1 = VideoLong(at + 4), w2 = VideoLong(at + 8);
        Sprite s{};
        const int32_t y = (w0 >> 16) & 0x3FF, x = w0 & 0x3FF;
        s.y = y & 0x200 ? y - 0x400 : y;
        s.x = x & 0x200 ? x - 0x400 : x;
        s.high = static_cast<uint8_t>(((w1 >> 24) & 15) + 1);
        s.wide = static_cast<uint8_t>(((w1 >> 8) & 15) + 1);
        s.flipY = (w1 >> 31) & 1;
        s.sprPri = (w1 >> 28) & 3;
        s.flipX = (w1 >> 15) & 1;
        s.bgPri = (w1 >> 12) & 3;
        s.zoomY = (w1 >> 16) & 0xFF;
        s.zoomX = w1 & 0xFF;
        s.tile = w2 & 0x7FFFF;
        s.alpha = (w2 >> 20) & 7;
        s.depth = (w2 >> 23) & 1;
        s.colour = static_cast<uint16_t>(w2 >> 24);
        m_sprites.push_back(s);
        // (SPELUNK_TRACE_SPRITES=FRAME: that frame's list)
        static const long long traceFrame = getenv("SPELUNK_TRACE_SPRITES") ? atoll(getenv("SPELUNK_TRACE_SPRITES")) : -1;
        if (static_cast<long long>(frame) == traceFrame) {
            fprintf(stderr, "sprite %3u: entry %04X at %4d,%4d %ux%u tile %05X colour %02X alpha %u (reg %02X) depth %u bgPri %u sprPri %u zoom %02X,%02X\n",
                    n, entry, s.x, s.y, s.wide, s.high, s.tile, s.colour, s.alpha, Reg(s.alpha / 4) >> (24 - 8 * (s.alpha % 4)) & 0xFF,
                    s.depth, s.bgPri, s.sprPri, s.zoomX, s.zoomY);
        }
        if (entry & 0x4000) {
            if (static_cast<long long>(frame) == traceFrame) {
                for (int r = 0; r < 8; r++) {
                    fprintf(stderr, "reg %d: %08X\n", r, Reg(r));
                }
                for (int layer = 0; layer < 4; layer++) {
                    const uint32_t bank = ((Reg(6) << (8 * layer)) & 0x7F000000) >> 24;
                    if (bank <= 0x1F) {
                        fprintf(stderr, "layer %d: bank %02X scroll %08X pzab %08X\n", layer, bank, VideoLong(bank * 0x800 + (0xFC + layer) * 4),
                                VideoLong(bank * 0x800 + 0x400 + (0xFC + layer) * 4));
                    }
                }
            }
            break;
        }
    }
}

template <bool kSplit>
void PsikyoSh::Compose() {
    std::fill(m_z.begin(), m_z.end(), 0);
    // The lines' fill colours (the screen cleared)
    const uint32_t bank = Reg(7) >> 24;
    for (int y = 0; y < kHeight; y++) {
        const uint32_t c = bank > 0x1F ? 0 : VideoLong(bank * 0x800 + y * 4) >> 8;
        std::fill_n(&m_picture[y * kWidth], kWidth, c);
    }
    if constexpr (kSplit) {
        tap->Begin(kWidth, kHeight);
        tap->backdrop = m_picture[0];
    }
    for (int priority = 0; priority < 8; priority++) {
        DrawSprites<kSplit>(priority);
        for (int layer = 0; layer < 4; layer++) {
            if ((Reg(7) << (4 * layer)) & 0x8000) {
                DrawLayer<kSplit>(layer, priority);
            }
        }
        PostBlend<kSplit>(priority);
    }
}

void PsikyoSh::Draw() {
    tap ? Compose<true>() : Compose<false>();
}

template <bool kSplit>
void PsikyoSh::PostBlend(int priority) {
    if (static_cast<int>(Reg(2) & 15) != priority) {
        return;
    }
    const uint32_t bank = Reg(7) >> 24;
    if (bank > 0x1F) {
        return;
    }
    for (int y = 0; y < kHeight; y++) {
        const uint32_t c = VideoLong(bank * 0x800 + 0x400 + y * 4);
        uint32_t *line = &m_picture[y * kWidth];
        if (c & 0x80) {
            std::fill_n(line, kWidth, c >> 8);
            // (a line made one colour is a layer of its own; a blend goes into what it falls on)
            for (int x = 0; tap && x < kWidth; x++) {
                tap->Put(priority * 6 + 5, static_cast<size_t>(y) * kWidth + x, c >> 8);
            }
        } else if (c & 0x7F) {
            for (int x = 0; x < kWidth; x++) {
                line[x] = AlphaBlend(line[x], c >> 8, (c & 0x7F) << 1);
            }
            // (a fade: what the layers below have where they are covered fades with the rest)
            for (int n = 0; kSplit && tap && n < priority * 6 + 5; n++) {
                if (tap->layers[n].size() != m_picture.size()) {
                    continue;
                }
                uint32_t *own = &tap->layers[n][static_cast<size_t>(y) * kWidth];
                for (int x = 0; x < kWidth; x++) {
                    if (own[x] >> 24) {
                        own[x] = 0xFF000000u | AlphaBlend(own[x], c >> 8, (c & 0x7F) << 1);
                    }
                }
            }
        }
    }
}

template <bool kSplit>
void PsikyoSh::DrawLayer(int layer, int priority) {
    const uint32_t r6 = Reg(6) << (8 * layer), r7 = Reg(7) << (4 * layer);
    const uint32_t lineBank = (r6 & 0x7F000000) >> 24;
    if (lineBank > 0x1F) {
        return;
    }
    const bool perLine = r6 & 0x80000000u, large = r7 & 0x1000, eightBit = r7 & 0x4000;
    const int height = large ? 512 : 256;
    for (int y = 0; y < kHeight; y++) {
        const uint32_t reg = (perLine ? static_cast<uint32_t>(y) : 0xFCu + layer) & 0xFF;
        const uint32_t pzab = VideoLong(lineBank * 0x800 + 0x400 + reg * 4);
        if (static_cast<int>(pzab >> 24) != priority) {
            continue;
        }
        const uint32_t tileBank = pzab & 0xFF;
        if (tileBank < 0x0A || tileBank > 0x1F) {
            continue;
        }
        const uint32_t scroll = VideoLong(lineBank * 0x800 + reg * 4);
        const int scrollX = scroll & 0x1FF, scrollY = (scroll >> 16) & 0x1FF;
        const uint32_t zoom = (pzab >> 16) & 0xFF;
        const bool alphaMap = pzab & 0x8000;
        uint32_t alpha = (pzab >> 8) & 0x3F;
        if (!alphaMap) {
            alpha = Pal6(0x3F - alpha);
        }
        const int srcY = (y - scrollY) & (height - 1);
        const uint32_t map = ((tileBank + (srcY >> 8)) & 0x1F) * 0x800;
        const int row = srcY & 0xFF;
        uint32_t *dst = &m_picture[y * kWidth];
        uint32_t count = 0;
        for (int x = 0; x < kWidth; x++, count += kBgZoom.v[zoom]) {
            const int srcX = ((count >> 10) - scrollX) & 0x1FF;
            const uint32_t data = VideoLong(map + ((row >> 4) * 32 + (srcX >> 4)) * 4);
            const uint8_t pix = TilePixel(eightBit, data & 0x7FFFF, srcX & 15, row & 15);
            if (!pix) {
                continue;
            }
            const uint32_t colour = Pen(((data >> 24) * 16 + pix) & 0xFFF);
            const uint32_t level = alphaMap ? kAlpha.v[pix] : alpha;
            if (kSplit && level > 0) {
                tap->Put(priority * 6 + 1 + layer, static_cast<size_t>(y) * kWidth + x, colour);
            }
            if (level == 0xFF) {
                dst[x] = colour;
            } else if (level > 0) {
                dst[x] = AlphaBlend(dst[x], colour, level);
            }
        }
    }
}

template <bool kSplit>
void PsikyoSh::DrawSprites(int priority) {
    const uint32_t r0 = Reg(0), r1 = Reg(1), r2 = Reg(2);
    const uint8_t alphaRegs[8] = {static_cast<uint8_t>(r0 >> 24), static_cast<uint8_t>(r0 >> 16), static_cast<uint8_t>(r0 >> 8),
                                  static_cast<uint8_t>(r0),       static_cast<uint8_t>(r1 >> 24), static_cast<uint8_t>(r1 >> 16),
                                  static_cast<uint8_t>(r1 >> 8),  static_cast<uint8_t>(r1)};
    for (size_t i = 0; i < m_sprites.size(); i++) {
        const Sprite &s = m_sprites[i];
        if (static_cast<int>(((r2 << (4 * s.bgPri)) & 0xF0000000u) >> 28) != priority) {
            continue;
        }
        const uint32_t zoomY = (video[0x50000 + s.zoomY * 2] << 8) | video[0x50001 + s.zoomY * 2];
        const uint32_t zoomX = (video[0x50000 + s.zoomX * 2] << 8) | video[0x50001 + s.zoomX * 2];
        if (!zoomX || !zoomY) {
            continue;
        }
        const uint8_t a = alphaRegs[s.alpha];
        const int alpha = (a & 0x80) ? -1 : static_cast<int>(Pal6(0x3F - (a & 0x3F)));
        if constexpr (kSplit) {
            m_splitPriority = priority;
        }
        DrawSprite<kSplit>(s, alpha, zoomX, zoomY, static_cast<uint16_t>(i));
    }
}

// A sprite of `wide` x `high` tiles (the tile numbers counting across, then down), put together unflipped, then drawn
// scaled by the zoom table's slopes (.10 fixed point, 0x400 the tile's own size) and flipped. A pixel is drawn where
// the sprite's order in the list is not below the one drawn there (with z 0: always)
template <bool kSplit>
void PsikyoSh::DrawSprite(const Sprite &s, int alpha, uint32_t zoomX, uint32_t zoomY, uint16_t z) {
    const int w = s.wide * 16, h = s.high * 16;
    for (int ty = 0; ty < s.high; ty++) {
        for (int tx = 0; tx < s.wide; tx++) {
            const uint32_t tile = s.tile + static_cast<uint32_t>(ty * s.wide + tx);
            for (int py = 0; py < 16; py++) {
                for (int px = 0; px < 16; px++) {
                    m_zoomBuffer[(ty * 16 + py) * 256 + tx * 16 + px] = TilePixel(s.depth, tile, px, py);
                }
            }
        }
    }
    const int screenH = static_cast<int>(((static_cast<int64_t>(h) * (0x400 * 0x400)) / zoomY + 0x200) >> 10);
    const int screenW = static_cast<int>(((static_cast<int64_t>(w) * (0x400 * 0x400)) / zoomX + 0x200) >> 10);
    if (!screenW || !screenH) {
        return;
    }
    int sx = s.x, sy = s.y, ex = sx + screenW, ey = sy + screenH;
    int64_t xBase = s.flipX ? static_cast<int64_t>(screenW - 1) * zoomX : 0, yIndex = s.flipY ? static_cast<int64_t>(screenH - 1) * zoomY : 0;
    const int64_t dx = s.flipX ? -static_cast<int64_t>(zoomX) : zoomX, dy = s.flipY ? -static_cast<int64_t>(zoomY) : zoomY;
    if (sx < 0) {
        xBase += -sx * dx;
        sx = 0;
    }
    if (sy < 0) {
        yIndex += -sy * dy;
        sy = 0;
    }
    ex = std::min(ex, kWidth);
    ey = std::min(ey, kHeight);
    if (ex <= sx) {
        return;
    }
    const uint32_t base = static_cast<uint32_t>(s.colour) * 16;
    for (int y = sy; y < ey; y++, yIndex += dy) {
        const uint8_t *src = &m_zoomBuffer[((yIndex >> 10) & 0xFF) * 256];
        uint32_t *dst = &m_picture[y * kWidth];
        uint16_t *pri = &m_z[y * kWidth];
        int64_t xIndex = xBase;
        for (int x = sx; x < ex; x++, xIndex += dx) {
            const uint8_t pix = src[(xIndex >> 10) & 0xFF];
            if (!pix || (z > 0 && z < pri[x])) {
                continue;
            }
            const uint32_t colour = Pen(base + pix);
            if (kSplit && (alpha > 0 || (alpha < 0 && kAlpha.v[pix]))) { // (not where it is wholly seen through)
                tap->Put(m_splitPriority * 6, static_cast<size_t>(y) * kWidth + x, colour);
            }
            if (alpha == 0xFF) {
                dst[x] = colour;
            } else if (alpha >= 0) {
                dst[x] = AlphaBlend(dst[x], colour, static_cast<uint32_t>(alpha));
            } else {
                dst[x] = kAlpha.v[pix] == 0xFF ? colour : AlphaBlend(dst[x], colour, kAlpha.v[pix]);
            }
            if (z > 0) {
                pri[x] = z;
            }
        }
    }
}

} // namespace spelunk

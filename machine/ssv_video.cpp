// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seta's SSV board's picture (machine/ssv.h): the sprite list, whose entries are sprites or rows of a tile layer, drawn
// in the list's order into palette indices, then the palette. As Japhei's Storm Blade port draws it (its
// hw/sbvideo.c), ported from MAME's ssv_v.cpp (BSD-3-Clause; Luca Elia, David Haywood): see THIRD_PARTY_NOTICES.md.
#include "ssv.h"

#include <algorithm>
#include <cstring>

namespace spelunk {

namespace {
    constexpr uint32_t kTiles = 0x30000;
    // (the tile code's high bits from the attribute's 4: their bits reversed, << 16)
    constexpr int kTileCode[16] = {0x00000, 0x80000, 0x40000, 0xc0000, 0x20000, 0xa0000, 0x60000, 0xe0000,
                                   0x10000, 0x90000, 0x50000, 0xd0000, 0x30000, 0xb0000, 0x70000, 0xf0000};
} // namespace

// The tiles: 16 x 8, 8 bits a pixel, the planes in the ROMs' four quarters (each quarter's two bytes of a word)
void Ssv::Decode() {
    m_tiles.assign(static_cast<size_t>(kTiles) * 128, 0);
    constexpr uint32_t kQuarter = 0x600000;
    for (uint32_t t = 0; t < kTiles; t++) {
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 16; x++) {
                const uint32_t row = t * 32 + static_cast<uint32_t>(y) * 4 + static_cast<uint32_t>(x >> 3) * 2;
                const int bit = 7 - (x & 7);
                uint8_t pen = 0;
                // (the planes, the highest first: Q3+8, Q3+0, Q2+8, Q2+0, Q1+8, Q1+0, Q0+8, Q0+0)
                for (int p = 0; p < 8; p++) {
                    const uint32_t quarter = static_cast<uint32_t>(3 - (p >> 1));
                    const uint32_t high = (p & 1) ? 0 : 1;
                    const uint8_t b = gfx[quarter * kQuarter + row + high];
                    pen = static_cast<uint8_t>(pen | ((b >> bit) & 1) << (7 - p));
                }
                m_tiles[static_cast<size_t>(t) * 128 + static_cast<size_t>(y) * 16 + static_cast<size_t>(x)] = pen;
            }
        }
    }
}

uint16_t Ssv::Sprite(uint32_t i) const {
    const size_t at = (i & 0x1FFFF) * 2;
    return static_cast<uint16_t>(m_sprites[at] | m_sprites[at + 1] << 8);
}

template <bool kSplit>
void Ssv::GfxLine(const Rect &clip, int gfxMode, uint32_t code, uint32_t color, bool flipX, bool flipY, int baseX, bool shadow,
                  int realLine, int line) {
    static constexpr uint8_t kMask[8] = {0x3f, 0xff, 0x3f, 0xff, 0x0f, 0xf0, 0x3f, 0xff};
    static constexpr uint8_t kShift[8] = {0, 0, 0, 0, 0, 4, 0, 0};
    if (realLine < clip.minY || realLine > clip.maxY) {
        return;
    }
    const uint8_t *src = &m_tiles[static_cast<size_t>(code % kTiles) * 128 + static_cast<size_t>(flipY ? 7 - line : line) * 16];
    const uint32_t realColor = 64 * (color % 512);
    const uint8_t mask = kMask[gfxMode & 7], shift = kShift[gfxMode & 7];
    uint16_t *dest = &m_indices[static_cast<size_t>(realLine) * kWidth];
    const int x0 = flipX ? baseX + 15 : baseX, x1 = flipX ? baseX - 1 : x0 + 16, dx = flipX ? -1 : 1;
    int col = 0;
    for (int sx = x0; sx != x1; sx += dx, col++) {
        const uint8_t pen = static_cast<uint8_t>((src[col] & mask) >> shift);
        if (pen && sx >= clip.minX && sx <= clip.maxX) {
            if (shadow) {
                dest[sx] = static_cast<uint16_t>(((dest[sx] & m_shadowMask) | (pen << m_shadowShift)) & 0x7FFF);
            } else {
                dest[sx] = static_cast<uint16_t>((realColor + pen) & 0x7FFF);
                if constexpr (kSplit) { // (a shadow is left to the layer it falls on)
                    tap->Put(m_splitRun, static_cast<size_t>(realLine) * kWidth + sx, PaletteColour(dest[sx]));
                }
            }
        }
    }
}

void Ssv::TileAt(int x, int y, int size, int page, int &code, int &attr, bool &flipX, bool &flipY) const {
    const uint32_t index = static_cast<uint32_t>(page * (size * ((0x1000 / 0x200) / 2)) + ((x & ((size - 1) & ~0xF)) << 2) +
                                                 ((y & ((0x200 - 1) & ~0xF)) >> 3));
    code = Sprite(index);
    attr = Sprite(index + 1);
    code += kTileCode[(attr & 0x3C00) >> 10];
    flipY = (attr & 0x4000) != 0;
    flipX = (attr & 0x8000) != 0;
    if ((Scroll(0x74) & 0x1000) && !(Scroll(0x74) & 0x2000)) {
        flipX = !flipX;
    }
    if ((Scroll(0x74) & 0x4000) && !(Scroll(0x74) & 0x2000)) {
        flipY = !flipY;
    }
}

// A tile layer's row 64 pixels high, at inY, with the scroll registers' set scrollReg
template <bool kSplit>
void Ssv::RowOf64(const Rect &clipIn, int inY, int scrollReg) {
    scrollReg &= 7;
    inY = (inY & 0x1FF) - (inY & 0x200);
    Rect area = {0, 0x20 * 0x10, inY, inY + 0x8 * 0x8};
    if (area.minX > clipIn.maxX || area.minY > clipIn.maxY || area.maxX < clipIn.minX || area.maxY < clipIn.minY) {
        return;
    }
    area.minX = std::max(area.minX, clipIn.minX);
    area.maxX = std::min(area.maxX, clipIn.maxX);
    area.minY = std::max(area.minY, clipIn.minY);
    area.maxY = std::min(area.maxY, clipIn.maxY);
    for (int line = area.minY; line <= area.maxY; line++) {
        const Rect clip = {area.minX, area.maxX, line, line};
        int scrollX = m_scroll[scrollReg * 4 + 0], scrollY = m_scroll[scrollReg * 4 + 1];
        const int unknown = m_scroll[scrollReg * 4 + 2], mode = m_scroll[scrollReg * 4 + 3];
        if ((mode & 0xE000) == 0) {
            return;
        }
        const int size = 1 << (8 + ((mode & 0xE000) >> 13));
        const int page = (scrollX & 0x7FFF) / size;
        scrollY += inY;
        scrollY += (Scroll(0x70) & 0x1FF) - (Scroll(0x70) & 0x200) + Scroll(0x6A) + 2;
        if ((unknown & 0x05FF) == 0x0440) {
            scrollX += -0x10;
        }
        if ((unknown & 0x05FF) == 0x0401) {
            scrollX += -0x20;
        }
        const int realY = scrollY + (line - inY);
        if (mode & 0x1000) {
            const uint32_t base = static_cast<uint32_t>(((mode & 0xFF) * 0x400) / 2);
            scrollX += Sprite(base + static_cast<uint32_t>(realY & 0x1FF));
        }
        int x = scrollX;
        for (int sx = -(scrollX & 0xF); sx <= clip.maxX; sx += 0x10) {
            int code, attr;
            bool flipX, flipY;
            TileAt(x, realY, size, page, code, attr, flipX, flipY);
            const int tileLine = realY & 0xF;
            const int realCode = flipY ? ((tileLine & 8) ? code : code + 1) : ((tileLine & 8) ? code + 1 : code);
            GfxLine<kSplit>(clip, (mode & 0x0700) >> 8, static_cast<uint32_t>(realCode), static_cast<uint32_t>(attr), flipX, flipY, sx,
                    (mode & 0x0800) != 0, line, tileLine & 7);
            x += 0x10;
        }
    }
}

// The scene's runs (port/scene_split.h): the list's entries that follow one another and are of one kind are one layer
// ("rows" of one tile layer's scroll set, or sprites); past the last number the rest join it
void Ssv::SplitRun(int kind) {
    if (tap && (m_splitKinds.empty() || (m_splitKinds.back() != kind && m_splitKinds.size() < kSplitRuns))) {
        m_splitKinds.push_back(kind);
    }
    m_splitRun = m_splitKinds.empty() ? 0 : static_cast<int>(m_splitKinds.size()) - 1;
}

template <bool kSplit>
void Ssv::DrawSprites(const Rect &clip) {
    for (uint32_t g = 0; g < 0x2000 / 2; g += 4) {
        const int sprite = Sprite(g + 1);
        if (sprite & 0x8000) {
            break;
        }
        uint32_t loc = static_cast<uint32_t>(sprite & 0x7FFF) * 4;
        const int tilemapsOffsY = (Sprite(loc + 3) & 0x1FF) - (Sprite(loc + 3) & 0x200);
        const int mode = Sprite(g + 0);
        const int localNum = mode & 0x1F;
        for (int count = 0; count <= localNum; count++, loc += 4) {
            if (loc >= 0x40000 / 2) {
                break;
            }
            int sx = Sprite(loc + 2), sy = Sprite(loc + 3);
            const bool useLocal = (Scroll(0x76) & 0x4000) != 0;
            int xNum = useLocal ? (sx & 0x0C00) : (mode & 0x0C00);
            int yNum = useLocal ? (sy & 0x0C00) : (mode & 0x0300) << 2;
            const int depth = useLocal ? (sx & 0xF000) : (mode & 0xF000);
            if (Sprite(loc + 0) <= 7 && Sprite(loc + 1) == 0 && xNum == 0 && yNum == 0x0C00) {
                // (a tile layer's row)
                const int scroll = Sprite(loc + 0);
                if (Scroll(0x76) & 0x1000) {
                    sy -= 0x20;
                } else if (Scroll(0x7A) & 0x0800) {
                    sy += (Scroll(0x7A) & 0x1000) ? -tilemapsOffsY : tilemapsOffsY;
                }
                if (localNum != 0 && Sprite(loc + 0) != 0) {
                    if constexpr (kSplit) {
                        SplitRun(scroll & 7);
                    }
                    RowOf64<kSplit>(clip, sy, scroll);
                }
                continue;
            }
            int code = Sprite(loc + 0);
            const int attr = Sprite(loc + 1);
            code += kTileCode[(attr & 0x3C00) >> 10];
            bool flipY = (attr & 0x4000) != 0, flipX = (attr & 0x8000) != 0;
            if ((Scroll(0x74) & 0x1000) && !(Scroll(0x74) & 0x2000)) {
                flipX = !flipX;
            }
            if ((Scroll(0x74) & 0x4000) && !(Scroll(0x74) & 0x2000)) {
                flipY = !flipY;
            }
            const int gfxMode = (depth & 0x7000) >> 12;
            const bool shadow = (depth & 0x8000) != 0;
            const int scrollReg = (mode & 0x00E0) >> 4;
            sx += Sprite(g + 2) + m_scroll[scrollReg + 0x40 / 2];
            sy += Sprite(g + 3) + m_scroll[scrollReg + 0x42 / 2];
            sx = (sx & 0x1FF) - (sx & 0x200);
            sy = (sy & 0x1FF) - (sy & 0x200);
            const int spritesOffsX = (Scroll(0x74) & 0x7F) - (Scroll(0x74) & 0x80);
            const int spritesOffsY = -((Scroll(0x70) & 0x1FF) - (Scroll(0x70) & 0x200) + Scroll(0x6A) + 1);
            if (Scroll(0x74) & 0x4000) {
                sy = -sy;
                if (!(Scroll(0x74) & 0x8000)) {
                    sy -= 0x10;
                }
            }
            if (Scroll(0x74) & 0x1000) {
                sx = -sx + 0x100;
            }
            xNum = 1 << (xNum >> 10);
            yNum = 1 << (yNum >> 10);
            if (Scroll(0x7A) == 0x7140) {
                sx = spritesOffsX + sx;
                sy = spritesOffsY - sy;
            } else if (Scroll(0x7A) & 0x0800) {
                sx = spritesOffsX + sx - (xNum * 8);
                sy = spritesOffsY - sy - (yNum * 8) / 2;
            } else {
                sx = spritesOffsX + sx;
                sy = spritesOffsY - sy - (yNum * 8);
            }
            if (xNum == 2 && yNum == 4) {
                code &= ~7;
            }
            // (the sprite's tiles, 16 x 8 each, xNum across and yNum down)
            if constexpr (kSplit) {
                SplitRun(kSplitSprites);
            }
            const int xs = flipX ? xNum - 1 : 0, xe = flipX ? -1 : xNum, xi = flipX ? -1 : 1;
            const int ys = flipY ? yNum - 1 : 0, ye = flipY ? -1 : yNum, yi = flipY ? -1 : 1;
            for (int x = xs; x != xe; x += xi) {
                for (int y = ys; y != ye; y += yi) {
                    for (int line = 0; line < 8; line++) {
                        GfxLine<kSplit>(clip, gfxMode, static_cast<uint32_t>(code), static_cast<uint32_t>(attr), flipX, flipY, sx + x * 16,
                                shadow, sy + y * 8 + line, line);
                    }
                    code++;
                }
            }
        }
    }
}

template <bool kSplit>
void Ssv::Compose() {
    if (m_tiles.empty()) {
        return;
    }
    m_shadowShift = (Scroll(0x76) & 0x0080) ? 15 - 4 : 15 - 2;
    m_shadowMask = (1 << m_shadowShift) - 1;
    std::fill(m_indices.begin(), m_indices.end(), 0);
    if constexpr (kSplit) {
        m_splitKinds.clear();
        tap->Begin(kWidth, kHeight);
        tap->backdrop = PaletteColour(0);
    }
    const Rect screen = {0, screenWidth - 1, 0, kHeight - 1};
    Rect clip;
    clip.minX = (screen.maxX / 2 + Scroll(0x62)) * 2 - Scroll(0x64) * 2 + 2;
    clip.maxX = (screen.maxX / 2 + Scroll(0x62)) * 2 - Scroll(0x62) * 2 + 1;
    clip.minY = (screen.maxY + Scroll(0x6A)) - Scroll(0x6C) + 1;
    clip.maxY = (screen.maxY + Scroll(0x6A)) - Scroll(0x6A);
    clip.minX = std::max(clip.minX, screen.minX);
    clip.maxX = std::min(clip.maxX, screen.maxX);
    clip.minY = std::max(clip.minY, screen.minY);
    clip.maxY = std::min(clip.maxY, screen.maxY);
    if (clip.minX <= clip.maxX && clip.minY <= clip.maxY) {
        for (int sy = 0; sy <= kHeight - 1; sy += 0x40) {
            if constexpr (kSplit) {
                SplitRun(kSplitBack);
            }
            RowOf64<kSplit>(clip, sy, 0);
        }
        DrawSprites<kSplit>(clip);
    }
    // (the palette: a colour a 32-bit entry, 0x00RRGGBB, made red in the low byte)
    for (int y = 0; y < kHeight; y++) {
        for (int x = 0; x < kWidth; x++) {
            uint32_t &out = m_picture[static_cast<size_t>(y) * kWidth + static_cast<size_t>(x)];
            if (x >= screenWidth) {
                out = 0xFF000000u;
                continue;
            }
            out = PaletteColour(m_indices[static_cast<size_t>(y) * kWidth + static_cast<size_t>(x)]);
        }
    }
}

void Ssv::Draw() {
    tap ? Compose<true>() : Compose<false>();
}

void Ssv::Picture(uint32_t *out) const {
    std::memcpy(out, m_picture.data(), m_picture.size() * 4);
}

} // namespace spelunk

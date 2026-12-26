// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The memory's layout, the scrolls and their offsets, the priorities and the order of drawing are as MAME's gp9001.cpp
// and toaplan_txtilemap.cpp describe them (BSD-3-Clause; Quench, David Haywood, Yochizo).
#include "gp9001.h"

#include "../runtime/state.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace spelunk {

namespace {
    // The offsets every Toaplan game's board adds to what is written to the scroll registers (MAME's for the original
    // games): each layer's across and down, and the sprites'
    constexpr int kLayerDx[3] = {-0x1D6, -0x1D8, -0x1DA};
    constexpr int kLayerDy = -0x1EF;
    constexpr int kSpriteDx = -0x1CC, kSpriteDy = -0x1EF;

    uint32_t Colour(uint16_t c) {
        const uint32_t r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
        return 0xFF000000u | (((b << 3) | (b >> 2)) << 16) | (((g << 3) | (g >> 2)) << 8) | ((r << 3) | (r >> 2));
    }
    // The curve's brightness for each of the 256 values y can take, worked out once: 2,048 palette entries a frame
    // ran std::pow for each, while the curve is the same every time
    uint32_t Brightness(uint32_t y) {
        static const std::array<uint32_t, 256> table = [] {
            std::array<uint32_t, 256> values{};
            for (uint32_t y = 0; y < values.size(); y++) {
                values[y] = static_cast<uint32_t>(255.0 * std::pow(y / 255.0, 0.8));
            }
            return values;
        }();
        return table[y];
    }
    // A colour (Colour's) in shades of `tint` (0xRRGGBB) by its brightness, lifted a little (to the power 0.8: dim
    // silver needles show): black up to the tint at 210, then up to halfway to white, so an orb's orange rim, yellow
    // body and white core stay three shades of it
    uint32_t Tinted(uint32_t c, uint32_t tint) {
        const uint32_t y = ((c & 0xFF) * 77 + ((c >> 8) & 0xFF) * 150 + ((c >> 16) & 0xFF) * 29) >> 8;
        const uint32_t l = Brightness(y);
        auto shade = [l](uint32_t t) { return l < 210 ? t * l / 210 : t + (255 - t) * (l - 210) / 90; };
        return 0xFF000000u | shade(tint & 0xFF) << 16 | shade((tint >> 8) & 0xFF) << 8 | shade(tint >> 16);
    }
    uint16_t SignExtend9(uint16_t v) {
        return (v & 0x8000) ? static_cast<uint16_t>(v | 0xFE00) : static_cast<uint16_t>(v & 0x1FF);
    }
} // namespace

Gp9001::Gp9001()
    : vram(0x2000, 0)
    , spriteBuffer(0x400, 0)
    , palette(0x800, 0)
    , textRam(0x1000, 0)
    , lineSelect(0x800, 0)
    , lineScroll(0x100, 0)
    , textExtra(0x700, 0) {
    Reset();
}

void Gp9001::Reset() {
    address = 0;
    reg = 0;
    lastRead = 0;
    std::memset(scroll, 0, sizeof scroll);
    std::memset(flip, 0, sizeof flip);
    // (the scroll registers as the chip's reset leaves them: each 0 written, the sprites' with their offset)
    spriteScroll[0] = SignExtend9(static_cast<uint16_t>(kSpriteDx));
    spriteScroll[1] = SignExtend9(static_cast<uint16_t>(kSpriteDy));
}

void Gp9001::SetSpriteClockBudget(uint32_t clocks) {
    m_spriteClockBudget = clocks;
}

uint32_t Gp9001::SpriteClockBudget() const {
    return m_spriteClockBudget;
}

void Gp9001::ResetSpriteClockBudget() {
    m_spriteClockBudget = kDefaultSpriteClockBudget;
}

uint16_t Gp9001::Read(uint32_t offset, bool sideRun) {
    switch (offset & 0xC) {
    case 0x4: {
        const uint16_t at = address & 0x1FFF;
        const uint16_t value = vram[at >= 0x1C00 ? at - 0x400 : at];
        if (!sideRun) {
            address++;
            lastRead = value;
        }
        return value;
    }
    default: return 0xFFFF; // (the status at 0xC is the board's: it knows the time)
    }
}

void Gp9001::Write(uint32_t offset, uint16_t value, uint16_t mask) {
    switch (offset & 0xC) {
    case 0x0: address = static_cast<uint16_t>((address & ~mask) | (value & mask)); break;
    case 0x4: {
        uint16_t at = address & 0x1FFF;
        address++;
        if (at >= 0x1C00) {
            at -= 0x400;
        }
        vram[at] = static_cast<uint16_t>((vram[at] & ~mask) | (value & mask));
        if (at >= 0x1800) {
            spriteWrites++;
        }
        break;
    }
    case 0x8:
        if (mask & 0x00FF) {
            reg = value & 0x8F;
        }
        break;
    case 0xC: ScrollWrite(value, mask); break;
    default: break;
    }
}

void Gp9001::ScrollWrite(uint16_t value, uint16_t mask) {
    const bool flipped = reg & 0x80;
    const unsigned which = reg & 0x7F;
    auto combine = [&](uint16_t &into, uint16_t v) { into = static_cast<uint16_t>((into & ~mask) | (v & mask)); };
    if (which < 6) {
        const unsigned layer = which >> 1, axis = which & 1;
        combine(scroll[layer][axis], value);
        flip[layer] = static_cast<uint8_t>(flipped ? flip[layer] | (1 << axis) : flip[layer] & ~(1 << axis));
    } else if (which < 8) {
        // (the sprites': the offset added to what is written, then 9 bits sign-extended)
        const unsigned axis = which & 1;
        const int offset = axis ? kSpriteDy : kSpriteDx;
        combine(spriteScroll[axis], static_cast<uint16_t>(value + offset));
        spriteScroll[axis] = SignExtend9(spriteScroll[axis]);
        flip[3] = static_cast<uint8_t>(flipped ? flip[3] | (1 << axis) : flip[3] & ~(1 << axis));
    }
    // (0x0E and 0x0F also answer the blank's interrupt: the board's, machine/toaplan2.cpp)
}

// The text tiles as the 68000 wrote them, a word at a time: 4 bits a pixel, a row two words; in a word, the pixels are
// the low byte's low half, its high half, then the high byte's (MAME's layout for Batrider's RAM tiles)
void Gp9001::TextTilesFromRam(const uint8_t *bigEndian, size_t bytes) {
    textPixels.resize(bytes * 2);
    for (size_t n = 0; n + 1 < bytes; n += 2) {
        // (a word's low byte first: the game copies its font from ROM with each word's bytes swapped, so this is the
        // ROM's own order, as MAME's layout reads RAM held low byte first)
        const uint8_t high = bigEndian[n], low = bigEndian[n + 1];
        textPixels[n * 2] = low >> 4;
        textPixels[n * 2 + 1] = low & 15;
        textPixels[n * 2 + 2] = high >> 4;
        textPixels[n * 2 + 3] = high & 15;
    }
}

void Gp9001::WriteTextGfx(uint32_t wordIndex, uint16_t value, uint16_t mask) {
    uint16_t &into = textGfxRam[wordIndex];
    into = static_cast<uint16_t>((into & ~mask) | (value & mask));
    const uint8_t low = static_cast<uint8_t>(into & 0xFF);
    textPixels[wordIndex * 2] = low >> 4;
    textPixels[wordIndex * 2 + 1] = low & 15;
}

void Gp9001::LatchSprites() {
    std::memcpy(spriteBuffer.data(), vram.data() + 0x1800, 0x400 * 2);
}

void Gp9001::Draw(uint32_t *out, SceneTap *tap) const {
    static thread_local std::vector<uint16_t> pens;
    pens.resize(kWidth * kHeight);
    if (tap) {
        tap->Begin(kWidth, kHeight);
        tap->palette = palette;
    }
    DrawPens(pens.data(), tap);
    Colours(pens.data(), palette.data(), out, bulletTint);
}

void Gp9001::PaletteColours(const uint16_t *palette, uint32_t *out, uint32_t tint) {
    // (from 0x800: the same entries in shades of the bullets' tint, for the pens drawn with bit 11 set: bulletTiles)
    for (unsigned n = 0; n < 0x800; n++) {
        out[n] = Colour(palette[n]);
    }
    for (unsigned n = 0; n < 0x800; n++) {
        out[0x800 + n] = tint ? Tinted(out[n], tint) : out[n];
    }
}

void Gp9001::Colours(const uint16_t *pens, const uint16_t *palette, uint32_t *out, uint32_t tint) {
    uint32_t colours[0x1000];
    PaletteColours(palette, colours, tint);
    for (size_t n = 0; n < static_cast<size_t>(kWidth) * kHeight; n++) {
        out[n] = colours[pens[n] & 0xFFF];
    }
}

template <bool kSplit>
void Gp9001::ComposePens(uint16_t *pens, SceneTap *tap, int base, int step, int16_t *front) const {
    // The picture as palette entries and the priority each pixel was drawn with (MAME's: entry 0 and 0 to begin)
    static thread_local std::vector<uint8_t> pri;
    std::fill(pens, pens + kWidth * kHeight, 0);
    pri.assign(kWidth * kHeight, 0);
    spritesTruncated = 0;
    spritesNotStarted = 0;
    spritePiecesDropped = 0;
    spriteClocksUsed = 0;
    const uint32_t tiles = static_cast<uint32_t>(pixels.size() / 64);

    // The three layers, back to front. A tile's priority (bits 8-11 of its first word, the lowest bit not counted) is
    // drawn over what has the same or less
    for (int layer = 0; layer < 3; layer++) {
        const uint16_t *ram = vram.data() + layer * 0x800;
        const int sx = static_cast<int16_t>(scroll[layer][0]) + kLayerDx[layer];
        const int sy = static_cast<int16_t>(scroll[layer][1]) + kLayerDy;
        for (int y = 0; y < kHeight; y++) {
            const int ry = (y + sy) & 0x1FF;
            for (int x = 0; x < kWidth; x++) {
                const int rx = (x + sx) & 0x1FF;
                const unsigned index = static_cast<unsigned>((ry >> 4) * 32 + (rx >> 4));
                const uint16_t attributes = ram[index * 2];
                const uint32_t tile = ram[index * 2 + 1];
                if (!tiles) {
                    continue;
                }
                uint32_t piece = tile * 4 + ((ry >> 3) & 1) * 2 + ((rx >> 3) & 1);
                if (banked) {
                    piece = (static_cast<uint32_t>(objectBank[(piece >> 15) & 7]) << 15) | (piece & 0x7FFF);
                }
                piece %= tiles;
                const uint8_t pixel = pixels[piece * 64 + (ry & 7) * 8 + (rx & 7)];
                if (!(pixel & 15)) {
                    continue;
                }
                const uint8_t p = static_cast<uint8_t>((attributes >> 8) & 0x0E);
                const size_t at = static_cast<size_t>(y) * kWidth + x;
                const uint16_t pen = static_cast<uint16_t>(((attributes & 0x7F) << 4) | pixel);
                const int into = base + step * (p * 4 + layer);
                if constexpr (kSplit) {
                    tap->Put(into, at, pen);
                }
                if (p >= pri[at]) {
                    pens[at] = pen;
                    pri[at] = p;
                    if (kSplit && front) {
                        front[at] = static_cast<int16_t>(into);
                    }
                }
            }
        }
    }

    // The sprites, in the list's order: each drawn over what has the same priority or less. Each list entry charges 8
    // of the budget's clocks and each 8 x 8 piece 32; an entry or piece that would go past the budget is not drawn,
    // and the rest of the list is not either
    {
        uint64_t clocks = 0;
        const uint64_t budget = m_spriteClockBudget;
        const uint16_t *list = spriteBuffer.data();
        int oldX = -static_cast<int>(spriteScroll[0]) & 0x1FF, oldY = -static_cast<int>(spriteScroll[1]) & 0x1FF;
        uint32_t drawn = 0;
        auto countEnabled = [&](unsigned from) {
            uint32_t count = 0;
            for (unsigned at = from; at < 0x400; at += 4) {
                if (list[at] & 0x8000) {
                    count++;
                }
            }
            return count;
        };
        for (unsigned offs = 0; offs < 0x400; offs += 4) {
            if (clocks + 8 > budget) {
                spritesNotStarted = countEnabled(offs);
                break;
            }
            clocks += 8;
            const uint16_t attributes = list[offs];
            if (!(attributes & 0x8000)) {
                continue;
            }
            drawn++;
            // (Sorcer Striker's board as the Raizing FPGA core draws it: each sprite a priority higher, 15 wrapping to 0)
            const uint8_t priority = static_cast<uint8_t>(((attributes >> 8) + (spritePriorityUp ? 1 : 0)) & 0x0F);
            uint32_t code = (static_cast<uint32_t>(attributes & 3) << 16) | list[offs + 1];
            const uint32_t colour = (attributes >> 2) & 0x3F;
            const uint16_t bullet = bulletTint && code < bulletTiles.size() && bulletTiles[code] ? 0x800 : 0;
            const int width = ((list[offs + 2] & 0x0F) + 1) * 8, height = ((list[offs + 3] & 0x0F) + 1) * 8;
            int bx, by;
            if (!(attributes & 0x4000)) {
                bx = ((list[offs + 2] >> 7) - spriteScroll[0]) & 0x1FF;
                by = ((list[offs + 3] >> 7) - spriteScroll[1]) & 0x1FF;
            } else {
                // (a sprite placed from the one before it)
                bx = (oldX + (list[offs + 2] >> 7)) & 0x1FF;
                by = (oldY + (list[offs + 3] >> 7)) & 0x1FF;
            }
            oldX = bx;
            oldY = by;
            bool flipX = attributes & 0x1000, flipY = attributes & 0x2000;
            if (flipX) {
                bx -= 7;
                if (bx >= 0x1C0) {
                    bx -= 0x200;
                }
            } else if (bx >= 0x180) {
                bx -= 0x200;
            }
            if (flipY) {
                by -= 7;
                if (by >= 0x1C0) {
                    by -= 0x200;
                }
            } else if (by >= 0x180) {
                by -= 0x200;
            }
            if (flip[3] & 1) {
                bx = 320 - bx;
            }
            if (flip[3] & 2) {
                by = 240 - by;
            }
            flipX ^= (flip[3] & 1) != 0;
            flipY ^= (flip[3] & 2) != 0;
            bool over = false;
            uint32_t pieces = 0;
            for (int dy = 0; dy < height && !over; dy += 8) {
                const int py = flipY ? by - dy : by + dy;
                for (int dx = 0; dx < width; dx += 8) {
                    if (clocks + 32 > budget) {
                        over = true;
                        break;
                    }
                    clocks += 32;
                    pieces++;
                    const int px = flipX ? bx - dx : bx + dx;
                    if (tiles) {
                        const uint32_t piece = banked ? (static_cast<uint32_t>(objectBank[(code >> 15) & 7]) << 15) | (code & 0x7FFF) : code;
                        const uint8_t *src = &pixels[static_cast<size_t>(piece % tiles) * 64];
                        for (int yy = 0; yy < 8; yy++) {
                            const int y = py + (flipY ? 7 - yy : yy);
                            if (y < 0 || y >= kHeight) {
                                continue;
                            }
                            for (int xx = 0; xx < 8; xx++) {
                                const int x = px + (flipX ? 7 - xx : xx);
                                if (x < 0 || x >= kWidth) {
                                    continue;
                                }
                                const size_t at = static_cast<size_t>(y) * kWidth + x;
                                const uint8_t pixel = src[yy * 8 + xx];
                                const int into = base + step * (priority * 4 + 3);
                                if (kSplit && (pixel & 15)) {
                                    tap->Put(into, at, bullet | (colour << 4) | pixel);
                                }
                                if (priority >= pri[at] && (pixel & 15)) {
                                    pens[at] = static_cast<uint16_t>(bullet | (colour << 4) | pixel);
                                    pri[at] = priority;
                                    if (kSplit && front) {
                                        front[at] = static_cast<int16_t>(into);
                                    }
                                }
                            }
                        }
                    }
                    code++;
                }
            }
            if (over) {
                spritesTruncated++;
                const uint32_t totalPieces = static_cast<uint32_t>(width / 8) * static_cast<uint32_t>(height / 8);
                spritePiecesDropped = totalPieces - pieces;
                spritesNotStarted = countEnabled(offs + 4);
                break;
            }
        }
        spriteClocksUsed = static_cast<uint32_t>(clocks);
        spritesDrawn = drawn;
    }

    // The text layer, above everything: for each line, the layer's row chosen for it (its line select), scrolled
    // across by that row's scroll; its colours from 1,024 on
    if (hasText) {
        const uint32_t textTiles = static_cast<uint32_t>(textPixels.size() / 64);
        const bool mirrored = !(lineSelect[0] & 0x8000);
        for (int y = 0; y < kHeight; y++) {
            const int row = lineSelect[y] & 0xFF;
            const int scrollX = lineScroll[row];
            for (int x = 0; x < kWidth; x++) {
                // (mirrored across: MAME's flipped tilemap, read from the other end. No game is known to show it)
                const int sx = mirrored ? kWidth - 1 - x : x;
                const int rx = (sx - textDx + scrollX) & 0x1FF;
                const uint16_t entry = textRam[(row >> 3) * 64 + (rx >> 3)];
                const uint32_t tile = entry & 0x3FF;
                if (tile >= textTiles) {
                    continue;
                }
                const uint8_t pixel = textPixels[tile * 64 + (row & 7) * 8 + (rx & 7)];
                if (pixel & 15) {
                    const size_t at = static_cast<size_t>(y) * kWidth + x;
                    pens[at] = static_cast<uint16_t>(0x400 + ((entry >> 10) << 4) + pixel);
                    if constexpr (kSplit) {
                        tap->Put(kSplitText, at, pens[at]);
                    }
                    if (kSplit && front) {
                        front[at] = kSplitText;
                    }
                }
            }
        }
    }

}

void Gp9001::DrawPens(uint16_t *pens, SceneTap *tap, int base, int step, int16_t *front) const {
    tap ? ComposePens<true>(pens, tap, base, step, front) : ComposePens<false>(pens, tap, base, step, front);
}

void Gp9001::Serialize(Archive &ar) {
    ar.Mark(0x47503930);
    ar.Vec(vram);
    ar.Vec(spriteBuffer);
    ar.Vec(palette);
    ar.Vec(textRam);
    ar.Vec(lineSelect);
    ar.Vec(lineScroll);
    ar.Vec(textExtra);
    ar.Pod(address);
    ar.Pod(reg);
    ar.Pod(scroll);
    ar.Pod(spriteScroll);
    ar.Pod(flip);
    ar.Pod(spriteWrites);
    ar.Pod(lastRead);
    if (banked) {
        ar.Pod(objectBank);
        ar.Vec(textPixels);
    }
    if (!textGfxRam.empty()) {
        ar.Vec(textGfxRam);
        if (!ar.Saving()) {
            textPixels.resize(textGfxRam.size() * 2);
            for (size_t n = 0; n < textGfxRam.size(); n++) {
                const uint8_t low = static_cast<uint8_t>(textGfxRam[n] & 0xFF);
                textPixels[n * 2] = low >> 4;
                textPixels[n * 2 + 1] = low & 15;
            }
        }
    }
}

} // namespace spelunk

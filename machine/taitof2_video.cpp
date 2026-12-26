// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The picture of Taito's F2 board (taitof2.h). The layers and where they stand are as MAME's tc0100scn.cpp draws them,
// the sprite list's words as its taito_f2_v.cpp reads them, and the mixing as its tc0360pri.cpp and taito_f2_v.cpp tell it
// (BSD-3-Clause; Nicola Salmoria, David Graves, Bryan McPhail). What the sprite chip does when, how it zooms and which
// way each blend goes is as Arcade-TaitoF2_MiSTer has it (Martin Donlon; the facts only).
#include "taitof2.h"

#include <algorithm>

namespace spelunk {

namespace {
    // The sprite chip's own space, 512 x 256: the screen's top left corner in it, and with the picture turned over
    constexpr int kSpriteWide = 512, kSpriteHigh = 256, kSpriteLeft = 99, kSpriteLeftOver = 93, kSpriteTop = 16;
    uint32_t Colour(uint32_t c) { // (four bits of each, red on top; the lowest four unused)
        return 0xFF000000u | (((c >> 12) & 15) * 0x11) | (((c >> 8) & 15) * 0x1100) | (((c >> 4) & 15) * 0x110000);
    }
    // One side of a tile gone through at a zoom, from the fraction the tile before it left: a pixel is drawn each time
    // the count passes 256
    template <typename Each>
    unsigned Zoomed(uint32_t &from, uint32_t zoom, Each &&each) {
        unsigned drawn = 0;
        for (unsigned pixel = 0; pixel < 16; pixel++) {
            const uint32_t next = (from + zoom) & 0x1FF;
            const bool passed = (next ^ from) & 0x100;
            each(pixel, drawn, passed);
            drawn += passed;
            from = next;
        }
        return drawn;
    }
} // namespace

// --- the sprite chip ---
//
// An entry is eight words: 0 the tile, 1 the zoom (Y in the high byte), 2 X and 3 Y with what they are counted from in
// X's top bits, or a command (bit 15 of word 3; what it says is word 5), 4 the colour, the flips and how the tile goes on
// from the one before it, 6 and 7 where it goes, written there by the chip as the blank begins.

void TaitoF2::PlaceSprites() {
    const uint32_t bank = ((m_reader.control & 1) << 14) | ((m_reader.control & 0x400) << 3);
    for (uint32_t entry = 0; entry < 1024; entry++) {
        const uint32_t at = bank | (entry * 8);
        const uint16_t wordX = m_sprites[at + 2];
        const uint16_t x = wordX & 0xFFF, y = m_sprites[at + 3] & 0xFFF;
        if (wordX & 0x2000) {
            m_reader.masterX = x;
            m_reader.masterY = y;
        }
        if (wordX & 0x1000) {
            m_reader.extraX = x;
            m_reader.extraY = y;
        }
        uint32_t toX = x, toY = y;
        if (!(wordX & 0x8000)) {
            toX += m_reader.masterX;
            toY += m_reader.masterY;
            if (!(wordX & 0x4000)) {
                toX += m_reader.extraX;
                toY += m_reader.extraY;
            }
        }
        m_sprites[at + 6] = toX & 0xFFF;
        m_sprites[at + 7] = toY & 0xFFF;
    }
}

// The entries the chip has come to by `tick` of the frame
void TaitoF2::ReadSprites(uint64_t tick) {
    if (tick <= kPlacedTicks) {
        return;
    }
    // (an entry is read within its first 36 ticks, when the CPU cannot get at it)
    const uint64_t due = std::min<uint64_t>(kListed, (tick - kPlacedTicks + 255 - 18) / 256);
    while (m_read < due) {
        ReadSprite(m_read++);
    }
}

void TaitoF2::ReadSprite(uint32_t entry) {
    Reader &r = m_reader;
    auto bank = [](uint32_t control) { return ((control & 1) << 14) | ((control & 0x400) << 3); };
    const uint32_t at = bank(r.control) | (entry * 8);
    const uint16_t flags = m_sprites[at + 3];
    uint16_t how = m_sprites[at + 4];
    if (flags & 0x8000) {
        // (the command's own words are read where the flags' bank bits say)
        const uint32_t there = bank(flags) | (entry * 8);
        how = m_sprites[there + 4];
        r.control = m_sprites[there + 5];
        m_flip[0] = r.control & 0x2000;
    }
    const uint32_t now = bank(r.control) | (entry * 8);
    const uint16_t zoom = m_sprites[at + 1];
    const bool starts = !r.inGroup;
    r.inGroup = (how >> 11) & 1;
    if (starts) {
        r.baseY = m_sprites[now + 7] & 0xFFF;
        r.zoomX = zoom & 0xFF ? 255 - (zoom & 0xFF) : 0x100;
        r.zoomY = zoom >> 8 ? 255 - (zoom >> 8) : 0x100;
    }
    const bool nextRow = how & 0x1000, nextColumn = how & 0x8000;
    r.y = static_cast<uint16_t>((nextRow ? r.y + r.rows : r.baseY) & 0xFFF);
    // (what a tile's rows leave of the count goes on into the next tile, whatever it is: the chip never clears it)
    if (nextColumn) {
        r.x = static_cast<uint16_t>((r.x + r.columns) & 0xFFF);
    } else if (!(how & 0x4000)) {
        r.x = m_sprites[now + 6] & 0xFFF;
    }
    if (!(how & 0x0400)) {
        r.colour = static_cast<uint8_t>(how);
    }
    // (a tile below another of its column starts where the column did; one that starts a column carries on from the last)
    if (nextColumn) {
        r.columnFrom = r.columnNext;
    } else if (starts) {
        r.columnFrom = r.columnNext = 0;
    }
    Sprite &s = m_reading[entry];
    s = {static_cast<uint16_t>(r.control & 0x1000 ? 0 : m_sprites[at] & 0x1FFF), r.x, r.y, r.zoomX, r.zoomY, r.columnFrom, r.rowFrom, r.colour,
         static_cast<uint8_t>((how >> 8) & 3)};
    uint32_t across = r.columnFrom, down = r.rowFrom;
    auto count = [](unsigned, unsigned, bool) {};
    r.columns = static_cast<uint8_t>(Zoomed(across, r.zoomX, count));
    r.rows = static_cast<uint8_t>(Zoomed(down, r.zoomY, count));
    r.columnNext = static_cast<uint16_t>(across);
    r.rowFrom = static_cast<uint16_t>(down);
}

// A frame's sprites into the chip's own buffer: each over those before it
void TaitoF2::DrawSprites(const std::vector<Sprite> &list) {
    m_spriteDots.assign(static_cast<size_t>(kSpriteWide) * kSpriteHigh, 0);
    m_spritesDrawn = true;
    const uint32_t count = static_cast<uint32_t>(sprites.size() / 128);
    for (const Sprite &s : list) {
        if (!s.code || s.x > 480 || s.y > 240 || !count) {
            continue;
        }
        const uint8_t *pixels = &sprites[s.code % count * 128];
        const uint16_t colour = static_cast<uint16_t>(s.colour << 4);
        uint8_t from[16];
        uint32_t across = s.columnFrom, down = s.rowFrom;
        const unsigned wide = Zoomed(across, s.zoomX, [&](unsigned pixel, unsigned drawn, bool passed) {
            if (passed) {
                from[drawn] = static_cast<uint8_t>(s.flip & 1 ? 15 - pixel : pixel);
            }
        });
        // (a row the zoom leaves out is drawn all the same, and the next one over it)
        Zoomed(down, s.zoomY, [&](unsigned pixel, unsigned drawn, bool) {
            const unsigned y = s.y + drawn;
            if (y >= static_cast<unsigned>(kSpriteHigh)) {
                return;
            }
            const uint8_t *row = pixels + (s.flip & 2 ? 15 - pixel : pixel) * 8;
            uint16_t *out = &m_spriteDots[y * kSpriteWide + s.x];
            for (unsigned x = 0; x < wide; x++) {
                const uint8_t dot = (row[from[x] >> 1] >> (from[x] & 1 ? 4 : 0)) & 15;
                if (dot) {
                    out[x] = colour | dot;
                }
            }
        });
    }
}

// --- the layers ---

// One line of the TC0100SCN's three layers, as one: a pixel's colour, with the layer it is of in the top bits (1 the
// text, 2 and 3 the first and second of the others)
template <bool kSplit>
void TaitoF2::Layers(int y, uint16_t *out) const {
    const uint16_t control = m_scroll[6];
    const bool wide = control & 0x10, over = m_scroll[7] & 1;
    const uint32_t across = wide ? 127 : 63;
    const uint32_t v = over ? 255u - static_cast<uint32_t>(y + 8) : static_cast<uint32_t>(y + 8);
    const uint32_t count = static_cast<uint32_t>(tiles.size() / 32);
    uint16_t line[kWidth];
    // (the scene's: each of the three by itself, the text last, kept for the mixing)
    uint16_t *split = nullptr;
    if constexpr (kSplit) {
        tap->dots[0].resize(static_cast<size_t>(kWidth) * 3 * kHeight);
        split = &tap->dots[0][static_cast<size_t>(y) * 3 * kWidth];
        std::fill_n(split, 3 * kWidth, uint16_t{0});
    }
    std::fill(out, out + kWidth, static_cast<uint16_t>(0x2000));
    if (!count) {
        return;
    }
    // (bit 3: the second of them behind the first)
    const int behind = control & 8 ? 1 : 0;
    for (const int layer : {behind, behind ^ 1}) {
        if (control & (1u << layer)) {
            continue;
        }
        const uint32_t map = layer ? 0x4000 : 0;
        const uint32_t rows = wide ? (layer ? 0x8200 : 0x8000) : (layer ? 0x6200 : 0x6000);
        const uint32_t scroll = m_scroll[layer] + m_layers[(rows + (v & 0xFF)) & 0x7FFF];
        const uint16_t shown = static_cast<uint16_t>(layer ? 0x3000 : 0x2000);
        const uint32_t columns = wide ? 0x8400 : 0x7000;
        for (int x = 0; x < kWidth;) {
            const uint32_t h = static_cast<uint32_t>(x + 19) - scroll;
            uint32_t mapY = v - m_scroll[3 + layer];
            if (layer) {
                mapY -= m_layers[(columns + ((h & (across * 8 + 7)) >> 3)) & 0x7FFF];
            }
            const uint32_t at = map + ((((mapY >> 3) & 63) * (across + 1) + ((h >> 3) & across)) << 1);
            const uint16_t attributes = m_layers[at & 0x7FFF], code = m_layers[(at + 1) & 0x7FFF];
            const uint8_t *row = &tiles[code % count * 32 + ((attributes & 0x8000 ? ~mapY : mapY) & 7) * 4];
            const uint16_t colour = static_cast<uint16_t>((attributes & 0xFF) << 4);
            for (uint32_t within = h & 7; within < 8 && x < kWidth; within++, x++) {
                const uint32_t from = attributes & 0x4000 ? 7 - within : within;
                const uint8_t dot = (row[from >> 1] >> (from & 1 ? 0 : 4)) & 15;
                line[x] = dot ? static_cast<uint16_t>(shown | colour | dot) : 0;
            }
        }
        for (int x = 0; x < kWidth; x++) {
            if (line[x]) {
                out[x] = line[x];
            }
        }
        if (kSplit && split) {
            std::copy_n(line, kWidth, split + layer * kWidth);
        }
    }
    if (!(control & 4)) {
        const uint32_t map = wide ? 0x8800 : 0x2000, shapes = wide ? 0x9000 : 0x3000;
        const uint32_t mapY = v - m_scroll[5];
        for (int x = 0; x < kWidth; x++) {
            const uint32_t h = static_cast<uint32_t>(x + 19) - m_scroll[2];
            const uint16_t code = m_layers[(map + ((mapY >> 3) & 63) * (across + 1) + ((h >> 3) & across)) & 0x7FFF];
            const uint16_t row = m_layers[(shapes + (code & 0xFF) * 8 + ((code & 0x8000 ? ~mapY : mapY) & 7)) & 0x7FFF];
            const uint32_t from = 7 - ((code & 0x4000 ? ~h : h) & 7);
            const uint16_t dot = static_cast<uint16_t>((((row >> (from + 8)) & 1) << 1) | ((row >> from) & 1));
            if (dot) {
                out[x] = static_cast<uint16_t>(0x1000 | ((code & 0x3F00) >> 4) | dot);
                if (kSplit && split) {
                    split[2 * kWidth + x] = out[x];
                }
            }
        }
    }
    if (over) {
        std::reverse(out, out + kWidth);
        for (int layer = 0; kSplit && split && layer < 3; layer++) {
            std::reverse(split + layer * kWidth, split + (layer + 1) * kWidth);
        }
    }
}

void TaitoF2::DrawLayers(int y, uint16_t *out) const {
    tap ? Layers<true>(y, out) : Layers<false>(y, out);
}

// --- the TC0360PRI ---

// One line of the picture from the layers' and the sprites': of the two the one its registers put higher, and where they
// are next to each other a blend of their colour numbers, if it is set to
template <bool kSplit>
void TaitoF2::Mix(int y) {
    const uint16_t *layers = &m_layerDots[static_cast<size_t>(y) * kWidth];
    const bool over = m_flip[oneFrameLess ? 0 : 1];
    const uint16_t *spriteRow = &m_spriteDots[static_cast<size_t>(over ? 255 - (y + kSpriteTop) : y + kSpriteTop) * kSpriteWide];
    uint32_t *out = &m_picture[static_cast<size_t>(y) * kWidth];
    const unsigned layerRanks = (m_mix[5] << 8) | m_mix[4], spriteRanks = (m_mix[7] << 8) | m_mix[6];
    const unsigned blend = m_mix[0] >> 6;
    if constexpr (kSplit) {
        tap->BeginLine(kWidth, kHeight, y);
        tap->backdrop = Colour(m_palette[0]);
    }
    auto blended = [&](unsigned how, uint32_t high, uint32_t low) -> uint32_t {
        if (blend == 3) {
            switch (how) {
            case 0: return (low & ~15u) | (high & 15);
            case 1: return (low & ~31u) | (high & 31);
            case 2: return (low & ~63u) | (high & 0x20) | (low & 0x10) | (high & 15);
            default: return (low & ~63u) | (high & 63);
            }
        }
        if (blend == 2) {
            return high & ~(how == 0 ? 0x10u : how == 3 ? 0x40u : 0x20u);
        }
        return high;
    };
    for (int x = 0; x < kWidth; x++) {
        const uint32_t layer = layers[x], sprite = spriteRow[over ? kWidth - 1 - x + kSpriteLeftOver : x + kSpriteLeft];
        const unsigned layerRank = layer & 15 ? (layerRanks >> ((layer >> 12) * 4)) & 15 : 0;
        const unsigned spriteRank = sprite & 15 ? (spriteRanks >> ((sprite >> 10) * 4)) & 15 : 0;
        const uint32_t layerColour = layer & 0xFFF;
        uint32_t colour = 0;
        if (spriteRank > layerRank) {
            colour = spriteRank == layerRank + 1 && layerRank ? blended((m_mix[0] >> 2) & 3, sprite, layerColour) : sprite;
        } else if (layerRank) {
            colour = layerRank == spriteRank + 1 && spriteRank ? blended(m_mix[0] & 3, layerColour, sprite) : layerColour;
        }
        out[x] = Colour(m_palette[colour & 0xFFF]);
        if constexpr (kSplit) {
            // (the scene's numbers, by rank: eight times it, a sprite group's (0-3) below the layers of the same rank,
            // which hide it; then 4 the text, 5 and 6 the other two)
            const size_t at = static_cast<size_t>(y) * kWidth + x;
            int seen = -1;
            auto put = [&](unsigned rank, unsigned which, uint32_t dot, bool isSeen) {
                const int into = static_cast<int>(rank * 8 + which);
                tap->Put(into, at, Colour(m_palette[dot & 0xFFF]));
                seen = isSeen ? into : seen;
            };
            const bool spriteSeen = spriteRank > layerRank;
            if (spriteRank) {
                put(spriteRank, sprite >> 10 & 3, sprite, spriteSeen);
            }
            const uint16_t *split = &tap->dots[0][static_cast<size_t>(y) * 3 * kWidth];
            for (int n = 0; n < 3; n++) {
                const uint16_t dot = split[n * kWidth + x];
                const unsigned rank = dot & 15 ? (layerRanks >> ((dot >> 12) * 4)) & 15 : 0;
                if (rank) {
                    put(rank, 3 + (dot >> 12), dot, !spriteSeen && dot == layer);
                }
            }
            tap->Shown(at, seen);
        }
    }
}

void TaitoF2::MixLine(int y) {
    tap ? Mix<true>(y) : Mix<false>(y);
}

// The picture's lines above `line`: drawn from what the board's memory holds now
void TaitoF2::DrawLinesTo(int line) {
    line = std::min(line, static_cast<int>(kHeight));
    if (noPicture || line <= m_lines) {
        return;
    }
    if (!m_spritesDrawn && !oneFrameLess) {
        DrawSprites(m_shown);
    }
    for (; m_lines < line; m_lines++) {
        DrawLayers(m_lines, &m_layerDots[static_cast<size_t>(m_lines) * kWidth]);
        if (!oneFrameLess) { // (or all of them at the frame's end: RunFrame)
            MixLine(m_lines);
        }
    }
}

void TaitoF2::Redraw() {
    DrawSprites(oneFrameLess ? m_reading : m_shown);
    for (int y = 0; y < kHeight; y++) {
        DrawLayers(y, &m_layerDots[static_cast<size_t>(y) * kWidth]);
        MixLine(y);
    }
}

} // namespace spelunk

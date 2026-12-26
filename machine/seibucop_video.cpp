// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The picture of Seibu's board with the COP (seibucop.h): from the back, the sprites of the lowest order, the back layer, sprites,
// the middle layer, sprites, the front one, sprites, the text. Some colours are half seen through (which ones is wired into
// the board, not in any ROM: the list is MAME's, found by looking at the game). The formats are as MAME's raiden2.cpp,
// raiden2_v.cpp and sei25x_rise1x_spr.cpp have them (THIRD_PARTY_NOTICES.md).
#include "seibucop.h"

#include <algorithm>
#include <array>

namespace spelunk {

namespace {
    constexpr uint8_t kClear = 15;

    // The colours seen through: from, to
    constexpr uint16_t kThrough[][2] = {
        {0x380, 0x380}, {0x3C0, 0x3CE}, {0x3D0, 0x3DE}, {0x3F0, 0x3FE}, {0x4F8, 0x4FE}, {0x5C8, 0x5CE}, {0x5DE, 0x5DE},
        {0x5E8, 0x5EE}, {0x5F8, 0x5FE}, {0x6C8, 0x6CE}, {0x6D8, 0x6DE}, {0x6E8, 0x6EE}, {0x6F8, 0x6FE}, {0x70D, 0x70E},
        {0x71C, 0x71E}, {0x72D, 0x72E}, {0x73D, 0x73E}, {0x74D, 0x74E}, {0x75C, 0x75C}, {0x76C, 0x76E}, {0x77D, 0x77E},
        {0x7C8, 0x7CE}};
    std::array<bool, 0x800> Through() {
        std::array<bool, 0x800> through{};
        for (const auto &range : kThrough) {
            std::fill(through.begin() + range[0], through.begin() + range[1] + 1, true);
        }
        return through;
    }
} // namespace

template <bool kSplit>
void SeibuCop::ComposeLine(int y) {
    static const std::array<bool, 0x800> through = Through();
    uint32_t *out = m_picture.data() + static_cast<size_t>(y) * kWidth;
    const uint16_t off = Crtc(0x1C); // (a bit for each layer, and the sprites: 1 is off)
    std::fill_n(out, kWidth, 0xFF000000u);
    if constexpr (kSplit) {
        tap->BeginLine(kWidth, kHeight, y);
    }
    int as = 0; // (the scene's number for what is being put)
    auto colourOf = [&](unsigned pen) {
        const unsigned c = m_colours[pen * 2] | m_colours[pen * 2 + 1] << 8; // (blue, green, red from the top, five bits each)
        auto wide = [](unsigned v) { return v << 3 | v >> 2; };
        return static_cast<uint32_t>(wide(c & 31) | wide(c >> 5 & 31) << 8 | wide(c >> 10 & 31) << 16);
    };
    auto put = [&](int x, unsigned pen) {
        const uint32_t colour = colourOf(pen);
        if constexpr (kSplit) {
            tap->Put(as, static_cast<size_t>(y) * kWidth + x, colour);
        }
        if (through[pen]) { // (127 parts of the colour to 129 of what is there)
            const uint32_t rb = ((colour & 0xFF00FF) * 0x7F + (out[x] & 0xFF00FF) * 0x81) >> 8 & 0xFF00FF;
            const uint32_t g = ((colour & 0x00FF00) * 0x7F + (out[x] & 0x00FF00) * 0x81) >> 8 & 0x00FF00;
            out[x] = 0xFF000000u | rb | g;
        } else {
            out[x] = 0xFF000000u | colour;
        }
    };

    // The sprites of the line, the first in the list on top: the colour of each dot and its order (bits 14 and 15)
    uint16_t line[kWidth];
    std::fill(std::begin(line), std::end(line), uint16_t{0xFFFF});
    if (!(off & 0x10)) {
        auto word = [&](size_t at) { return static_cast<unsigned>(m_shown[at] | m_shown[at + 1] << 8); };
        for (size_t at = 0; at < m_shown.size(); at += 8) {
            const unsigned look = word(at), code = word(at + 2);
            if (!code) {
                continue;
            }
            const int across = static_cast<int>(look >> 8 & 7) + 1, down = static_cast<int>(look >> 12 & 7) + 1;
            int left = static_cast<int>(word(at + 4) & 511), top = static_cast<int>(word(at + 6) & 511);
            left -= left >= 0x180 ? 0x200 : 0;
            top -= top >= 0x180 ? 0x200 : 0;
            int into = y - top;
            if (into < 0 || into >= down * 16 || left >= kWidth || left + across * 16 <= 0) {
                continue;
            }
            into = look & 0x8000 ? down * 16 - 1 - into : into;
            const uint16_t colour = static_cast<uint16_t>((look >> 6 & 3) << 14 | (look & 63) << 4);
            for (int px = std::max(0, -left); px < across * 16 && left + px < kWidth; px++) {
                const int from = look & 0x0800 ? across * 16 - 1 - px : px;
                // (its tiles go down each column, then to the next)
                const unsigned tile = (code + static_cast<unsigned>(from / 16 * down + into / 16)) & 0xFFFF;
                const uint8_t pen = sprites[(tile * 16 + static_cast<unsigned>(into % 16)) * 16 + static_cast<unsigned>(from % 16)];
                if (pen != kClear && line[left + px] == 0xFFFF) {
                    line[left + px] = colour | pen;
                } else if (kSplit && pen != kClear && colour >> 14 < line[left + px] >> 14) {
                    // (the scene's: what a sprite hides of another whose layer is under it, the first of each order)
                    const size_t dot = static_cast<size_t>(y) * kWidth + left + px;
                    std::vector<uint32_t> &under = tap->layers[(colour >> 14) * 2];
                    if (under.empty() || !under[dot]) {
                        tap->Put((colour >> 14) * 2, dot, colourOf((colour | pen) & 0x3FF));
                    }
                }
            }
        }
    }
    auto order = [&](unsigned which) {
        as = static_cast<int>(which) * 2;
        for (int x = 0; x < kWidth; x++) {
            if (line[x] != 0xFFFF && line[x] >> 14 == which) {
                put(x, line[x] & 0x3FF);
            }
        }
    };
    auto layer = [&](uint32_t map, unsigned bank, unsigned colours, uint32_t scroll) {
        const unsigned ty = (static_cast<unsigned>(y) + Crtc(scroll + 2)) & 511, from = Crtc(scroll);
        for (int x = 0; x < kWidth;) {
            const unsigned tx = (static_cast<unsigned>(x) + from) & 511;
            const uint32_t at = map + ((ty >> 4) * 32 + (tx >> 4)) * 2;
            const unsigned word = m_layers[at] | m_layers[at + 1] << 8;
            const uint8_t *row = tiles.data() + ((bank << 12 | (word & 0xFFF)) * 16 + (ty & 15)) * 16;
            for (unsigned px = tx & 15; px < 16 && x < kWidth; px++, x++) {
                if (row[px] != kClear) {
                    put(x, colours + (word >> 12) * 16 + row[px]);
                }
            }
        }
    };
    order(0);
    as = 1;
    if (!(off & 1)) {
        layer(0x0000, m_bank.back, 0x400, 0x20);
    }
    order(1);
    as = 3;
    if (!(off & 2)) {
        layer(0x1000, m_bank.middle, 0x600, 0x24);
    }
    order(2);
    as = 5;
    if (!(off & 4)) {
        layer(0x0800, m_bank.front, 0x500, 0x28);
    }
    order(3);
    as = 7;
    if (!(off & 8)) {
        const uint32_t row = 0x1800 + static_cast<uint32_t>(y >> 3) * 128;
        for (int column = 0; column < kWidth / 8; column++) {
            const unsigned word = m_layers[row + static_cast<uint32_t>(column) * 2] | m_layers[row + static_cast<uint32_t>(column) * 2 + 1] << 8;
            const uint8_t *tile = text.data() + (word & 0xFFF) * 64 + (y & 7) * 8;
            for (int px = 0; px < 8; px++) {
                if (tile[px] != kClear) {
                    put(column * 8 + px, 0x700 + (word >> 12) * 16 + tile[px]);
                }
            }
        }
    }
}

void SeibuCop::DrawLine(int y) {
    tap ? ComposeLine<true>(y) : ComposeLine<false>(y);
}

void SeibuCop::DrawLinesTo(int line) {
    if (noPicture) {
        m_lines = std::max(m_lines, line);
        return;
    }
    for (; m_lines < line; m_lines++) {
        DrawLine(m_lines);
    }
}

void SeibuCop::Redraw() {
    if (noPicture) {
        return;
    }
    for (int y = 0; y < kHeight; y++) {
        DrawLine(y);
    }
}

} // namespace spelunk

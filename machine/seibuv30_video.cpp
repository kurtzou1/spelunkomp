// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The picture of Seibu's two-V30 board (seibuv30.h): the back layer, the front one, the text, and 512 sprites of 16 x 16,
// each under the front layer or over it. The formats are as MAME's raiden.cpp has them (BSD-3-Clause; Oliver Bergmann,
// Bryan McPhail, Randy Mongenel).
#include "seibuv30.h"

#include <algorithm>

namespace spelunk {

namespace {
    constexpr int kTop = 16; // (the first line shown, of the 256 the layers have)
    constexpr uint8_t kClear = 15;
} // namespace

// A line as the board makes it (y: from the top of the 256, the picture not turned over)
template <bool kSplit>
void SeibuV30::ComposeLine(int y, const uint8_t *list) {
    uint32_t *out = m_picture.data() + static_cast<size_t>(y - kTop) * kWidth;
    const bool over = m_control & 0x40; // (the picture turned over: each line drawn as its opposite, from its other end)
    const int line = over ? 255 - y : y;
    uint16_t dots[kWidth];
    bool front[kWidth] = {};
    std::fill(std::begin(dots), std::end(dots), uint16_t{0xFFFF}); // (nothing: black)

    // (a place is 9 bits: bits 0 to 6 and 7 of one byte its bits 1 to 7 and 0, and the high half of the one before the rest)
    auto place = [&](uint32_t high, uint32_t low) {
        const unsigned v = ram[kPlaces + low * 2];
        return (ram[kPlaces + high * 2] & 0xF0u) << 4 | (v & 0x7F) << 1 | v >> 7;
    };
    // (the scene's: each pixel where it comes out on the screen, turned as the line is, in its colour now)
    if constexpr (kSplit) {
        tap->BeginLine(kWidth, kHeight, y - kTop);
    }
    auto colourOf = [&](uint16_t dot) {
        const uint32_t c = dot == 0xFFFF ? 0 : Word(kColours + dot * 2u); // (blue, green, red from the top, four bits each)
        return 0xFF000000u | (c & 0x00F) * 0x11u | (c & 0x0F0) * 0x110u | (c & 0xF00) * 0x1100u;
    };
    auto split = [&](int into, unsigned x, uint16_t dot) {
        if constexpr (kSplit) {
            tap->Put(into, static_cast<size_t>(y - kTop) * kWidth + (over ? kWidth - 1 - x : x), colourOf(dot));
        }
    };
    auto layer = [&](uint32_t map, const std::vector<uint8_t> &tiles, unsigned colours, unsigned scrollX, unsigned scrollY, bool isFront) {
        const unsigned ty = (static_cast<unsigned>(line) + scrollY) & 511;
        for (unsigned x = 0; x < kWidth;) {
            const unsigned tx = (x + scrollX) & 511;
            const uint16_t word = Word(map + ((tx >> 4) * 32 + (ty >> 4)) * 2); // (its columns one after another)
            const uint8_t *row = tiles.data() + (word & 0xFFFu) * 256 + (ty & 15) * 16;
            const uint16_t colour = static_cast<uint16_t>(colours + (word >> 12) * 16);
            for (unsigned px = tx & 15; px < 16 && x < kWidth; px++, x++) {
                if (row[px] != kClear) {
                    dots[x] = colour + row[px];
                    front[x] = front[x] || isFront;
                    split(isFront ? 2 : 0, x, dots[x]);
                }
            }
        }
    };
    if (!(m_control & 1)) {
        layer(kBack, back, 0, place(0x09, 0x0A), place(0x01, 0x02), false);
    }
    if (!(m_control & 2)) {
        layer(kFront, this->front, 256, place(0x19, 0x1A), place(0x11, 0x12), true);
    }
    if (!(m_control & 8)) {
        // (the first in the list on top: each dot is its first sprite's, whether or not the front layer then hides it)
        bool taken[kWidth] = {}, hides[kWidth] = {}; // (hides: the scene's, a sprite over the front layer)
        for (int n = 0; n < 512; n++) {
            const uint8_t *s = list + n * 8;
            const unsigned order = s[5] >> 6;
            if (!(s[1] & 0x80) || !order) {
                continue;
            }
            const int into = line - s[0];
            if (into < 0 || into > 15) {
                continue;
            }
            const int left = (s[4] | (s[5] & 1) << 8) - ((s[5] & 1) << 9);
            if (left <= -16 || left >= kWidth) {
                continue;
            }
            const unsigned code = s[2] | (s[3] & 15u) << 8;
            const uint8_t *row = sprites.data() + code * 256 + static_cast<unsigned>(s[1] & 0x40 ? 15 - into : into) * 16;
            const uint16_t colour = static_cast<uint16_t>(512 + (s[1] & 15) * 16);
            for (int px = 0; px < 16; px++) {
                const int x = left + px;
                const uint8_t pen = row[s[1] & 0x20 ? 15 - px : px];
                if (x < 0 || x >= kWidth || pen == kClear) {
                    continue;
                }
                if (taken[x]) {
                    // (the scene keeps what a sprite over the front layer hides of one behind it)
                    if (kSplit && hides[x] && order == 1) {
                        split(1, static_cast<unsigned>(x), static_cast<uint16_t>(colour + pen));
                        hides[x] = false;
                    }
                    continue;
                }
                taken[x] = true;
                hides[x] = order > 1;
                split(order > 1 ? 3 : 1, static_cast<unsigned>(x), static_cast<uint16_t>(colour + pen));
                if (order > 1 || !front[x]) {
                    dots[x] = colour + pen;
                }
            }
        }
    }
    if (!(m_control & 4)) {
        const uint32_t row = kText + static_cast<uint32_t>(line >> 3) * 64;
        for (int column = 0; column < 32; column++) {
            const uint16_t word = Word(row + static_cast<uint32_t>(column) * 2);
            const uint8_t *tile = text.data() + ((word & 0xFFu) | ((word >> 6) & 0x300u)) * 64 + (line & 7) * 8;
            const uint16_t colour = static_cast<uint16_t>(768 + ((word >> 8) & 15) * 16);
            for (int px = 0; px < 8; px++) {
                if (tile[px] != kClear) {
                    dots[column * 8 + px] = colour + tile[px];
                    split(4, static_cast<unsigned>(column * 8 + px), dots[column * 8 + px]);
                }
            }
        }
    }
    for (int x = 0; x < kWidth; x++) {
        out[x] = colourOf(dots[over ? kWidth - 1 - x : x]);
    }
}

void SeibuV30::DrawLine(int y, const uint8_t *list) {
    tap ? ComposeLine<true>(y, list) : ComposeLine<false>(y, list);
}

void SeibuV30::DrawLinesTo(int line) {
    line = std::min(line, static_cast<int>(kHeight));
    if (noPicture) {
        m_lines = std::max(m_lines, line);
        return;
    }
    for (; m_lines < line; m_lines++) {
        DrawLine(m_lines + kTop, m_shown.data());
    }
}

void SeibuV30::Redraw() {
    if (noPicture) {
        return;
    }
    for (int y = 0; y < kHeight; y++) {
        DrawLine(y + kTop, oneFrameLess ? ram.data() + kSprites : m_shown.data());
    }
}

} // namespace spelunk

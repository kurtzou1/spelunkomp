// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
//
// A word in large letters (touch_words.h).
#include "touch_words.h"

#include <algorithm>
#include <cmath>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h" // (recomp-common/own_pictures.cmake downloads it)

namespace port {

namespace {

constexpr unsigned char kLetters[] = {
#include "../third_party/anybody_letters.inc"
};
constexpr float kApart = 0.05f; // (between two letters, more than the font's own, of their height: they nearly touch)

struct Font {
    stbtt_fontinfo info{};
    float tall = 0; // (a flat letter's height, in the font's units; 0: not read)

    Font() {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (stbtt_InitFont(&info, kLetters, 0) && stbtt_GetCodepointBox(&info, 'I', &x0, &y0, &x1, &y1)) {
            tall = static_cast<float>(y1);
        }
    }
    // Each letter and where its pen is, from the word's left side; the word's width (the font's units)
    template <typename Each> float Letters(const std::string &word, Each &&each) const {
        float pen = 0, left = 0, right = 0;
        for (size_t i = 0; i < word.size(); i++) {
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0, advance = 0, bearing = 0;
            stbtt_GetCodepointBox(&info, word[i], &x0, &y0, &x1, &y1);
            stbtt_GetCodepointHMetrics(&info, word[i], &advance, &bearing);
            left = i ? left : static_cast<float>(x0);
            right = pen + static_cast<float>(x1);
            each(word[i], pen - left);
            pen += static_cast<float>(advance) + kApart * tall;
        }
        return right - left;
    }
};

const Font &Anybody() {
    static const Font font;
    return font;
}

} // namespace

float TouchWordWidth(const std::string &word) {
    const Font &font = Anybody();
    return font.tall > 0 ? font.Letters(word, [](char, float) {}) / font.tall : 0;
}

TouchWord DrawTouchWord(const std::string &word, float tall) {
    const Font &font = Anybody();
    TouchWord drawn;
    if (font.tall <= 0 || tall < 1) {
        return drawn;
    }
    // (the round letters a little over the flat ones' top, and under their foot)
    const float scale = tall / font.tall;
    const int over = static_cast<int>(std::ceil(tall * 0.05f)) + 1, foot = over + static_cast<int>(std::lround(tall));
    drawn.width = static_cast<int>(std::ceil(TouchWordWidth(word) * tall)) + 2;
    drawn.height = foot + over;
    drawn.cover.assign(static_cast<size_t>(drawn.width) * drawn.height, 0);
    std::vector<uint8_t> letter;
    font.Letters(word, [&](char code, float pen) {
        const float at = 1 + pen * scale, part = at - std::floor(at);
        int left = 0, top = 0, right = 0, bottom = 0;
        stbtt_GetCodepointBitmapBoxSubpixel(&font.info, code, scale, scale, part, 0, &left, &top, &right, &bottom);
        const int width = right - left, height = bottom - top;
        if (width <= 0 || height <= 0) {
            return;
        }
        letter.assign(static_cast<size_t>(width) * height, 0);
        stbtt_MakeCodepointBitmapSubpixel(&font.info, letter.data(), width, height, width, scale, scale, part, 0, code);
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                const int toX = static_cast<int>(std::floor(at)) + left + x, toY = foot + top + y;
                if (toX >= 0 && toY >= 0 && toX < drawn.width && toY < drawn.height) {
                    uint8_t &to = drawn.cover[static_cast<size_t>(toY) * drawn.width + toX];
                    to = std::max(to, letter[static_cast<size_t>(y) * width + x]);
                }
            }
        }
    });
    return drawn;
}

} // namespace port

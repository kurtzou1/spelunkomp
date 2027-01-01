// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
//
// A word in letters as large as the room beside the picture (touch.h's FingersOnly), where the buttons' dots would be a hand
// wide: Anybody's, its capitals alone. Drawn with stb_truetype, as recomp-common/overlay_letters.h's are.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace port {

// How wide `word` is, of its letters' height
float TouchWordWidth(const std::string &word);

// A word drawn: how much of each pixel its letters cover, their height and their width in the picture's middle
struct TouchWord {
    int width = 0, height = 0;
    std::vector<uint8_t> cover;
};
TouchWord DrawTouchWord(const std::string &word, float tall);

} // namespace port

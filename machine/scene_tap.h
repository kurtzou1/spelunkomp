// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// What a board's picture code tells the scene export while it draws (port/scene_split.h): each pixel of each layer,
// whether or not something else then covers it. A board's `tap` is null unless a scene is wanted, so that drawing
// costs no more than the look at it; it is not of the board's state.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace spelunk {

struct SceneTap {
    // (layers are numbered by the board, back to front as far as it can say before the frame is drawn)
    static constexpr int kMost = 160;

    int width = 0, height = 0;
    bool drawn = false; // (a picture has been drawn into it)
    uint32_t backdrop = 0; // (the colour under everything, as the layers' pixels are kept)
    // Each layer's own pixels, in the board's own colour format (or palette entries), alpha set where it has one; a
    // layer nothing was ever put in has none
    std::vector<uint32_t> layers[kMost];
    // Where the order of the layers' numbers does not say which one is seen: the one that is, at each pixel (-1: none)
    std::vector<int16_t> shown;
    // What a board keeps here while it draws: colours as they were then, and pixels not yet mixed
    std::vector<uint16_t> palette, dots[3];

    void Size(int w, int h) {
        if (w != width || h != height) {
            width = w;
            height = h;
            for (std::vector<uint32_t> &layer : layers) {
                layer.clear();
            }
            shown.clear();
        }
    }
    // A whole picture begun
    void Begin(int w, int h) {
        Size(w, h);
        for (std::vector<uint32_t> &layer : layers) {
            std::fill(layer.begin(), layer.end(), 0);
        }
        std::fill(shown.begin(), shown.end(), int16_t{-1});
        drawn = true;
    }
    // One line of a picture begun (the boards that draw line by line)
    void BeginLine(int w, int h, int y) {
        Size(w, h);
        const size_t from = static_cast<size_t>(y) * width;
        for (std::vector<uint32_t> &layer : layers) {
            if (!layer.empty()) {
                std::fill_n(layer.begin() + from, width, 0u);
            }
        }
        if (!shown.empty()) {
            std::fill_n(shown.begin() + from, width, int16_t{-1});
        }
        drawn = true;
    }
    void Put(int layer, size_t at, uint32_t colour) {
        std::vector<uint32_t> &pixels = layers[layer];
        if (pixels.empty()) {
            pixels.assign(static_cast<size_t>(width) * height, 0);
        }
        pixels[at] = colour | 0xFF000000u;
    }
    void Shown(size_t at, int layer) {
        if (shown.empty()) {
            shown.assign(static_cast<size_t>(width) * height, -1);
        }
        shown[at] = static_cast<int16_t>(layer);
    }
};

} // namespace spelunk

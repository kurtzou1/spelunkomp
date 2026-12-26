// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// A scene's layers from what a board's picture code told its tap as it drew (machine/scene_tap.h), for the boards
// that are taken apart that way. Each layer keeps its own pixels, also where one in front covers it; where a layer is
// the one seen it has the picture's pixel, blends and shadows and all; and what no layer drew, where it is not the
// backdrop's colour, is a layer at the very back. So the layers over the backdrop make the picture again.
#pragma once

#include "../machine/scene_tap.h"
#include "scene.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace port {

// What a layer of a board's is, by its number in the tap
struct SplitLayer {
    std::string name;
    const char *kind = "scroll"; // ("scroll": a layer of tiles; "objects": sprites)
    int tile = 0;
    std::string extra;
};

// The tap a board's Hw holds. Nothing of the scene export runs until a scene is asked for: the board's `tap` is null,
// and its drawing is the code without it (machine/*_video.cpp). A clip attaches it while it records, so that each
// frame drawn is taken apart; a still (no clip) is made then and there, and the board left exactly as it was
struct SceneCapture {
    spelunk::SceneTap tap;

    // A clip begun or ended
    void Want(spelunk::SceneTap *&board, bool on) {
        board = on ? &tap : nullptr;
        if (!on) {
            tap = {};
        }
    }
    // The tap with a frame in it, and that frame's picture in `picture`: the last drawn while a clip records; otherwise
    // drawn now. With `kRedraw` (a board that draws its whole picture as the frame ends, from memory that nothing
    // changes after), drawn again from the board's memory; without, one frame run unseen and unheard from here and the
    // board put back (its picture drawn line by line, or before the game goes on to the next)
    template <bool kRedraw, class Board> const spelunk::SceneTap &Take(Board &board, uint32_t *picture) {
        spelunk::SceneTap *const was = board.tap;
        if (was == &tap && tap.drawn) {
            board.Picture(picture);
            return tap;
        }
        const std::vector<uint32_t> shown = board.PictureKept();
        board.tap = &tap;
        if constexpr (kRedraw) {
            board.Redraw();
            board.Picture(picture);
        } else {
            typename Board::Aside aside;
            board.SetAside(aside);
            const size_t sound = board.SoundOut().size();
            const auto read = board.onInputRead; // (the controls stay as the game last read them)
            board.onInputRead = nullptr;
            board.RunFrame();
            board.Picture(picture);
            board.onInputRead = read;
            board.SoundOut().resize(sound);
            board.Trade(aside, false);
        }
        board.PictureKept() = shown;
        board.tap = was;
        return tap;
    }
};

// (the boards whose pictures are red in the high byte: made red in the low)
inline uint32_t SwapRedBlue(uint32_t c) {
    return (c & 0x00FF00u) | ((c & 0xFFu) << 16) | ((c >> 16) & 0xFFu);
}

// Fills `scene`'s backdrop and layers; its size and picture are filled already. `describe(number)` says what a layer
// is (asked back to front, of those that have something); `colour` makes a tap's pixel the scene's
template <class Describe, class Colour>
void SplitScene(Scene &scene, const spelunk::SceneTap &tap, Describe &&describe, Colour &&colour) {
    const size_t size = static_cast<size_t>(scene.width) * scene.height;
    scene.backdrop = colour(tap.backdrop & 0xFFFFFFu) & 0xFFFFFFu;
    scene.entries.clear();
    scene.entryMap.clear();
    scene.layers.clear();
    std::vector<int> used;
    for (int n = 0; n < spelunk::SceneTap::kMost; n++) {
        const std::vector<uint32_t> &layer = tap.layers[n];
        if (layer.size() == size && std::any_of(layer.begin(), layer.end(), [](uint32_t p) { return p != 0; })) {
            used.push_back(n);
        }
    }
    const bool told = tap.shown.size() == size;
    if (told) {
        // (the order the pixels seen ask for: at the back the layer least often seen over the others left)
        const size_t count = used.size();
        std::vector<int> place(spelunk::SceneTap::kMost, -1);
        for (size_t n = 0; n < count; n++) {
            place[used[n]] = static_cast<int>(n);
        }
        std::vector<int> over(count * count, 0); // (pixels where the first is seen and the second has one too)
        for (size_t at = 0; at < size; at++) {
            const int seen = tap.shown[at] < 0 ? -1 : place[tap.shown[at]];
            for (size_t n = 0; seen >= 0 && n < count; n++) {
                over[seen * count + n] += static_cast<int>(n) != seen && tap.layers[used[n]][at];
            }
        }
        std::vector<int> order;
        std::vector<bool> taken(count, false);
        for (size_t step = 0; step < count; step++) {
            size_t best = count;
            long bestCost = 0;
            for (size_t a = 0; a < count; a++) {
                if (taken[a]) {
                    continue;
                }
                long cost = 0;
                for (size_t b = 0; b < count; b++) {
                    cost += taken[b] ? 0 : std::max(0, over[a * count + b] - over[b * count + a]);
                }
                if (best == count || cost < bestCost) {
                    best = a;
                    bestCost = cost;
                }
            }
            taken[best] = true;
            order.push_back(used[best]);
        }
        used.swap(order);
    }

    std::vector<SceneLayer> layers(used.size());
    for (size_t n = 0; n < used.size(); n++) {
        layers[n].Clear(size);
        const std::vector<uint32_t> &from = tap.layers[used[n]];
        for (size_t at = 0; at < size; at++) {
            if (from[at]) {
                layers[n].pixels[at] = colour(from[at] & 0xFFFFFFu) | 0xFF000000u;
            }
        }
    }
    SceneLayer under;
    under.name = "backdrop";
    under.kind = "scroll";
    under.Clear(size);
    for (size_t at = 0; at < size; at++) {
        // (the one seen: the one the board says, or else the frontmost; nothing may be left in front of it)
        size_t top = used.size();
        if (!told) {
            while (top > 0 && !layers[top - 1].pixels[at]) {
                top--;
            }
        } else {
            while (top > 0 && used[top - 1] != tap.shown[at]) {
                layers[--top].pixels[at] = 0;
            }
        }
        if (top > 0) {
            layers[top - 1].pixels[at] = scene.picture[at];
        } else if ((scene.picture[at] & 0xFFFFFFu) != scene.backdrop) {
            under.Set(at, scene.picture[at] & 0xFFFFFFu);
        }
    }
    if (!under.empty) {
        scene.layers.push_back(std::move(under));
    }
    std::vector<std::string> names;
    for (size_t n = 0; n < used.size(); n++) {
        SceneLayer &layer = layers[n];
        layer.empty = std::none_of(layer.pixels.begin(), layer.pixels.end(), [](uint32_t p) { return p != 0; });
        if (layer.empty) {
            continue;
        }
        SplitLayer what = describe(used[n]);
        std::string name = what.name;
        for (int again = 2; std::find(names.begin(), names.end(), name) != names.end(); again++) {
            name = what.name + "-" + std::to_string(again);
        }
        names.push_back(name);
        layer.name = std::move(name);
        layer.kind = what.kind;
        layer.tile = what.tile;
        layer.extra = std::move(what.extra);
        scene.layers.push_back(std::move(layer));
    }
}

} // namespace port

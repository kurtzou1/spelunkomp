// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
//
// The game window's place and size in windowed mode, as settings.ini's [window] keeps them (x, y, width, height):
// read back at the next start where it still fits the screens, and saved when the game quits from a window. Pure
// C++ (no SDL, no recomp-common): tests/window_geometry_test.cpp checks it with no window.
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace port {

// A screen's usable area (its desktop's work area, the same points as SDL's window places and sizes)
struct ScreenArea {
    int x = 0, y = 0, width = 0, height = 0;
};

// Where the window was and how large it was. `placed` false: only the size is kept (the place was off every screen)
struct WindowGeometry {
    int x = 0, y = 0, width = 0, height = 0;
    bool placed = false;
};

// (how much of the window must be on a screen for its place to be kept: enough to grab its title bar)
inline constexpr int kWindowGrab = 48;
// (the least width or height a kept window may have: anything smaller is taken for a bad file and ignored)
inline constexpr int kWindowLeast = 64;

namespace window_geometry_detail {

// A whole number, strictly: an optional sign and digits, nothing else, in an int's range
inline bool ParseInt(const std::string &text, int &out) {
    size_t at = 0;
    bool negative = false;
    if (at < text.size() && (text[at] == '-' || text[at] == '+')) {
        negative = text[at] == '-';
        at++;
    }
    if (at == text.size()) {
        return false;
    }
    long long value = 0;
    for (; at < text.size(); at++) {
        if (text[at] < '0' || text[at] > '9') {
            return false;
        }
        value = value * 10 + (text[at] - '0');
        if (value > 2147483648LL) { // (past an int's range; 2147483648 is the size of INT_MIN, allowed when negative)
            return false;
        }
    }
    if (negative) {
        value = -value;
    }
    if (value < -2147483648LL || value > 2147483647LL) {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

} // namespace window_geometry_detail

// The four values of [window], strictly: x and y may be negative (a screen left of or above the main one, or its
// coordinates); width and height must be at least kWindowLeast; an empty, non-numeric or out-of-range value fails.
inline bool WindowGeometryFromText(const std::string &x, const std::string &y, const std::string &width,
                                   const std::string &height, WindowGeometry &out) {
    WindowGeometry found;
    if (!window_geometry_detail::ParseInt(x, found.x) || !window_geometry_detail::ParseInt(y, found.y) ||
        !window_geometry_detail::ParseInt(width, found.width) ||
        !window_geometry_detail::ParseInt(height, found.height)) {
        return false;
    }
    if (found.width < kWindowLeast || found.height < kWindowLeast) {
        return false;
    }
    found.placed = true;
    out = found;
    return true;
}

// Fits saved geometry to the screens' usable areas, the main screen first (screens[0]) and the rest in any order.
// The place is kept only where at least min(kWindowGrab, width) across and min(kWindowGrab, height) down of the
// window are on a screen and the window's top edge is within that screen's usable height (so its title bar can be
// grabbed); of several such screens the one with the largest overlap wins. With no such screen the size goes to
// the main screen and only the size is kept (placed false, x and y 0). The size is clamped to the chosen screen's
// usable width and height; a size smaller than kWindowLeast is ignored altogether.
inline bool FitWindowGeometry(const WindowGeometry &saved, const std::vector<ScreenArea> &screens,
                              WindowGeometry &out) {
    if (screens.empty() || saved.width < kWindowLeast || saved.height < kWindowLeast) {
        return false;
    }
    const ScreenArea &primary = screens[0];
    if (primary.width < kWindowLeast || primary.height < kWindowLeast) {
        return false;
    }
    size_t chosen = 0;
    bool placed = false;
    long long best = 0;
    for (size_t i = 0; i < screens.size(); i++) {
        const ScreenArea &screen = screens[i];
        if (screen.width <= 0 || screen.height <= 0) {
            continue;
        }
        const long long left = std::max<long long>(saved.x, screen.x);
        const long long top = std::max<long long>(saved.y, screen.y);
        const long long right = std::min<long long>(static_cast<long long>(saved.x) + saved.width,
                                                    static_cast<long long>(screen.x) + screen.width);
        const long long bottom = std::min<long long>(static_cast<long long>(saved.y) + saved.height,
                                                     static_cast<long long>(screen.y) + screen.height);
        const long long across = std::max<long long>(0, right - left);
        const long long down = std::max<long long>(0, bottom - top);
        if (across < std::min(kWindowGrab, saved.width) || down < std::min(kWindowGrab, saved.height)) {
            continue;
        }
        if (static_cast<long long>(saved.y) < screen.y ||
            static_cast<long long>(saved.y) >= static_cast<long long>(screen.y) + screen.height) {
            continue; // (the title bar would be above or below what this screen lets the window touch)
        }
        const long long area = across * down;
        if (!placed || area > best) {
            chosen = i;
            best = area;
            placed = true;
        }
    }
    const ScreenArea &screen = screens[chosen];
    WindowGeometry fit;
    fit.width = std::min(saved.width, screen.width);
    fit.height = std::min(saved.height, screen.height);
    if (fit.width < kWindowLeast || fit.height < kWindowLeast) {
        return false;
    }
    fit.placed = placed;
    if (placed) {
        fit.x = saved.x;
        fit.y = saved.y;
    }
    out = fit;
    return true;
}


// The window's shape, as the width:height it opens with in its simplest whole numbers, e.g. "3:4" or "16:9". (the
// picture's shape from Screen and Aspect; 16:9 when the panels beside it widen the window over an update)
inline bool ParseWindowShape(const std::string &text, int &width, int &height) {
    const size_t colon = text.find(':');
    if (colon == std::string::npos || text.find(':', colon + 1) != std::string::npos) {
        return false;
    }
    int w = 0, h = 0;
    if (!window_geometry_detail::ParseInt(text.substr(0, colon), w) ||
        !window_geometry_detail::ParseInt(text.substr(colon + 1), h) || w <= 0 || h <= 0) {
        return false;
    }
    width = w;
    height = h;
    return true;
}

inline std::string WindowShapeText(int width, int height) {
    if (width <= 0 || height <= 0) {
        return "";
    }
    int a = width, b = height;
    while (b != 0) {
        const int next = a % b;
        a = b;
        b = next;
    }
    return std::to_string(width / a) + ":" + std::to_string(height / a);
}

// The width of a window of this shape at the given height in points (rounded down, as the startup's 16:9 width is),
// or false if the shape is not a valid "W:H" or the width would be under kWindowLeast.
inline bool WindowWidthForShape(const std::string &shape, int height, int &width) {
    int sw = 0, sh = 0;
    if (!ParseWindowShape(shape, sw, sh) || height < kWindowLeast) {
        return false;
    }
    const long long w = static_cast<long long>(sw) * height / sh;
    if (w < kWindowLeast || w > 2147483647LL) {
        return false;
    }
    width = static_cast<int>(w);
    return true;
}

} // namespace port

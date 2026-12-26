// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
//
// Window geometry (port/window_geometry.h): the [window] values read strictly, and a saved place and size fitted to
// the screens' usable areas (a place kept only where its title bar can be grabbed, the largest overlap winning, the
// size clamped, and the main screen as the fallback). No game data. Built only when asked for (ninja
// window-geometry-test).
#include "../port/window_geometry.h"

#include <climits>
#include <cstdio>
#include <vector>

namespace {

using port::FitWindowGeometry;
using port::kWindowGrab;
using port::kWindowLeast;
using port::ScreenArea;
using port::WindowGeometry;
using port::WindowGeometryFromText;

int failed = 0, checks = 0;

void Expect(bool ok, const char *what) {
    checks++;
    if (!ok) {
        fprintf(stderr, "FAILED: %s\n", what);
        failed++;
    }
}

bool Parses(const char *x, const char *y, const char *width, const char *height, WindowGeometry &g) {
    return WindowGeometryFromText(x, y, width, height, g);
}

} // namespace

int main() {
    WindowGeometry g;

    // Reading [window]: four whole numbers, width and height at least kWindowLeast
    Expect(Parses("120", "240", "800", "600", g), "a plain rectangle parses");
    Expect(g.x == 120 && g.y == 240 && g.width == 800 && g.height == 600 && g.placed,
           "the rectangle is read as written (and its place kept)");
    Expect(Parses("-1920", "-100", "1280", "720", g) && g.x == -1920 && g.y == -100,
           "negative x and y (a screen left of or above the main one) parse");
    Expect(Parses("-2147483648", "2147483647", "800", "600", g) && g.x == INT_MIN && g.y == INT_MAX,
           "an int's ends parse");
    Expect(!Parses("", "0", "800", "600", g), "an empty x fails");
    Expect(!Parses("0", "", "800", "600", g), "an empty y fails");
    Expect(!Parses("0", "0", "", "600", g), "an empty width fails");
    Expect(!Parses("0", "0", "800", "", g), "an empty height fails");
    Expect(!Parses("12x", "0", "800", "600", g), "a trailing letter fails");
    Expect(!Parses(" 12", "0", "800", "600", g), "a leading space fails");
    Expect(!Parses("-", "0", "800", "600", g), "a sign alone fails");
    Expect(!Parses("2147483648", "0", "800", "600", g), "past an int's range fails");
    Expect(!Parses("-2147483649", "0", "800", "600", g), "below an int's range fails");
    Expect(!Parses("99999999999999999999999999", "0", "800", "600", g), "a huge number fails");
    Expect(!Parses("0", "0", "63", "600", g), "a width under kWindowLeast fails");
    Expect(!Parses("0", "0", "800", "63", g), "a height under kWindowLeast fails");
    Expect(Parses("0", "0", "64", "64", g) && g.width == 64 && g.height == 64, "a kWindowLeast square parses");
    Expect(!Parses("0", "0", "-800", "600", g), "a negative width fails");
    Expect(!Parses("0", "0", "800", "-600", g), "a negative height fails");

    // One screen: its usable area (a 1080p desktop with a task bar at the bottom)
    const std::vector<ScreenArea> one = {{0, 0, 1920, 1040}};
    WindowGeometry fit;

    WindowGeometry saved{100, 100, 800, 600, true};
    Expect(FitWindowGeometry(saved, one, fit) && fit.placed && fit.x == 100 && fit.y == 100 && fit.width == 800 &&
               fit.height == 600,
           "a rectangle on the screen is kept as it was");

    saved = {1500, 600, 800, 600, true}; // past the right and bottom edges, with enough still on the screen
    Expect(FitWindowGeometry(saved, one, fit) && fit.placed && fit.x == 1500 && fit.y == 600 && fit.width == 800 &&
               fit.height == 600,
           "a rectangle past the edge but with its whole top-left on the screen is kept");

    saved = {1920 - kWindowGrab, 600, 800, 600, true}; // exactly kWindowGrab across on the screen
    Expect(FitWindowGeometry(saved, one, fit) && fit.placed && fit.x == 1920 - kWindowGrab,
           "exactly kWindowGrab across counts as on the screen");
    saved = {1920 - kWindowGrab + 1, 600, 800, 600, true}; // one point less across
    Expect(FitWindowGeometry(saved, one, fit) && !fit.placed && fit.width == 800 && fit.height == 600,
           "one point less than kWindowGrab across loses the place, keeping the size");

    saved = {100, 1040 - kWindowGrab, 800, 600, true}; // top edge in the screen, exactly kWindowGrab down
    Expect(FitWindowGeometry(saved, one, fit) && fit.placed && fit.y == 1040 - kWindowGrab,
           "exactly kWindowGrab down counts as on the screen");
    saved = {100, 1040 - kWindowGrab + 1, 800, 600, true}; // one point less down
    Expect(FitWindowGeometry(saved, one, fit) && !fit.placed, "one point less than kWindowGrab down loses the place");
    saved = {100, 1040, 800, 600, true}; // top edge below the usable height: no title bar to grab
    Expect(FitWindowGeometry(saved, one, fit) && !fit.placed, "a top edge below the usable height loses the place");
    saved = {100, -100, 800, 600, true}; // top edge above the screen
    Expect(FitWindowGeometry(saved, one, fit) && !fit.placed, "a top edge above the screen loses the place");

    saved = {-800 + kWindowGrab, 100, 800, 600, true}; // right edge kWindowGrab onto the screen
    Expect(FitWindowGeometry(saved, one, fit) && fit.placed && fit.x == -800 + kWindowGrab,
           "a right edge kWindowGrab onto the screen counts");
    saved = {-800 + kWindowGrab - 1, 100, 800, 600, true}; // one point less onto the screen
    Expect(FitWindowGeometry(saved, one, fit) && !fit.placed,
           "a right edge less than kWindowGrab onto the screen loses the place");

    saved = {100, 100, 3000, 2000, true}; // larger than the screen
    Expect(FitWindowGeometry(saved, one, fit) && fit.placed && fit.x == 100 && fit.y == 100 && fit.width == 1920 &&
               fit.height == 1040,
           "a rectangle larger than the screen is clamped to its usable size, its place kept");

    saved = {-5000, -5000, 800, 600, true}; // off every screen
    Expect(FitWindowGeometry(saved, one, fit) && !fit.placed && fit.x == 0 && fit.y == 0 && fit.width == 800 &&
               fit.height == 600,
           "a rectangle off every screen keeps only its size, on the main screen");
    saved = {-5000, -5000, 3000, 2000, true};
    Expect(FitWindowGeometry(saved, one, fit) && !fit.placed && fit.width == 1920 && fit.height == 1040,
           "an off-screen rectangle larger than the main screen is clamped too");

    saved = {0, 0, kWindowLeast - 1, 600, true};
    Expect(!FitWindowGeometry(saved, one, fit), "a saved width under kWindowLeast is ignored");
    saved = {0, 0, 800, kWindowLeast - 1, true};
    Expect(!FitWindowGeometry(saved, one, fit), "a saved height under kWindowLeast is ignored");
    saved = {0, 0, 800, 600, true};
    const std::vector<ScreenArea> tiny = {{0, 0, kWindowLeast - 1, 100}};
    Expect(!FitWindowGeometry(saved, tiny, fit), "a main screen smaller than kWindowLeast leaves nothing to keep");
    Expect(!FitWindowGeometry(saved, {}, fit), "no screens leaves nothing to keep");

    // Two screens side by side: the main one 0..1920 and a second 1920..3840
    const std::vector<ScreenArea> two = {{0, 0, 1920, 1040}, {1920, 0, 1920, 1040}};
    saved = {2500, 100, 800, 600, true};
    Expect(FitWindowGeometry(saved, two, fit) && fit.placed && fit.x == 2500 && fit.y == 100 && fit.width == 800,
           "a rectangle on the second screen is kept there");

    saved = {1500, 100, 800, 600, true}; // 420 across on the main, 380 on the second: the main wins
    Expect(FitWindowGeometry(saved, two, fit) && fit.placed && fit.x == 1500 && fit.width == 800,
           "a rectangle across the seam keeps its place, the largest overlap winning");

    saved = {1500, 100, 1800, 600, true}; // 420 across on the main, 1380 on the second: the second wins, no clamp
    Expect(FitWindowGeometry(saved, two, fit) && fit.placed && fit.x == 1500 && fit.width == 1800,
           "a rectangle mostly on the second screen is kept and clamped to that screen's size");

    saved = {1500, 100, 2000, 600, true}; // mostly on the second screen (1920 wide): clamped to its width
    Expect(FitWindowGeometry(saved, two, fit) && fit.placed && fit.width == 1920,
           "a rectangle wider than the second screen is clamped to the second screen");

    saved = {100, 100, 2000, 600, true}; // mostly on the main screen (1920 wide): clamped to its width
    Expect(FitWindowGeometry(saved, two, fit) && fit.placed && fit.width == 1920,
           "a rectangle wider than the main screen is clamped to the main screen");

    // A second screen left of the main one, and one above it (negative coordinates)
    const std::vector<ScreenArea> around = {{0, 0, 1920, 1040}, {-1920, 0, 1920, 1040}, {0, -1080, 1920, 1040}};
    saved = {-1000, 100, 800, 600, true};
    Expect(FitWindowGeometry(saved, around, fit) && fit.placed && fit.x == -1000 && fit.y == 100,
           "a screen left of the main one keeps its rectangle");
    saved = {100, -500, 800, 600, true};
    Expect(FitWindowGeometry(saved, around, fit) && fit.placed && fit.x == 100 && fit.y == -500,
           "a screen above the main one keeps its rectangle");

    // The window's shape: a reduced width:height, and the width it asks for at a saved height
    Expect(port::WindowShapeText(720, 960) == "3:4", "720x960 is 3:4");
    Expect(port::WindowShapeText(1280, 720) == "16:9", "1280x720 is 16:9");
    Expect(port::WindowShapeText(1706, 960) == "853:480", "an odd size is reduced by its greatest common divisor");
    Expect(port::WindowShapeText(0, 960).empty() && port::WindowShapeText(720, 0).empty(),
           "a zero side has no shape");
    Expect(port::WindowWidthForShape("16:9", 960, g.width) && g.width == 1706,
           "16:9 at 960 points is 1706 across (rounded down, as the startup's widening is)");
    Expect(port::WindowWidthForShape("3:4", 960, g.width) && g.width == 720, "3:4 at 960 points is 720 across");
    Expect(port::WindowWidthForShape("4:3", 720, g.width) && g.width == 960, "4:3 at 720 points is 960 across");
    Expect(!port::WindowWidthForShape("", 960, g.width), "an empty shape fails");
    Expect(!port::WindowWidthForShape("16", 960, g.width), "a shape without a colon fails");
    Expect(!port::WindowWidthForShape("16:", 960, g.width), "an empty shape height fails");
    Expect(!port::WindowWidthForShape(":9", 960, g.width), "an empty shape width fails");
    Expect(!port::WindowWidthForShape("16:0", 960, g.width), "a zero shape side fails");
    Expect(!port::WindowWidthForShape("-16:9", 960, g.width), "a negative shape side fails");
    Expect(!port::WindowWidthForShape("16:9:1", 960, g.width), "a second colon fails");
    Expect(!port::WindowWidthForShape("a:b", 960, g.width), "letters fail");
    Expect(!port::WindowWidthForShape("16:9", kWindowLeast - 1, g.width), "a height under kWindowLeast fails");
    Expect(!port::WindowWidthForShape("1:9", kWindowLeast, g.width), "a width under kWindowLeast fails");

    printf("window geometry: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}

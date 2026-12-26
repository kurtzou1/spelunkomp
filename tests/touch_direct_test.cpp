// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Touch movement 1:1 (port/touch.h's Direct): the ship where the finger says after each frame, leaning the way it
// goes; the edge of its play, a ship lost, the menu, off.
// c++ -std=c++20 tests/touch_direct_test.cpp port/touch.cpp $(pkg-config --cflags --libs sdl3) -o /tmp/touch-direct-test
#include "../port/touch.h"
#include "../port/bindings.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    using namespace port;
    constexpr uint32_t kUp = 1, kDown = 2, kLeft = 4, kRight = 8;
    TouchControls pad("Shot|Bomb");
    float shipX = 100, shipY = 100, edge = 1e9f;
    bool can = true, busy = false;
    int puts = 0;
    TouchControls::Ship ship;
    ship.where = [&](float &x, float &y) {
        x = shipX;
        y = shipY;
        return true;
    };
    ship.fromWindow = [](float dx, float dy, float &x, float &y) {
        x = dx; // (a window pixel a board pixel)
        y = dy;
    };
    ship.moveTo = [&](float &x, float &y, bool put) {
        if (!can) {
            return false;
        }
        x = std::min(x, edge); // (within the game's edges)
        if (put) {
            shipX = x;
            shipY = y;
            puts++;
        }
        return true;
    };
    ship.busy = [&] { return busy; };
    pad.SetShip(ship);
    pad.Follow(true);
    pad.Direct(true);
    pad.Layout(1000, 500, {300, 0, 400, 500});
    // A frame of the game: the controls read, then the ship's step their way (less across), held at its edge
    auto frame = [&]() {
        const uint32_t bits = pad.Read(false);
        if (can) {
            const float step = (bits & (kUp | kDown)) && (bits & (kLeft | kRight)) ? 1.875f : 2.625f;
            shipX = std::min(shipX + (bits & kRight ? step : bits & kLeft ? -step : 0), edge);
            shipY += bits & kDown ? step : bits & kUp ? -step : 0;
        }
        return bits;
    };
    auto finger = [&](SDL_EventType type, float x, float y) { pad.Scripted(type, x, y); };
    const auto near = [](float a, float b, float within = 0.01f) { return std::fabs(a - b) < within; };

    // Held still: nothing put, no stick
    finger(SDL_EVENT_FINGER_DOWN, 500, 250);
    assert(frame() == 0 && puts == 0);
    // A long way in one frame: there at once (within the game's step, not known yet), leaning the way it went
    finger(SDL_EVENT_FINGER_MOTION, 560, 210);
    assert(frame() == (kRight | kUp));
    assert(near(shipX, 160, 0.3f) && near(shipY, 60, 0.3f));
    // Held there: put exactly, not leaning
    assert(frame() == 0 && near(shipX, 160) && near(shipY, 60));
    // Moving on steadily: the game's step learnt, exactly there from the third frame
    for (int i = 1; i <= 6; i++) {
        finger(SDL_EVENT_FINGER_MOTION, 560 + 5.0f * i, 210);
        assert(frame() == kRight);
        assert(near(shipX, 160 + 5.0f * i, i >= 3 ? 0.01f : 0.7f));
    }
    // Against the edge of its play (the game holds it at 200): the finger's further way forgotten, and back at once; the
    // stick still pushed that way meanwhile, and the ship held there as the view, going on, takes it back
    edge = 200;
    finger(SDL_EVENT_FINGER_MOTION, 620, 210);
    frame();
    assert(near(shipX, 200));
    for (int i = 0; i < 20; i++) {
        assert(frame() == kRight && near(shipX, 200));
        shipX -= i % 3;
    }
    frame();
    finger(SDL_EVENT_FINGER_MOTION, 610, 210);
    assert(frame() == kLeft && near(shipX, 190));
    edge = 1e9f;
    // A ship lost: not put, no stick; once it can be put, tied again where it came back, not sent back where it was
    can = false;
    finger(SDL_EVENT_FINGER_MOTION, 640, 210);
    assert(frame() == 0 && near(shipX, 190));
    shipX = 120;
    shipY = 200;
    can = true;
    assert(frame() == 0 && near(shipX, 120) && near(shipY, 200));
    finger(SDL_EVENT_FINGER_MOTION, 650, 215);
    assert(frame() == (kRight | kDown));
    assert(near(shipX, 130, 0.3f) && near(shipY, 205, 0.3f));
    // The game slowed down, its frame taking two or three of the screen's: nothing put, and the stick as it was, until it is
    // done; and no way of the finger's lost, whatever its speed
    for (int speed = 1; speed <= 40; speed++) {
        const float from = shipX, each = 0.17f * static_cast<float>(speed);
        for (int i = 1; i <= 90; i++) {
            finger(SDL_EVENT_FINGER_MOTION, 650 + each * static_cast<float>(i), 215);
            const uint32_t stick = frame();
            busy = true;
            const int put = puts;
            for (int more = 0; more < i % 3; more++) {
                finger(SDL_EVENT_FINGER_MOTION, 650 + each * (static_cast<float>(i) + 0.3f * static_cast<float>(more)), 215);
                assert(pad.Read(false) == stick && puts == put);
            }
            busy = false;
        }
        finger(SDL_EVENT_FINGER_MOTION, 650 + each * 90, 215);
        frame();
        frame();
        assert(near(shipX - from, each * 90, 0.6f));
        finger(SDL_EVENT_FINGER_MOTION, 650, 215);
        frame();
        frame();
        frame();
    }
    // In the menu: a stick, nothing put
    const int before = puts;
    finger(SDL_EVENT_FINGER_MOTION, 700, 215);
    assert(pad.Read(true) == kRight && puts == before);
    finger(SDL_EVENT_FINGER_UP, 700, 215);
    // Off: the stick toward the finger again, at the game's speed
    pad.Direct(false);
    finger(SDL_EVENT_FINGER_DOWN, 500, 250);
    frame();
    finger(SDL_EVENT_FINGER_MOTION, 560, 250);
    assert(frame() == kRight && puts == before);
    finger(SDL_EVENT_FINGER_UP, 560, 250);
    frame();

    // A second finger put down away from the buttons (a thumb that missed one) is stray: the first steers on, the ship
    // still where it says, and the second moving does nothing; slid onto a button, it presses that one
    pad.Direct(true);
    finger(SDL_EVENT_FINGER_DOWN, 500, 250);
    frame();
    frame();
    const float tiedX = shipX, tiedY = shipY;
    pad.Scripted(SDL_EVENT_FINGER_DOWN, 900, 100, 2);
    finger(SDL_EVENT_FINGER_MOTION, 520, 250);
    frame();
    frame();
    assert(near(shipX, tiedX + 20, 0.3f) && near(shipY, tiedY));
    pad.Scripted(SDL_EVENT_FINGER_MOTION, 800, 300, 2);
    frame();
    assert(near(shipX, tiedX + 20, 0.3f) && near(shipY, tiedY));
    finger(SDL_EVENT_FINGER_MOTION, 520, 260);
    frame();
    frame();
    frame(); // (held there: put exactly)
    assert(near(shipX, tiedX + 20) && near(shipY, tiedY + 10));
    pad.Scripted(SDL_EVENT_FINGER_UP, 800, 300, 2);
    finger(SDL_EVENT_FINGER_UP, 520, 260);
    frame();

    // Slowdown: the game's frame takes two or three of the screen's, and only then does the ship move, and only then is
    // where it is seen; the ship is put by its own place, which the game copies to the one seen when its frame runs
    // (Futari's and Dai-Fukkatsu's way). The finger is not lost: the ship goes where it says, at the game's own pace
    {
        TouchControls slow("Shot|Bomb");
        float placeX = 100, placeY = 100, seenX = 100, seenY = 100;
        int frames = 0, takes = 1;
        TouchControls::Ship s = ship;
        s.busy = [&] { return frames % takes != 0; };
        s.where = [&](float &x, float &y) {
            x = seenX;
            y = seenY;
            return true;
        };
        s.moveTo = [&](float &x, float &y, bool put) {
            if (put) {
                placeX += x - seenX;
                placeY += y - seenY;
            }
            return true;
        };
        slow.SetShip(s);
        slow.Follow(true);
        slow.Direct(true);
        slow.Layout(1000, 500, {300, 0, 400, 500});
        auto slowFrame = [&](int every) {
            const uint32_t bits = slow.Read(false);
            if (++frames % every == 0) {
                const float step = (bits & (kUp | kDown)) && (bits & (kLeft | kRight)) ? 1.875f : 2.625f;
                placeX += bits & kRight ? step : bits & kLeft ? -step : 0;
                placeY += bits & kDown ? step : bits & kUp ? -step : 0;
                seenX = placeX;
                seenY = placeY;
            }
        };
        for (int every : {2, 3}) {
            const float fromX = seenX, fromY = seenY;
            frames = 0;
            takes = every;
            slow.Scripted(SDL_EVENT_FINGER_DOWN, 500, 250);
            slowFrame(every);
            for (int i = 1; i <= 60; i++) {
                slow.Scripted(SDL_EVENT_FINGER_MOTION, 500 + 1.5f * i, 250 + 0.5f * i);
                slowFrame(every);
                // (never more than the game's frame behind the finger, and its step)
                if (i > 6 && frames % every == 0) {
                    assert(std::fabs(seenX - (fromX + 1.5f * i)) <= 1.5f * static_cast<float>(every) + 2.7f);
                }
            }
            for (int i = 0; i < 12; i++) {
                slowFrame(every);
            }
            assert(near(seenX, fromX + 90, 0.01f) && near(seenY, fromY + 30, 0.01f));
            slow.Scripted(SDL_EVENT_FINGER_UP, 590, 280);
            slowFrame(every);
        }
    }
}

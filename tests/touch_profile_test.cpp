// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// c++ -std=c++20 tests/touch_profile_test.cpp port/touch.cpp port/touch_words.cpp -Ibuild/_deps/stb-src $(pkg-config --cflags --libs sdl3) -o /tmp/touch-test
#include "../port/touch.h"
#include "../port/bindings.h"
#include <cassert>
#include <cmath>
#include <memory>

int main() {
    using namespace port;
    constexpr unsigned shot = 1u << kFirstButton, bomb = shot << 1, full = shot << 2;
    for (bool native : {true, false}) {
        const unsigned rapid = native ? full : kRapidBit;
        TouchControls pad(native ? "Shot|Bomb|Full auto" : "Shot|Bomb");
        bool playing = false;
        pad.SetShip({[&](float &x, float &y) { x = y = 100; return true; },
                     [](float dx, float dy, float &x, float &y) { x = dx; y = dy; }, [&] { return playing; }});
        pad.AutoShot(true);
        pad.Follow(true);
        pad.Layout(1000, 500, {300, 0, 400, 500});
        // (FOCUS over BOMB at the left, near the edge; no Full auto button)
        float column = 72;
        const float focusY = 296, bombY = 418;
        auto tap = [&](float at, float y) {
            pad.Scripted(SDL_EVENT_FINGER_DOWN, at, y);
            pad.Scripted(SDL_EVENT_FINGER_UP, at, y);
        };
        // (the controls of the last of some frames: in play from a few frames on, out of it after a few more)
        auto settle = [&](bool menu, int frames) {
            unsigned bits = 0;
            for (int i = 0; i < frames; ++i) {
                bits = pad.Read(menu);
            }
            return bits;
        };
        tap(column, focusY);
        for (int i = 0; i < 4; ++i) assert(pad.Read(false) == shot);
        assert(pad.Read(false) == 0);
        playing = true;
        assert(settle(false, 4) == rapid);
        tap(column, focusY);
        assert(pad.Read(false) == shot);
        tap(column, bombY);
        for (int i = 0; i < 4; ++i) assert(pad.Read(false) == (shot | bomb));
        tap(column, focusY);
        assert(pad.Read(false) == rapid);
        // (where Full auto's button was, at the right: the finger steers)
        tap(744, 333);
        assert(pad.Read(false) == rapid);
        pad.Scripted(SDL_EVENT_FINGER_DOWN, 500, 250);
        assert(pad.Read(false) == rapid);
        // (nothing drawn goes with it: the controls' picture is not made again as it moves)
        std::vector<uint32_t> pixels;
        int across = 0, down = 0;
        assert(pad.TakePicture(pixels, across, down) && !pixels.empty());
        pad.Scripted(SDL_EVENT_FINGER_MOTION, 530, 250);
        assert(pad.Read(false) == (rapid | 8) && !pad.TakePicture(pixels, across, down));
        pad.Scripted(SDL_EVENT_FINGER_UP, 530, 250);
        // The menu: no firing, at once (its choose is the shot)
        assert(pad.Read(true) == 0);
        tap(column, focusY);
        for (int i = 0; i < 4; ++i) assert(pad.Read(true) == shot);
        assert(settle(false, 4) == rapid);
        // A ship missing for a frame or two (a stage's tally): still in play, FOCUS and RAPID not flickering
        playing = false;
        assert(pad.Read(false) == rapid);
        assert(pad.Read(false) == rapid);
        playing = true;
        assert(pad.Read(false) == rapid);
        playing = false;
        assert(settle(false, 12) == 0);
        playing = true;
        assert(settle(false, 4) == rapid);
        // FOCUS kept while there is no ship
        tap(column, focusY);
        assert(pad.Read(false) == shot);
        playing = false;
        settle(false, 12);
        playing = true;
        assert(settle(false, 4) == shot);
        tap(column, focusY);
        assert(pad.Read(false) == rapid);
        SDL_Event key{};
        key.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        pad.Event(key);
        assert(pad.Read(false) == 0);
        tap(500, 250);
        assert(settle(false, 4) == rapid);
        // The buttons at the right (the left hand steering)
        pad.ButtonsRight(true);
        pad.Layout(1000, 500, {300, 0, 400, 500});
        column = 1000 - 72;
        tap(column, focusY);
        assert(pad.Read(false) == shot);
        tap(column, bombY);
        for (int i = 0; i < 4; ++i) assert(pad.Read(false) == (shot | bomb));
        tap(150, focusY); // (the left: steering now)
        assert(pad.Read(false) == shot);
        pad.AutoShot(false);
        pad.Layout(1000, 500, {300, 0, 400, 500});
        assert(pad.Read(false) == 0);
    }
    // A game of one button (Nostradamus): the shot's, and no BOMB under it
    {
        TouchControls pad("Shot");
        pad.SetShip({[](float &x, float &y) { x = y = 100; return true; },
                     [](float dx, float dy, float &x, float &y) { x = dx; y = dy; }, [] { return true; }});
        pad.AutoShot(true);
        pad.Follow(true);
        pad.Layout(1000, 500, {300, 0, 400, 500});
        // (a finger on the picture, then one where BOMB would be: nothing but the shot)
        for (const auto &[x, y] : {std::pair{500.0f, 250.0f}, std::pair{72.0f, 418.0f}}) {
            pad.Scripted(SDL_EVENT_FINGER_DOWN, x, y);
            pad.Scripted(SDL_EVENT_FINGER_UP, x, y);
            for (int i = 0; i < 4; ++i) assert((pad.Read(false) & ~kRapidBit) == 0);
            assert(pad.Read(false) == kRapidBit);
        }
    }
    // A boss's end and a stage's tally: the ship there and the shot held, but its shots not out for a second (the game
    // does not let it fire): the top button the shot, held while touched, to hurry the tally on; FOCUS again once they
    // are out, from the shot
    {
        TouchControls pad("Shot|Bomb|Full auto");
        bool out = true;
        TouchControls::Ship ship{[](float &x, float &y) { x = y = 100; return true; },
                                 [](float dx, float dy, float &x, float &y) { x = dx; y = dy; }, [] { return true; }};
        ship.firing = [&] { return out; };
        pad.SetShip(ship);
        pad.AutoShot(true);
        pad.Follow(true);
        pad.Layout(1000, 500, {300, 0, 400, 500});
        const float column = 72, focusY = 296;
        pad.Scripted(SDL_EVENT_FINGER_DOWN, 500, 250); // (the controls shown once touched)
        pad.Scripted(SDL_EVENT_FINGER_UP, 500, 250);
        for (int i = 0; i < 4; ++i) pad.Read(false);
        assert(pad.Read(false) == full);
        pad.Scripted(SDL_EVENT_FINGER_DOWN, column, focusY);
        pad.Scripted(SDL_EVENT_FINGER_UP, column, focusY);
        assert(pad.Read(false) == shot); // (FOCUS: the laser)
        out = false;
        for (int i = 0; i < 59; ++i) assert(pad.Read(false) == shot);
        assert(pad.Read(false) == full); // (a second without shots: the shot's button, FOCUS let go)
        pad.Scripted(SDL_EVENT_FINGER_DOWN, column, focusY);
        for (int i = 0; i < 6; ++i) assert(pad.Read(false) == shot);
        pad.Scripted(SDL_EVENT_FINGER_UP, column, focusY);
        assert(pad.Read(false) == full);
        out = true;
        assert(pad.Read(false) == full);
        pad.Scripted(SDL_EVENT_FINGER_DOWN, column, focusY);
        pad.Scripted(SDL_EVENT_FINGER_UP, column, focusY);
        assert(pad.Read(false) == shot); // (FOCUS again)
        // A bomb's own time is not such a screen (Dai-Ou-Jou's laser bomb, from FOCUS: more than two seconds without
        // the ship's shots): FOCUS kept through it
        pad.Scripted(SDL_EVENT_FINGER_DOWN, column, 418);
        pad.Scripted(SDL_EVENT_FINGER_UP, column, 418);
        for (int i = 0; i < 4; ++i) assert(pad.Read(false) == (shot | bomb));
        out = false;
        for (int i = 0; i < 230; ++i) assert(pad.Read(false) == shot);
        out = true;
        for (int i = 0; i < 300; ++i) assert(pad.Read(false) == shot);
        assert(pad.TopLabel() == "RAPID");
    }
    // A button the game has Auto shot do without (touch_auto_shot_hides: Futari's Rapid, the profile firing) is not
    // shown with it, as Full auto is not
    {
        // (whether a touch anywhere presses the fourth button, or the third)
        const auto shown = [](const char *buttons, const char *hides, int button) {
            TouchControls pad(buttons, hides);
            pad.SetShip({[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                         [] { return false; }});
            pad.AutoShot(true);
            pad.Follow(true);
            pad.Layout(1000, 500, {300, 0, 400, 500});
            bool pressed = false;
            for (float x = 0; x <= 1000; x += 25) {
                for (float y = 0; y <= 500; y += 25) {
                    pad.Scripted(SDL_EVENT_FINGER_DOWN, x, y);
                    pressed |= (pad.Read(false) & (1u << (kFirstButton + button))) != 0;
                    pad.Scripted(SDL_EVENT_FINGER_UP, x, y);
                    pad.Read(false);
                }
            }
            return pressed;
        };
        assert(!shown("Shot|Bomb|Full auto|Rapid", " rapid ", 3));
        assert(!shown("Shot|Bomb|Rapid shot", "Rapid shot", 2));
        assert(!shown("Shot|Bomb|Full auto|Hyper", "Hyper", 3));
        assert(shown("Shot|Bomb|Full auto|Hyper", "", 3)); // (Dai-Fukkatsu's own Hyper button, its only way to one)
    }
    // One more button of the game's (Dai-Fukkatsu's Hyper): in the column, under FOCUS, where BOMB was, and BOMB under
    // it; the column raised where the window is too short (sideways here: the lowest at 500 less 1.4 of its radius, half
    // as much again as the others' 45)
    {
        TouchControls pad("Shot|Bomb|Full auto|Hyper");
        pad.SetShip({[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                     [] { return false; }});
        pad.AutoShot(true);
        pad.Follow(true);
        pad.Layout(1000, 500, {300, 0, 400, 500});
        const float column = 72, apart = 45 * 2.7f, big = 45 * 1.5f, bombAt = 500 - big * 1.4f, hyperAt = bombAt - (big - 45) - apart;
        const auto press = [&](float y) {
            pad.Scripted(SDL_EVENT_FINGER_DOWN, column, y);
            const unsigned bits = pad.Read(false);
            pad.Scripted(SDL_EVENT_FINGER_UP, column, y);
            for (int i = 0; i < 4; ++i) pad.Read(false);
            return bits;
        };
        assert(press(hyperAt - apart) == shot);
        assert(press(hyperAt) == 1u << (kFirstButton + 3));
        assert(press(bombAt) == bomb);
        assert(press(bombAt + big * 1.2f) == bomb); // (BOMB the larger)
    }
    // BOMB the game's bomb wherever it is (Muchi Muchi Pork!'s third: its second, the lard attack, between FOCUS and
    // BOMB as Hyper is), or the button game.cfg's touch_auto_shot_bomb names (ESP Ra.De.'s Guard barrier, its Laser not
    // shown: the column FOCUS and the big one alone)
    {
        const float column = 72, apart = 45 * 2.7f, big = 45 * 1.5f, bombAt = 500 - big * 1.4f, oneAt = bombAt - (big - 45) - apart;
        const auto make = [](const char *buttons, const char *hides, const char *bomb) {
            auto pad = std::make_unique<TouchControls>(buttons, hides, "", "", bomb);
            pad->SetShip({[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                          [] { return false; }});
            pad->AutoShot(true);
            pad->Follow(true);
            pad->Layout(1000, 500, {300, 0, 400, 500});
            return pad;
        };
        const auto press = [&](TouchControls &pad, float x, float y) {
            pad.Scripted(SDL_EVENT_FINGER_DOWN, x, y);
            const unsigned bits = pad.Read(false);
            pad.Scripted(SDL_EVENT_FINGER_UP, x, y);
            for (int i = 0; i < 4; ++i) pad.Read(false);
            return bits;
        };
        const auto pork = make("Shot|Lard attack|Bomb|Full auto", "", "");
        assert(press(*pork, column, oneAt - apart) == shot);
        assert(press(*pork, column, oneAt) == 1u << (kFirstButton + 1));
        assert(press(*pork, column, bombAt) == 1u << (kFirstButton + 2));
        const auto rade = make("Shot|Laser|Guard barrier", "Laser", "Guard barrier");
        assert(press(*rade, column, oneAt) == shot);
        assert(press(*rade, column, bombAt) == 1u << (kFirstButton + 2));
        for (float x = 0; x <= 1000; x += 25) {
            for (float y = 0; y <= 500; y += 25) {
                assert(!(press(*rade, x, y) & (1u << (kFirstButton + 1))));
            }
        }
        // (Full auto hidden, DoDonPachi's, off on a new board: the shot by turns instead, and no button for it)
        {
            TouchControls pad("Shot|Bomb|Full auto", "Full auto");
            pad.SetShip({[](float &x, float &y) { x = y = 100; return true; },
                         [](float dx, float dy, float &x, float &y) { x = dx; y = dy; }, [] { return true; }});
            pad.AutoShot(true);
            pad.Follow(true);
            pad.Layout(1000, 500, {300, 0, 400, 500});
            pad.Scripted(SDL_EVENT_FINGER_DOWN, 500, 250);
            pad.Scripted(SDL_EVENT_FINGER_UP, 500, 250);
            for (int i = 0; i < 5; ++i) pad.Read(false);
            assert(pad.Read(false) == kRapidBit);
        }
        // (a name for it that is none of the game's: the second, as before)
        assert(press(*make("Shot|Bomb", "", "Guard barrier"), column, bombAt) == bomb);
    }
    // Auto shot's top button where the game's shot held is no laser (touch_auto_shot_top): the column as ever, FOCUS's
    // place another button in play
    {
        // (a pad in play, sideways, its controls shown; what the column's top and big buttons press, held a frame)
        const float column = 72, topY = 296;
        const auto make = [](const char *buttons, const char *top, const char *both, const char *bomb = "") {
            auto pad = std::make_unique<TouchControls>(buttons, "", top, both, bomb);
            pad->SetShip({[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                          [] { return true; }});
            pad->AutoShot(true);
            pad->Follow(true);
            pad->Layout(1000, 500, {300, 0, 400, 500});
            pad->Scripted(SDL_EVENT_FINGER_DOWN, 500, 250);
            pad->Scripted(SDL_EVENT_FINGER_UP, 500, 250);
            for (int i = 0; i < 5; ++i) pad->Read(false);
            return pad;
        };
        const auto tap = [](TouchControls &pad, float x, float y) {
            pad.Scripted(SDL_EVENT_FINGER_DOWN, x, y);
            pad.Scripted(SDL_EVENT_FINGER_UP, x, y);
        };
        constexpr unsigned third = shot << 2;
        // (with one more of the game's in the column, as Dai-Fukkatsu's HYPER: the column raised, the big one lowest)
        const float apart = 45 * 2.7f, big = 45 * 1.5f, bigAt = 500 - big * 1.4f, moreAt = bigAt - (big - 45) - apart, raised = moreAt - apart;
        // One of the game's buttons (Gunbird 2's Charge): pressed as it is, the shot fired by turns all the while, and not
        // shown again beside the column
        {
            auto pad = make("Shot|Bomb|Charge", "Charge", "");
            assert(pad->TopLabel() == "CHARGE");
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, topY);
            for (int i = 0; i < 4; ++i) assert(pad->Read(false) == (kRapidBit | third));
            assert(pad->Read(false) == kRapidBit);
            assert(pad->TopLabel() == "CHARGE");
        }
        // The shot held alone for a while from a tap (Dragon Blaze's magic, the Strikers' charge), and as long as the
        // finger stays; then fired by turns again
        {
            auto pad = make("Shot|Bomb|Dragon", "Hold Magic 40", "");
            assert(pad->TopLabel() == "MAGIC");
            tap(*pad, column, raised);
            for (int i = 0; i < 40; ++i) assert(pad->Read(false) == shot);
            assert(pad->Read(false) == kRapidBit);
            pad->Scripted(SDL_EVENT_FINGER_DOWN, column, raised);
            for (int i = 0; i < 100; ++i) assert(pad->Read(false) == shot);
            pad->Scripted(SDL_EVENT_FINGER_UP, column, raised);
            assert(pad->Read(false) == kRapidBit);
            assert(pad->TopLabel() == "MAGIC");
        }
        // The second button fired by turns in place of the shot (Sol Divide's sword), the top button saying which it
        // goes to; the big button the first two together, let go a moment first
        {
            auto pad = make("Shot|Sword|Choose magic", "Switch Sword", "Magic");
            assert(pad->TopLabel() == "SWORD");
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, raised);
            assert(pad->TopLabel() == "SHOT");
            assert(pad->Read(false) == kRapid2Bit);
            // (CHOOSE under it, MAGIC the big one under that)
            tap(*pad, column, moreAt);
            for (int i = 0; i < 4; ++i) assert(pad->Read(false) == (kRapid2Bit | third));
            assert(pad->Read(false) == kRapid2Bit);
            tap(*pad, column, bigAt);
            for (int i = 0; i < 2; ++i) assert(pad->Read(false) == 0);
            for (int i = 0; i < 8; ++i) assert(pad->Read(false) == (shot | bomb));
            assert(pad->Read(false) == kRapid2Bit);
            tap(*pad, column, raised);
            assert(pad->Read(false) == kRapidBit);
            assert(pad->TopLabel() == "SWORD");
        }
        // No button there in play, where the shot held does nothing (Hotdog Storm's, "None"): a finger there presses
        // nothing, the shot fired by turns all the while; BOMB as ever; the shot there again out of play
        {
            bool playing = true;
            auto pad = make("Shot|Bomb", "None", "");
            pad->SetShip({[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                          [&playing] { return playing; }});
            assert(pad->TopLabel().empty());
            assert(!pad->OnButton(column, topY));
            pad->Scripted(SDL_EVENT_FINGER_DOWN, column, topY);
            for (int i = 0; i < 8; ++i) assert(pad->Read(false) == kRapidBit);
            pad->Scripted(SDL_EVENT_FINGER_UP, column, topY);
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, topY + apart + big - 45);
            assert(pad->Read(false) == (kRapidBit | bomb));
            playing = false;
            for (int i = 0; i < 12; ++i) pad->Read(false);
            assert(pad->TopLabel() == "SHOT");
            assert(pad->OnButton(column, topY));
            pad->Scripted(SDL_EVENT_FINGER_DOWN, column, topY);
            assert(pad->Read(false) == shot);
        }
        // FOCUS holding the game's own laser button in place of the shot (ESP Ra.De.'s, "Focus Laser"), which is not
        // shown again
        {
            auto pad = make("Shot|Laser|Guard barrier", "Focus Laser", "", "Guard barrier");
            assert(pad->TopLabel() == "FOCUS");
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, topY);
            for (int i = 0; i < 8; ++i) assert(pad->Read(false) == shot << 1);
            assert(pad->TopLabel() == "RAPID");
            tap(*pad, column, topY);
            assert(pad->Read(false) == kRapidBit);
            for (float x = 0; x <= 1000; x += 25) {
                for (float y = 0; y <= 500; y += 25) {
                    if (std::hypot(x - column, y - topY) > 100) { // (away from FOCUS)
                        pad->Scripted(SDL_EVENT_FINGER_DOWN, x, y);
                        assert(!(pad->Read(false) & (shot << 1)));
                        pad->Scripted(SDL_EVENT_FINGER_UP, x, y);
                    }
                }
            }
        }
        // A shot each way (Deathsmiles' left and right, "Turn"): held from the start (UNLOCK, "Lock"), the right one
        // first; TURN, the big one up from BOMB and in, the other way's from then on, held or fired by turns; POWER
        // between, the two together a while from a tap ("Power 40"); BOMB the third
        {
            bool play = true;
            auto pad = std::make_unique<TouchControls>("Shot left|Shot right|Bomb", "", "Lock", "Power 40", "", "Turn");
            pad->SetShip({[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                          [&play] { return play; }});
            pad->AutoShot(true);
            pad->Follow(true);
            pad->Layout(1000, 500, {300, 0, 400, 500});
            pad->Scripted(SDL_EVENT_FINGER_DOWN, 500, 250);
            pad->Scripted(SDL_EVENT_FINGER_UP, 500, 250);
            for (int i = 0; i < 5; ++i) pad->Read(false);
            const float turnX = 94.5f + big * 1.6f, turnY = bigAt - big * 1.6f;
            assert(pad->TopLabel() == "UNLOCK");
            assert(pad->Read(false) == shot << 1);
            tap(*pad, turnX, turnY);
            assert(pad->Read(false) == shot);
            tap(*pad, column, raised);
            assert(pad->TopLabel() == "LOCK");
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, turnX, turnY);
            assert(pad->Read(false) == kRapid2Bit);
            tap(*pad, column, moreAt);
            for (int i = 0; i < 2; ++i) assert(pad->Read(false) == 0);
            for (int i = 0; i < 40; ++i) assert(pad->Read(false) == (shot | shot << 1));
            assert(pad->Read(false) == kRapid2Bit);
            tap(*pad, column, bigAt);
            assert((pad->Read(false) & ~(kRapidBit | kRapid2Bit)) == third);
            // (left as it was over a hit; the next stage begun to the right again, and TURN nothing between the two)
            for (int i = 0; i < 8; ++i) pad->Read(false);
            tap(*pad, turnX, turnY);
            assert(pad->Read(false) == kRapidBit);
            play = false;
            for (int i = 0; i < 60; ++i) pad->Read(false);
            play = true;
            for (int i = 0; i < 8; ++i) pad->Read(false);
            assert(pad->Read(false) == kRapidBit);
            play = false;
            for (int i = 0; i < 200; ++i) pad->Read(false);
            tap(*pad, turnX, turnY);
            play = true;
            for (int i = 0; i < 8; ++i) pad->Read(false);
            assert(pad->Read(false) == kRapid2Bit);
        }
        const auto with = [&](const char *buttons, const char *hides, const char *top, const char *both, const char *bomb, const char *fires) {
            auto pad = std::make_unique<TouchControls>(buttons, hides, top, both, bomb, "", fires);
            pad->SetShip({[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                          [] { return true; }});
            pad->AutoShot(true);
            pad->Follow(true);
            pad->Layout(1000, 500, {300, 0, 400, 500});
            pad->Scripted(SDL_EVENT_FINGER_DOWN, 500, 250);
            pad->Scripted(SDL_EVENT_FINGER_UP, 500, 250);
            for (int i = 0; i < 5; ++i) pad->Read(false);
            return pad;
        };
        // BOMB's place a button letting the shot go ("Rest Rose 20": Pink Sweets' Rose Cracker charges while nothing is
        // fired), for a while from a tap and as long as it is held; the top one pressed alone, the shot let go under it
        // ("Alone Formation"); the first two together between ("Speed"); the two the game does not use not shown
        {
            auto pad = with("Shot|Formation|Button 3|Button 4", "Button 3|Button 4", "Alone Formation", "Speed", "Rest Rose 20", "");
            assert(pad->TopLabel() == "FORM");
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, bigAt);
            for (int i = 0; i < 20; ++i) assert(pad->Read(false) == 0);
            assert(pad->Read(false) == kRapidBit);
            pad->Scripted(SDL_EVENT_FINGER_DOWN, column, bigAt);
            for (int i = 0; i < 90; ++i) assert(pad->Read(false) == 0);
            pad->Scripted(SDL_EVENT_FINGER_UP, column, bigAt);
            assert(pad->Read(false) == kRapidBit);
            // (the shot let go for four frames first: pressed sooner after it, the two would be the speed)
            tap(*pad, column, raised);
            for (int i = 0; i < 4; ++i) assert(pad->Read(false) == 0);
            for (int i = 0; i < 4; ++i) assert(pad->Read(false) == shot << 1);
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, moreAt);
            for (int i = 0; i < 2; ++i) assert(pad->Read(false) == 0);
            for (int i = 0; i < 8; ++i) assert(pad->Read(false) == (shot | shot << 1));
            assert(pad->Read(false) == kRapidBit);
            for (float x = 0; x <= 1000; x += 25) {
                for (float y = 0; y <= 500; y += 25) {
                    pad->Scripted(SDL_EVENT_FINGER_DOWN, x, y);
                    assert(!(pad->Read(false) & (shot << 2 | shot << 3)));
                    pad->Scripted(SDL_EVENT_FINGER_UP, x, y);
                    for (int i = 0; i < 20; ++i) pad->Read(false);
                }
            }
        }
        // The same at the top ("Rest Aura 20": Batrider's), and BOMB as ever meanwhile
        {
            auto pad = with("Shot|Bomb|Special", "", "Rest Aura 20", "", "", "");
            assert(pad->TopLabel() == "AURA");
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, raised);
            for (int i = 0; i < 10; ++i) assert(pad->Read(false) == 0);
            tap(*pad, column, bigAt);
            for (int i = 0; i < 4; ++i) assert(pad->Read(false) == shot << 1);
            for (int i = 0; i < 6; ++i) assert(pad->Read(false) == 0);
            assert(pad->Read(false) == kRapidBit);
        }
        // The shot held, not by turns, and no top button ("Held", "None": V-Five), the second button the big one by its
        // name; and with one that lets it go ("Alone")
        {
            auto pad = with("Shot|Power up", "", "None", "", "Power up", "Held");
            for (int i = 0; i < 9; ++i) assert(pad->Read(false) == shot);
            tap(*pad, 94.5f, 417.5f);
            assert(pad->Read(false) == (shot | shot << 1));
            pad = with("Shot|Lard attack|Bomb", "", "Alone Lard attack", "", "", "Held");
            assert(pad->TopLabel() == "LARD");
            assert(pad->Read(false) == shot);
            pad->Scripted(SDL_EVENT_FINGER_DOWN, column, topY);
            for (int i = 0; i < 4; ++i) assert(pad->Read(false) == 0);
            for (int i = 0; i < 90; ++i) assert(pad->Read(false) == shot << 1);
            pad->Scripted(SDL_EVENT_FINGER_UP, column, topY);
            assert(pad->Read(false) == shot);
        }
        // Another button held, the game's own rapid shot, not shown (Raiden DX's)
        {
            auto pad = with("Shot|Bomb|Rapid shot", "Rapid shot", "None", "", "", "Held Rapid shot");
            for (int i = 0; i < 90; ++i) assert(pad->Read(false) == third);
            tap(*pad, column, bigAt);
            assert(pad->Read(false) == (third | shot << 1));
        }
        // Another button the shot, by turns as Rapid shot comes, and FOCUS holding the first as well (Suicide Club's)
        {
            auto pad = with("Slow|Button B|Shot|Button 4", "Button B|Button 4", "Focus Slow", "", "Rest Rose 20", "Shot");
            assert(pad->TopLabel() == "FOCUS");
            const auto turns = [&](unsigned held) {
                int on = 0;
                for (int i = 0; i < 70; ++i) {
                    const unsigned bits = pad->Read(false);
                    assert((bits & ~third) == held);
                    on += (bits & third) != 0;
                }
                assert(on == 40);
            };
            turns(0);
            tap(*pad, column, topY);
            turns(shot);
            tap(*pad, column, topY);
            turns(0);
            tap(*pad, column, bigAt - 1);
        }
        // LOCK, the shot held once pressed (Ibara's "Unlock"), not from the start
        {
            auto pad = with("Shot|Bomb|Formation", "", "Unlock", "", "", "");
            assert(pad->TopLabel() == "LOCK");
            assert(pad->Read(false) == kRapidBit);
            tap(*pad, column, raised);
            assert(pad->TopLabel() == "UNLOCK");
            assert(pad->Read(false) == shot);
            tap(*pad, column, raised);
            assert(pad->Read(false) == kRapidBit);
        }
        // Not a game's button, or not its second: FOCUS as ever
        assert(make("Shot|Bomb", "Charge", "")->TopLabel() == "FOCUS");
        assert(make("Shot|Bomb|Charge", "Switch Charge", "")->TopLabel() == "FOCUS");
    }
    // A button named another way for now (Game::touchLabel: Dai-Fukkatsu's Power style, its bomb button BOOST): drawn
    // anew, and as before at its own name again; pressing what it pressed
    {
        TouchControls pad("Shot|Bomb|Full auto|Hyper");
        pad.Layout(1000, 500, {300, 0, 400, 500});
        pad.Scripted(SDL_EVENT_FINGER_DOWN, 500, 250); // (shown, a finger held: not idle)
        std::vector<uint32_t> own, renamed, again;
        int w = 0, h = 0;
        assert(pad.TakePicture(own, w, h) && !own.empty());
        pad.Relabel(1, "BOOST");
        assert(pad.TakePicture(renamed, w, h) && renamed != own);
        pad.Relabel(1, "BOOST");
        assert(!pad.TakePicture(renamed, w, h));
        pad.Relabel(1, nullptr);
        assert(pad.TakePicture(again, w, h) && again == own);
    }
    // What the game says of the top button (Ship::holding, Ship::charged)
    {
        bool form = false, charged = false;
        const auto with = [&](const char *buttons, const char *top, const char *fires) {
            auto pad = std::make_unique<TouchControls>(buttons, "", top, "", "", "", fires);
            TouchControls::Ship ship{[](float &x, float &y) { x = y = 100; return true; }, [](float dx, float dy, float &x, float &y) { x = dx; y = dy; },
                                     [] { return true; }};
            ship.holding = [&] { return form; };
            ship.charged = [&] { return charged; };
            pad->SetShip(ship);
            pad->AutoShot(true);
            pad->Follow(true);
            pad->Layout(1000, 500, {300, 0, 400, 500});
            pad->Scripted(SDL_EVENT_FINGER_DOWN, 500, 250);
            pad->Scripted(SDL_EVENT_FINGER_UP, 500, 250);
            for (int i = 0; i < 8; ++i) pad->Read(false);
            return pad;
        };
        const auto top = [](TouchControls &pad) {
            pad.Scripted(SDL_EVENT_FINGER_DOWN, 72, 296);
            pad.Scripted(SDL_EVENT_FINGER_UP, 72, 296);
        };
        // Another button held in the shot's place until the shot is chosen again (Muchi Muchi Pork!'s LARD, a form), or
        // until what it brings, once there, is over: the shot from then on
        auto pad = with("Shot|Lard attack|Bomb", "Switch Lard attack", "Held");
        assert(pad->TopLabel() == "LARD" && pad->Read(false) == shot);
        top(*pad);
        for (int i = 0; i < 30; ++i) assert(pad->Read(false) == shot << 1); // (not there yet: held on)
        assert(pad->TopLabel() == "SHOT");
        top(*pad);
        assert(pad->Read(false) == shot && pad->TopLabel() == "LARD");
        top(*pad);
        pad->Read(false);
        form = true;
        for (int i = 0; i < 300; ++i) assert(pad->Read(false) == shot << 1);
        form = false;
        pad->Read(false);
        assert(pad->Read(false) == shot && pad->TopLabel() == "LARD");
        // One of three weapons held, the top button going from each to the next (Daioh), the others not on show
        pad = with("Ion shot|Laser|Missile|Bomb", "Switch Laser|Missile", "Held");
        for (const auto &[bits, next] : {std::pair(shot, "LASER"), std::pair(shot << 1, "MISSILE"), std::pair(shot << 2, "ION")}) {
            assert(pad->TopLabel() == next);
            for (int i = 0; i < 30; ++i) assert(pad->Read(false) == bits);
            top(*pad);
        }
        assert(pad->Read(false) == shot && pad->TopLabel() == "LASER");
        pad->Relabel(1, "SHOT"); // (as the game has it now: Game::touchLabel)
        assert(pad->TopLabel() == "SHOT");
        // The shot held from a tap until the game has it charged, not for all the frames given
        pad = with("Shot|Bomb", "Hold Charge 100", "");
        top(*pad);
        for (int i = 0; i < 40; ++i) assert(pad->Read(false) == shot);
        charged = true;
        assert(pad->Read(false) == kRapidBit);
        charged = false;
        for (int i = 0; i < 20; ++i) assert(pad->Read(false) == kRapidBit);
    }
    // Fingers only: nothing on show in play and nothing fired without a finger; the first steers and fires; a second on the
    // picture is BOMB, away from it FOCUS, until the next tap, or while it is held
    {
        TouchControls pad("Shot|Bomb|Full auto");
        bool playing = false, out = true;
        TouchControls::Ship ship{[](float &x, float &y) { x = y = 100; return true; },
                                 [](float dx, float dy, float &x, float &y) { x = dx; y = dy; }, [&] { return playing; }};
        ship.firing = [&] { return out; };
        pad.SetShip(ship);
        pad.AutoShot(true);
        pad.FingersOnly(true);
        pad.Follow(true);
        pad.Layout(540, 1200, {0, 100, 540, 720});
        const auto down = [&](float x, float y, SDL_FingerID f) { pad.Scripted(SDL_EVENT_FINGER_DOWN, x, y, f); };
        const auto up = [&](float x, float y, SDL_FingerID f) { pad.Scripted(SDL_EVENT_FINGER_UP, x, y, f); };
        const auto frames = [&](int n) { unsigned bits = 0; for (int i = 0; i < n; ++i) bits = pad.Read(false); return bits; };
        // (before a game: the buttons there, as with Auto shot)
        down(270, 400, 1);
        up(270, 400, 1);
        frames(4);
        assert(pad.TopLabel() == "SHOT");
        playing = true;
        assert(frames(300) == 0); // (no finger: nothing fired, however long, and not taken for a tally)
        assert(pad.TopLabel() == "FOCUS");
        down(300, 1000, 1);
        assert(frames(3) == full);
        // BOMB: a tap lasts a few frames, and a finger that stays holds it, as the button (a charged barrier), wherever it goes
        down(200, 300, 2);
        up(200, 300, 2);
        for (int i = 0; i < 4; ++i) assert(pad.Read(false) == (full | bomb));
        assert(frames(30) == full);
        down(200, 300, 2);
        assert(frames(30) == (full | bomb));
        pad.Scripted(SDL_EVENT_FINGER_MOTION, 210, 1000, 2);
        assert(frames(3) == (full | bomb));
        up(210, 1000, 2);
        assert(frames(3) == full);
        // FOCUS: a tap, and another back
        down(100, 950, 2);
        assert(pad.Read(false) == shot);
        up(100, 950, 2);
        assert(frames(60) == shot);
        down(100, 950, 2);
        up(100, 950, 2);
        assert(frames(3) == full);
        // ... held: until it is lifted
        down(100, 950, 2);
        assert(frames(40) == shot);
        up(100, 950, 2);
        assert(frames(3) == full);
        // The first lifted: nothing fired; down again it steers and fires, wherever it is
        up(300, 1000, 1);
        assert(frames(3) == 0);
        down(200, 300, 1);
        assert(frames(5) == full);
        // A tally: the shots not out though fired: the shot's button is back, and stays with the finger lifted to press it
        frames(240); // (a bomb's own time past)
        out = false;
        frames(70);
        assert(pad.TopLabel() == "SHOT");
        up(200, 300, 1);
        frames(30);
        assert(pad.TopLabel() == "SHOT");
        out = true;
        down(200, 300, 1);
        frames(3);
        assert(pad.TopLabel() == "FOCUS");
        // The room about the picture, RAPID's colour or FOCUS's in play, nothing out of it; and nothing on the picture
        std::vector<uint32_t> pixels;
        int width = 0, height = 0;
        const auto at = [&](int x, int y) {
            pad.Stale();
            pad.TakePicture(pixels, width, height);
            return pixels[static_cast<size_t>(y / 2) * width + x / 2];
        };
        const uint32_t rapidRoom = at(20, 860);
        assert(rapidRoom >> 24 != 0 && at(20, 20) == rapidRoom && at(20, 150) == 0 && at(20, 810) == 0);
        up(200, 300, 1);
        assert(at(20, 860) >> 24 < rapidRoom >> 24); // (darker with no finger down)
        down(200, 300, 1);
        assert(at(20, 860) == rapidRoom);
        down(100, 950, 2);
        up(100, 950, 2);
        const uint32_t focusRoom = at(20, 860);
        assert(focusRoom >> 24 != 0 && focusRoom != rapidRoom && at(20, 810) == 0);
        up(200, 300, 1);
        playing = false;
        frames(12);
        assert(at(20, 860) == 0);
    }
    // A ship the game holds itself for a while as its bomb goes off: still in play, unless the game says otherwise
    {
        TouchControls pad("Shot|Bomb");
        bool playing = true, there = true;
        pad.SetShip({[&](float &x, float &y) { x = y = 100; return there; },
                     [](float dx, float dy, float &x, float &y) { x = dx; y = dy; }, [&] { return playing; }});
        pad.AutoShot(true);
        pad.FingersOnly(true);
        pad.Follow(true);
        pad.Layout(540, 1200, {0, 100, 540, 720});
        const auto frames = [&](int n) { unsigned bits = 0; for (int i = 0; i < n; ++i) bits = pad.Read(false); return bits; };
        pad.Scripted(SDL_EVENT_FINGER_DOWN, 300, 400, 1);
        assert(frames(10) == kRapidBit);
        const auto bombed = [&](bool still) {
            pad.Scripted(SDL_EVENT_FINGER_DOWN, 200, 300, 2);
            pad.Scripted(SDL_EVENT_FINGER_UP, 200, 300, 2);
            frames(6);
            there = false;
            playing = still;
        };
        bombed(true);
        assert(frames(97) == kRapidBit && pad.TopLabel() == "FOCUS");
        there = true;
        frames(200);
        there = false; // (with no bomb: gone after a few frames)
        frames(12);
        assert(pad.TopLabel() == "SHOT");
        there = true;
        frames(10);
        bombed(false);
        frames(12);
        assert(pad.TopLabel() == "SHOT");
    }
    // ... in the other games: what a second finger presses away from the picture and on it, and the one button left on show
    {
        const unsigned second = 1u << (kFirstButton + 1), third = 1u << (kFirstButton + 2);
        struct Play {
            std::unique_ptr<TouchControls> pad;
            void Down(float x, float y) { pad->Scripted(SDL_EVENT_FINGER_DOWN, x, y, 2); }
            void Up(float x, float y) { pad->Scripted(SDL_EVENT_FINGER_UP, x, y, 2); }
            unsigned Frames(int n) { unsigned bits = 0; for (int i = 0; i < n; ++i) bits = pad->Read(false); return bits; }
            // (the bits of a finger's 30th frame down there, then of the 30th after)
            std::pair<unsigned, unsigned> Hold(float x, float y) {
                Down(x, y);
                const unsigned held = Frames(30);
                Up(x, y);
                return {held, Frames(30)};
            }
            uint32_t Room() {
                std::vector<uint32_t> pixels;
                int width = 0, height = 0;
                pad->Stale();
                pad->TakePicture(pixels, width, height);
                return pixels[static_cast<size_t>(860 / 2) * width + 20 / 2];
            }
        };
        const auto play = [](const char *buttons, const char *hides, const char *top, const char *both, const char *bombs, const char *fires,
                             const char *zones = "yes") {
            Play p{std::make_unique<TouchControls>(buttons, hides, top, both, bombs, "", fires, zones)};
            p.pad->SetShip({[](float &x, float &y) { x = y = 100; return true; },
                            [](float dx, float dy, float &x, float &y) { x = dx; y = dy; }, [] { return true; }});
            p.pad->AutoShot(true);
            p.pad->FingersOnly(true);
            p.pad->Follow(true);
            p.pad->Layout(540, 1200, {0, 100, 540, 720});
            p.pad->Scripted(SDL_EVENT_FINGER_DOWN, 300, 400, 1);
            p.Frames(10);
            return p;
        };
        const auto is = [](std::pair<unsigned, unsigned> got, unsigned held, unsigned after) { return got.first == held && got.second == after; };
        constexpr float kX = 200, kOn = 300, kOff = 950;
        // Raiden: BOMB away from the picture, nothing on it; the room lit while it is pressed
        Play p = play("Shot|Bomb", "", "None", "", "", "");
        assert(is(p.Hold(kX, kOff), kRapidBit | bomb, kRapidBit) && is(p.Hold(kX, kOn), kRapidBit, kRapidBit));
        const uint32_t named = p.Room();
        p.Down(kX, kOff);
        assert(p.Room() >> 24 > named >> 24);
        p.Up(kX, kOff);
        assert(p.Room() == named);
        // the Strikers: CHARGE, the shot held alone, from a tap for as long as it takes, and as long as the finger stays
        p = play("Shot|Bomb", "", "Hold Charge 60", "", "", "");
        assert(is(p.Hold(kX, kOn), kRapidBit | bomb, kRapidBit));
        p.Down(kX, kOff);
        p.Up(kX, kOff);
        assert(p.Frames(58) == shot && p.Frames(10) == kRapidBit);
        p.Down(kX, kOff);
        assert(p.Frames(90) == shot);
        p.Up(kX, kOff);
        assert(p.Frames(3) == kRapidBit);
        // Gunbird 2: the game's own CHARGE button; Battle Garegga: FORM, its one other
        p = play("Shot|Bomb|Charge", "", "Charge", "", "", "");
        assert(is(p.Hold(kX, kOff), kRapidBit | third, kRapidBit) && is(p.Hold(kX, kOn), kRapidBit | bomb, kRapidBit));
        p = play("Shot|Bomb|Formation", "", "None", "", "", "");
        assert(is(p.Hold(kX, kOff), kRapidBit | third, kRapidBit) && is(p.Hold(kX, kOn), kRapidBit | bomb, kRapidBit));
        // Muchi Muchi Pork!: LARD from a tap until the next, or while held, the room in FOCUS's colour
        p = play("Shot|Lard attack|Bomb", "", "Switch Lard attack", "", "", "Held");
        const uint32_t shots = p.Room();
        p.Down(kX, kOff);
        p.Up(kX, kOff);
        assert(p.Frames(60) == second && p.Room() != shots);
        p.Down(kX, kOff);
        p.Up(kX, kOff);
        assert(p.Frames(3) == shot && p.Room() == shots);
        assert(is(p.Hold(kX, kOff), second, shot) && is(p.Hold(kX, kOn), shot | third, shot));
        // Daioh: the next of its three weapons from each touch, however long, the room in each one's colour; and BOMB
        p = play("Ion shot|Laser|Missile|Bomb", "", "Switch Laser|Missile", "", "", "Held");
        const uint32_t ion = p.Room();
        assert(is(p.Hold(kX, kOff), second, second) && is(p.Hold(kX, kOff), third, third) && p.Room() != ion);
        assert(is(p.Hold(kX, kOn), third | third << 1, third));
        assert(is(p.Hold(kX, kOff), shot, shot) && p.Room() == ion);
        // Suicide Club: ROSE on the picture, the shot let go from a tap for as long as it takes
        p = play("Slow|Button B|Shot|Button 4", "Button B|Button 4", "Focus Slow", "", "Rest Rose 185", "Held Shot");
        p.Down(kX, kOn);
        p.Up(kX, kOn);
        assert(p.Frames(180) == 0 && p.Frames(10) == third);
        // Batrider: AURA, BOMB, and the one more on show where Auto shot has BOMB, as large
        p = play("Shot|Bomb|Special", "", "Rest Aura 200", "", "", "");
        assert(is(p.Hold(kX, kOff), 0, 0) && p.Frames(200) == kRapidBit && is(p.Hold(kX, kOn), kRapidBit | bomb, kRapidBit));
        const float x = 60;
        const auto button = [&] {
            float ty = 830;
            while (ty < 1140 && !(p.pad->OnButton(x, ty) && p.pad->OnButton(x, ty + 40))) {
                ty += 4;
            }
            assert(ty < 1140);
            return ty + 20;
        };
        const float y = button();
        assert(is(p.Hold(x, y), kRapidBit | third, kRapidBit));
        // Pink Sweets says where each goes: ROSE away from the picture, SPEED, the shot and Formation, on it, and FORM on show
        p = play("Shot|Formation|Button 3|Button 4", "Button 3|Button 4", "Alone Formation", "Speed", "Rest Rose 185", "", "Rose|Speed|Form");
        assert(button() == y && is(p.Hold(x, y), second, kRapidBit) && is(p.Hold(kX, kOn), shot | second, kRapidBit));
        p.Down(kX, kOff);
        p.Up(kX, kOff);
        assert(p.Frames(180) == 0 && p.Frames(10) == kRapidBit);
    }
}

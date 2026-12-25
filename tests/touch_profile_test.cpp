// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// c++ -std=c++20 tests/touch_profile_test.cpp port/touch.cpp $(pkg-config --cflags --libs sdl3) -o /tmp/touch-test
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
        pad.Scripted(SDL_EVENT_FINGER_MOTION, 530, 250);
        assert(pad.Read(false) == (rapid | 8));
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
        // The shot held from a tap until the game has it charged, not for all the frames given
        pad = with("Shot|Bomb", "Hold Charge 100", "");
        top(*pad);
        for (int i = 0; i < 40; ++i) assert(pad->Read(false) == shot);
        charged = true;
        assert(pad->Read(false) == kRapidBit);
        charged = false;
        for (int i = 0; i < 20; ++i) assert(pad->Read(false) == kRapidBit);
    }
}

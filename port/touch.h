// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp; from cps2recomp's port/touch.h.
//
// Controls on a touch screen (a phone): a stick (or following the finger, below), the game's buttons (game.cfg's `buttons`, up to four), and Coin,
// Start and the menu; player 1's, beside a gamepad's and the keys. Held sideways they go where the window has room
// beside the picture (a standing game's picture leaves a phone most of its width), over its edges where it has not;
// held upright, under the picture, which then goes to the top of the screen. They are shown on Android until a
// gamepad or a key is used (and not at all with the Touch controls feature off), and elsewhere only once a touch
// screen is touched. With no finger on the screen for five seconds they are no longer drawn (the picture whole
// again); a touch brings them back, and is a press of what is under it, as when they are drawn.
// In the menu the stick moves through it and the first two buttons choose and go back.
// Follow the finger (the Touch movement feature's first choice, as some of Cave's own phone ports played): no stick;
// a finger put down anywhere away from the buttons moves the ship as it moves, the same distance on the screen, from
// where the ship is (not to under the finger, which would hide it). The ship's place is the game's own, read from its
// memory (its hit box, Game::hitBoxes), and the stick is pushed each frame toward where the finger says, let go
// within half the ship's step of it; with no ship (a title, a choice of ship, the in-game menu) the finger is a stick
// centred where it went down.
// 1:1 (the Touch movement 1:1 feature, where the game can: Game::moveShip): following the finger, the ship is put
// where the finger says as the game reads its controls, however far it went since the last frame, instead of the
// stick pushed toward it at the game's own speed; the game's own edges hold it, and the finger is tied to it again
// there and as a lost ship comes back.
// A finger is read when the game reads its controls (Feed, from the port's read), as the keys are: no frame later.
#pragma once

#include "touch_words.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace port {

class TouchControls {
public:
    // `buttons`: the game's names for its buttons ("Shot|Bomb|...")
    // What Auto shot makes of them, game.cfg's touch_auto_shot_..., each empty where the game needs none:
    // hides: the game's buttons, by their names in buttons, not shown with Auto shot (and a Full auto not fired in the
    // shot's place either: a board that comes with it off, DoDonPachi's).
    // fires: what it fires, else the first button by turns, or the game's Full auto: "Held", the shot held, where the
    // game's own fire is faster than presses (V-Five); "Held NAME", another button held (Raiden DX's own rapid shot);
    // "NAME", another by turns (Suicide Club's third).
    // top: the top button, FOCUS and RAPID where the shot held is a laser or the like, else
    //   "NAME", one of the game's buttons (Gunbird 2's Charge); "Alone NAME", the shot let go while it is pressed (Pink
    //   Sweets' Formation); "Hold NAME FRAMES", the shot held alone that long from a tap,
    //   or until the game has it charged (Ship::charged),
    //   and as long as the button is (the Strikers' Charge); "Rest NAME FRAMES", the shot let go that long, and as long
    //   as the button is, then fired again (Batrider's Aura); "Switch NAME", the second button fired by turns in place
    //   of the shot until it is pressed again (Sol Divide's Sword), or held where the shot is (Muchi Muchi Pork!'s Lard
    //   attack, a form taken until the shot is pressed), or "Switch NAME|NAME", the buttons after the shot one after the other,
    //   then the shot again (Daioh's three weapons); "Focus NAME", FOCUS as ever, holding that button
    //   instead of the shot (ESP Ra.De.'s Laser), or, with another one fired, as well; "Lock", "Unlock", FOCUS's place
    //   LOCK and UNLOCK, held from the start (Deathsmiles' lock shot) or not (Ibara's options, still at an angle while
    //   it is); "None", no button there in play, where the shot held does nothing (Hotdog Storm).
    // both: the first two together, the big button in BOMB's place (Sol Divide's Magic), or one between the top one and
    // BOMB where the game has a bomb too (Deathsmiles' Power); "NAME FRAMES", pressed that long from a tap.
    // bomb: the button in BOMB's place where the game has none of that name (ESP Ra.De.'s Guard barrier), or "Rest NAME
    // FRAMES", the shot let go, as the top's (Pink Sweets' Rose: its Rose Cracker charges while nothing is fired, and
    // comes with the next shot); else the one named Bomb, wherever it is (Muchi Muchi Pork!'s third), else the second.
    // turn: where the first two buttons are a shot each way (Deathsmiles' left and right), a big button of that name, by
    // BOMB, choosing which is fired (and held): the second first
    // fingers (touch_fingers_only, FingersOnly's): "yes", or where its second finger presses what, "OUTSIDE|PICTURE|BUTTON", each
    // as its button says in play (Pink Sweets' "Rose|Speed|Form")
    explicit TouchControls(const std::string &buttons, const std::string &autoShotHides = "", const std::string &autoShotTop = "",
                           const std::string &autoShotBoth = "", const std::string &autoShotBomb = "",
                           const std::string &autoShotTurn = "", const std::string &autoShotFires = "",
                           const std::string &fingersOnly = "");
    // The window's size in its pixels, and where the picture is in it
    void Layout(int width, int height, const SDL_FRect &picture);
    // An event of the window's: a finger's is the controls' (true); a gamepad's or a key's hides them
    bool Event(const SDL_Event &event);
    // The finger events waiting in SDL's queue taken now (after SDL_PumpEvents), each given to Event
    void Feed();
    bool Shown() const {
        return m_shown && m_allowed;
    }
    // Off (the Touch controls feature): never shown, never pressed
    void Allow(bool allowed);
    // A finger asked first, shown or not, allowed or not: true takes it from the controls (the open in-game menu's
    // taps, port/main.cpp, so that it answers a finger even with the controls off)
    std::function<bool(const SDL_Event &event, float x, float y)> before;
    // One of the controls' buttons drawn under (x, y), in the window's pixels
    bool OnButton(float x, float y) const {
        return Shown() && !m_idle && Hit(x, y) >= 0;
    }
    // Where player 1's ship is now, upright as the cabinet stood it (the stick's up its up), in the board's pixels;
    // false: none in play. And a step across the window (its pixels) in those pixels
    struct Ship {
        std::function<bool(float &x, float &y)> where;
        std::function<void(float dx, float dy, float &x, float &y)> fromWindow;
        // Some games draw a ship on their selection screen. It still needs normal confirm input.
        std::function<bool()> playing;
        // (Direct: (x, y), in where's pixels, brought within where the game takes the ship and given back so, and the
        // ship put there at once if `put`; false: not now, or the game cannot)
        std::function<bool(float &x, float &y, bool put)> moveTo;
        // (Auto shot: whether the player's shots are out, where the game's hit boxes give them. None for a while with
        // the shot held is a screen where the game does not let the ship fire, a boss's end and a stage's tally: the
        // top button is the shot there, pressed to hurry it on, as before a game)
        std::function<bool()> firing;
        // (Auto shot's Switch: whether the game is in what the second button brings, Game::touchHolding. Once it was and
        // is no more, the shot is fired again)
        std::function<bool()> holding;
        // (Auto shot's Hold: whether the shot held is charged, Game::touchCharged: let go then)
        std::function<bool()> charged;
        // (Direct: which way the field's sides are, where it can be wider than the picture: 0 across, 1 up and down, in a
        // game that scrolls sideways)
        int sides = 0;
        // (whether the game is still at its own frame, begun before the screen's last: slowed down, as on the board.
        // Nothing is read or put until it is done)
        std::function<bool()> busy;
    };
    void SetShip(Ship ship) {
        m_ship = std::move(ship);
    }
    // Follow the finger (on) or the stick (the Touch movement feature)
    void Follow(bool on);
    // Following the finger 1:1 (the Touch movement 1:1 feature, as Cave's own phone ports play): the ship put where
    // the finger says each frame (Ship::moveTo), however far it went, instead of the stick pushed toward it at the
    // game's own speed. Where the game cannot (no moveTo, or it says not now), the stick as before
    void Direct(bool on);
    // Android's optional profile. Only offered for games with Shot and Bomb as the first two buttons.
    void AutoShot(bool on);
    // Auto shot with no buttons on show in play: the finger followed fires as long as it is down, and nothing is fired without
    // one. A second one presses by where it is: on the picture BOMB; anywhere else away from the buttons the top button (or,
    // with none there, the game's one other), or BOMB in a game with nothing else to press, the picture then nothing. It is as
    // the button, a tap or as long as it stays; FOCUS and the like from a tap until the next, or held, until it is lifted. A
    // game with one more yet has that on show, as large as BOMB and where it is. The room about the picture has a word, very
    // large and very dark: which is on (RAPID, FOCUS), or what is pressed there (CHARGE, BOMB)
    void FingersOnly(bool on);
    // Auto shot's FOCUS/RAPID and BOMB at the right (the left hand steers) instead of the left
    void ButtonsRight(bool on);
    // (checks: a finger put down, moved and lifted, in the window's pixels, as a touch screen's would be)
    void Scripted(SDL_EventType type, float x, float y, SDL_FingerID finger = 1);
    // One of the game's buttons named another way for now (Game::touchLabel: Dai-Fukkatsu's bomb button BOOST in its
    // Power style), by its place in `buttons` (0 the first); nullptr or "" its own name again
    void Relabel(int button, const char *label);
    // (checks: what the top button says now: SHOT, FOCUS or RAPID with Auto shot, or the game's own: touch_auto_shot_top)
    std::string TopLabel() const;
    // (checks: the last frame's steering, for a log)
    std::string Steering() const;
    // Their picture to be given again (TakePicture), to a presenter made anew
    void Stale() {
        m_changed = true;
    }
    // Upright: the picture is to go at the top of the window (the controls under it)
    bool WantsPictureAtTop(int width, int height) const {
        return Shown() && height > width;
    }
    // Player 1's controls held (port/bindings.h's bits), read once a frame: a press lasts a few frames however short
    // the tap; and the menu's choose and back (recomp::kMenu* bits) as last read. With the menu open, the stick held
    // in one way goes on through its rows, as a held key does in a list.
    uint32_t Read(bool menuOpen);
    unsigned Menu() const;
    // The buttons held, and the taps still lasting, with nothing counted as read (not the stick)
    uint32_t Held() const;
    // The menu button was pressed since this was last asked
    bool TakeMenuPress();
    // Their picture, when it changed since this was last asked (and for nothing shown, an empty one): half the
    // window's size, stretched over the whole window; red in the low byte, alpha (how much shows) in the high, not
    // premultiplied (as the overlays are: gpu_base.h, shading.h)
    bool TakePicture(std::vector<uint32_t> &pixels, int &width, int &height);

private:
    struct Control {
        float x, y, radius; // in the window's pixels
        uint32_t bits;      // what it presses (none for the menu button)
        std::string label;
        bool menu = false;
    };
    int Hit(float x, float y) const;
    // (what a control presses now: Auto shot's top button the game's own there, touch_auto_shot_top)
    uint32_t Presses(int control) const;
    // (Auto shot's top button in play where the game has none, touch_auto_shot_top's None: neither drawn nor pressed)
    bool Hidden(size_t control) const;
    // (Auto shot's top button pressed in play: FOCUS/RAPID or SWORD/SHOT, chosen, not held)
    bool TopChooses() const;
    std::string AutoTop() const;
    bool InStick(float x, float y) const;
    uint32_t Steer(bool menuOpen), SteerNow(bool menuOpen);
    void Changed() {
        m_changed = true;
    }
    void Draw();

    bool m_shown = false, m_allowed = true, m_changed = true, m_menuPressed = false;
    bool m_idle = false;    // (shown, but no finger for a while: not drawn)
    uint64_t m_touched = 0; // (when a finger was last on the screen, SDL_GetTicks)
    int m_width = 0, m_height = 0;
    SDL_FRect m_picture{};
    float m_stickX = 0, m_stickY = 0, m_stickRadius = 0; // the stick's middle and reach
    float m_knobX = 0, m_knobY = 0;                      // where its finger is
    SDL_FRect m_stickArea{};                             // where a finger going down takes the stick
    std::vector<Control> m_controls;
    std::vector<std::string> m_names; // the game's buttons'
    std::map<int, std::string> m_relabel; // (named another way for now: Relabel)
    struct Finger {
        int control; // the stick (-1), the finger followed (kFollowing), a stray one (kStray) or a control
        int reads;   // frames it has been read in
        float x, y;  // where it went down, and where it is now
        float nowX, nowY;
        int chosen = 0; // (kChoosing: what it chose as it went down)
    };
    // (a stray finger: one put down away from the buttons while another holds the stick or is followed, as a thumb
    // that missed its button does. It does nothing, and the other keeps steering; slid onto a button, it presses it)
    static constexpr int kFollowing = -2, kStray = -3;
    // (FingersOnly's second finger choosing FOCUS or back, and nothing else until it is lifted; and the frames of a hold, a
    // choice let go with the finger)
    static constexpr int kChoosing = -4, kHeldChoice = 15;
    bool m_fingersOnly = false;
    bool Followed() const; // (a finger followed now)
    bool FingersPlay() const; // (FingersOnly's ways hold now: a ship in play that can fire)
    // (the controls a second finger presses outside the picture and on it, and the one still on show, in BOMB's place; -1:
    // none. And their names, where the game says which: touch_fingers_only)
    int m_outside = -1, m_inside = -1, m_third = -1;
    std::vector<std::string> m_zones;
    int Zone(float x, float y) const; // (the control a second finger presses there)
    const Control &Placed(size_t control) const; // (where a control is now)
    // (what the top button chooses: FOCUS or not, or which of the game's buttons is fired in the shot's place)
    int Chosen() const {
        return m_top == Top::kSwitch ? m_switched : m_focused;
    }
    int Choices() const {
        return m_top == Top::kSwitch ? m_switches : 2;
    }
    void Choose(int which);
    std::string Choice(int which) const; // (its name)
    TouchWord m_word;           // (the room's word as last drawn, and which, how tall)
    std::string m_wordSaid;
    float m_wordTall = 0;
    // Following the finger: the ship's place and the finger's when the two were tied (none yet: tied at the next
    // frame with a ship), the ship's last place, and each way (across, down) the stick's push last frame (-1, 0, 1),
    // the ship's step at a push, and the frames pushed without it moving (at the screen's edge: the finger's further
    // way forgotten)
    // (Auto shot: on, FOCUS chosen (Shot held), a ship in play, FOCUS and BOMB at the right; the game's Full auto)
    bool m_autoShot = false, m_focused = false, m_playing = false, m_buttonsRight = false;
    uint32_t m_fullAuto = 0, m_autoShotHidden = 0;
    // (Auto shot's top button in play, game.cfg's touch_auto_shot_top: FOCUS/RAPID; one of the game's buttons, the shot
    // let go meanwhile with m_topAlone; the shot held alone, or let go, for m_holdFrames from a tap (m_holdLeft,
    // m_restLeft still to go); which of the shot and the game's buttons after it is fired (m_switched, of m_switches of
    // them); or none)
    enum class Top { kFocus, kButton, kHold, kRest, kSwitch, kNone };
    Top m_top = Top::kFocus;
    int m_topButton = 0, m_holdFrames = 0, m_holdLeft = 0, m_restLeft = 0;
    // (m_topAlone's button: the frames still to go of its press from a tap, and those it has been down)
    int m_aloneLeft = 0, m_aloneFor = 0;
    bool m_topAlone = false, m_rested = false; // (m_rested: the shot let go, or held alone, at the last read)
    int m_focusButton = 0; // (what FOCUS holds: the shot, or touch_auto_shot_top's Focus NAME)
    // (FOCUS chosen from the start, and again where it would be let go: Lock; named LOCK and UNLOCK)
    bool m_focusFirst = false, m_focusLocks = false;
    // (touch_auto_shot_fires: the shot held, and which of the game's buttons is the shot, its turns counted)
    bool m_fireHeld = false;
    int m_shotButton = 0;
    uint32_t m_turns = 0;
    std::string m_topName;
    int m_switched = 0, m_switches = 0;
    bool m_holdingSeen = false; // (Ship::holding, since it was switched)
    // (touch_auto_shot_both: the big button pressing the first two together, which control it is, and the frames still
    // to go of its press from a tap: both let go a moment first, then pressed together)
    std::string m_bothName;
    int m_bothControl = -1, m_castLeft = 0, m_castPress = 0;
    bool m_bothBig = false; // (the big one: the game has no bomb)
    // (the game's button in BOMB's place: its Bomb, or touch_auto_shot_bomb's, else the second; or a button letting the
    // shot go, m_bombRest its name, for m_restFrames from a tap)
    int m_bomb = 1, m_bombControl = -1, m_restFrames = 0;
    std::string m_bombRest;
    // (touch_auto_shot_turn: its name, which control it is, and which of the first two is fired now)
    std::string m_turnName;
    int m_turnControl = -1, m_side = 0;
    int m_playingFor = 0; // (frames the ship has been in play, or not, against m_playing)
    int m_awayFor = 0;    // (and those since it was in play)
    // (in play with the shot held, frames without the ship's shots: a second of them is a screen where it cannot fire,
    // m_quiet, the top button the shot until its shots are out again; then FOCUS, from the shot, as a game begins)
    int m_quietFor = 0;
    bool m_quiet = false;
    // (frames since BOMB, the game's button there, was last held: a bomb's own time is not such a screen. Dai-Ou-Jou's
    // laser bomb, from the shot held, has none of the ship's shots out for more than two seconds)
    int m_sinceBomb = 1 << 16;
    bool m_relayout = false; // (laid out again at the next Layout, the window the same)
    bool m_follow = false;
    Ship m_ship;
    struct Axis {
        float anchor = 0, last = 0, step = 2;
        int push = 0, stuck = 0;
    };
    bool m_tied = false;
    Axis m_axis[2];
    // (Direct: on, and where the ship was to be after last frame, if it was put: a ship not there since was moved by
    // the game, at the edge of its play or lost, and the finger is tied to it again where it is. The stick is pushed
    // the way the ship goes, so that it leans as the game draws it moving, and the ship put a step short of where it
    // is to be: the game's own step, learnt each way as it goes, straight and across (diagonally): m_step[axis][across],
    // taken once two frames in a row went the same (one at the edge of its play, held there, is not its step)
    bool m_direct = false, m_put = false;
    float m_putAt[2] = {0, 0}, m_wrote[2] = {0, 0};
    int m_pushed[2] = {0, 0};
    // (the field's side the finger holds the ship against, -1, 0 or 1, and where it is)
    int m_against = 0;
    float m_edge = 0;
    float m_step[2][2] = {{2, 2}, {2, 2}}, m_went[2][2] = {{0, 0}, {0, 0}};
    // (Direct, in the game's slowdown: frames of the screen in a row in which the ship's step was still to come)
    int m_late = 0;
    uint32_t m_steered = 0; // (the last frame's steering: held while the game is still at its frame, Ship::busy)
    float m_fingerX = 0, m_fingerY = 0;
    std::string m_steering;
    std::map<SDL_FingerID, Finger> m_fingers;            // each finger down
    std::vector<std::pair<uint32_t, int>> m_lingering;   // a short tap's: its bits, and the frames still to give them
    uint32_t m_stick = 0, m_read = 0, m_stickBefore = 0;
    int m_stickHeld = 0; // the frames the stick has been held the same way
    std::vector<uint32_t> m_pixels;
    int m_pictureWidth = 0, m_pictureHeight = 0;
};

} // namespace port

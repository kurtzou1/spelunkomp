// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp; from cps2recomp's port/touch.cpp.
//
// The controls on a touch screen (touch.h).
#include "touch.h"

#include "bindings.h"
#include "../recomp-common/menu.h"
#include "../recomp-common/text.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace port {

namespace {

constexpr int kLeast = 4;          // the frames a press lasts at least (a quick tap's down and up can come in one frame)
// (touch_auto_shot_both's press from a tap: the two let go for kCastGap frames, so that the game sees them both come
// down together, then pressed together for kCastPress)
constexpr int kCastGap = 2, kCastPress = 8;
// (touch_auto_shot_fires' NAME: the button pressed and let go by turns, Rapid shot's as it comes)
constexpr int kTurnOn = 4, kTurnOff = 3;
// (touch_auto_shot_top's Alone: the shot let go that many frames before the button is pressed: Pink Sweets takes one
// pressed up to three frames after the shot as pressed with it)
constexpr int kAloneGap = 4;
constexpr int kStageAway = 120; // no ship in play for more frames than this: another stage since, not a hit
constexpr uint64_t kIdleMs = 5000; // no finger for this long: not drawn
constexpr uint32_t kUp = 0x01, kDown = 0x02, kLeft = 0x04, kRight = 0x08; // (bindings.h's stick bits)

// A colour, its alpha premultiplied (red in the low byte)
uint32_t Premultiplied(int r, int g, int b, float alpha) {
    const auto by = [alpha](int c) { return static_cast<uint32_t>(std::lround(c * alpha)); };
    return by(r) | by(g) << 8 | by(b) << 16 | static_cast<uint32_t>(std::lround(255 * alpha)) << 24;
}

// One colour over another, both premultiplied
uint32_t Over(uint32_t top, uint32_t under) {
    const uint32_t keep = 255 - (top >> 24);
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const uint32_t c = ((top >> shift) & 0xFF) + ((under >> shift) & 0xFF) * keep / 255;
        out |= std::min<uint32_t>(c, 255) << shift;
    }
    return out;
}

struct Picture {
    std::vector<uint32_t> &pixels;
    int width, height;

    // A disc, its edge smoothed; `ring`: only that much of it inside the edge (0: filled)
    void Disc(float cx, float cy, float radius, float ring, int r, int g, int b, float alpha) {
        const int x0 = std::max(0, static_cast<int>(cx - radius - 1)), x1 = std::min(width, static_cast<int>(cx + radius + 2));
        const int y0 = std::max(0, static_cast<int>(cy - radius - 1)), y1 = std::min(height, static_cast<int>(cy + radius + 2));
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                const float d = std::hypot(x + 0.5f - cx, y + 0.5f - cy);
                float cover = std::clamp(radius - d + 0.5f, 0.0f, 1.0f);
                if (ring > 0) {
                    cover *= std::clamp(d - (radius - ring) + 0.5f, 0.0f, 1.0f);
                }
                if (cover > 0) {
                    uint32_t &at = pixels[static_cast<size_t>(y) * width + x];
                    at = Over(Premultiplied(r, g, b, alpha * cover), at);
                }
            }
        }
    }
    // A rectangle of one colour, in place of what was there (what is behind the rest, drawn first)
    void Fill(float left, float top, float right, float bottom, int r, int g, int b, float alpha) {
        const int x0 = std::clamp(static_cast<int>(std::ceil(left)), 0, width), x1 = std::clamp(static_cast<int>(right), x0, width);
        const int y0 = std::clamp(static_cast<int>(std::ceil(top)), 0, height), y1 = std::clamp(static_cast<int>(bottom), y0, height);
        for (int y = y0; y < y1; y++) {
            std::fill_n(pixels.begin() + static_cast<ptrdiff_t>(y) * width + x0, x1 - x0, Premultiplied(r, g, b, alpha));
        }
    }
    // A word in large letters, its middle at (cx, cy)
    void Cover(float cx, float cy, const TouchWord &word, float alpha) {
        const int left = static_cast<int>(std::lround(cx - word.width * 0.5f)), top = static_cast<int>(std::lround(cy - word.height * 0.5f));
        uint32_t under = 0, both = 0; // (the last pixel's, most of them as the one before: a letter's inside on one colour)
        uint8_t cover = 0;
        for (int y = std::max(0, -top); y < std::min(word.height, height - top); y++) {
            for (int x = std::max(0, -left); x < std::min(word.width, width - left); x++) {
                const uint8_t here = word.cover[static_cast<size_t>(y) * word.width + x];
                if (here == 0) {
                    continue;
                }
                uint32_t &at = pixels[static_cast<size_t>(top + y) * width + left + x];
                if (here != cover || at != under) {
                    cover = here;
                    under = at;
                    both = Over(Premultiplied(255, 255, 255, alpha * cover / 255), under);
                }
                at = both;
            }
        }
    }
    // Text in the menu's small font, its middle at (cx, cy)
    void Text(float cx, float cy, float dot, const std::string &text, float alpha) {
        using namespace recomp::text;
        const float w = TextWidth(text.c_str(), dot) - dot, h = 7 * dot;
        float x = cx - w / 2;
        const float y = cy - h / 2;
        const uint32_t colour = Premultiplied(255, 255, 255, alpha);
        // (dots not of whole pixels: each pixel by as much of it as the dot has, or some would be twice as wide as others)
        const bool whole = dot == std::floor(dot);
        const auto part = [this, alpha](float x0, float y0, float x1, float y1) {
            for (int py = std::max(0, static_cast<int>(y0)); py < std::min(height, static_cast<int>(std::ceil(y1))); py++) {
                for (int px = std::max(0, static_cast<int>(x0)); px < std::min(width, static_cast<int>(std::ceil(x1))); px++) {
                    const float across = std::min(x1, px + 1.0f) - std::max(x0, static_cast<float>(px));
                    const float down = std::min(y1, py + 1.0f) - std::max(y0, static_cast<float>(py));
                    if (across > 0 && down > 0) {
                        uint32_t &at = pixels[static_cast<size_t>(py) * width + px];
                        at = Over(Premultiplied(255, 255, 255, alpha * across * down), at);
                    }
                }
            }
        };
        for (unsigned char ch : text) {
            const uint8_t *glyph = kFont[(ch < 32 || ch > 126 ? '?' : ch) - 32];
            for (int col = 0; col < 5; col++) {
                for (int row = 0; row < 8; row++) {
                    if ((glyph[col] & (1 << row)) && !whole) {
                        part(x + col * dot, y + row * dot, x + (col + 1) * dot, y + (row + 1) * dot);
                    } else if (glyph[col] & (1 << row)) {
                        for (int py = static_cast<int>(y + row * dot); py < static_cast<int>(y + (row + 1) * dot); py++) {
                            for (int px = static_cast<int>(x + col * dot); px < static_cast<int>(x + (col + 1) * dot); px++) {
                                if (px >= 0 && py >= 0 && px < width && py < height) {
                                    uint32_t &at = pixels[static_cast<size_t>(py) * width + px];
                                    at = Over(colour, at);
                                }
                            }
                        }
                    }
                }
            }
            x += kCharWidth * dot;
        }
    }
};

constexpr SDL_TouchID kScriptedTouch = 0x5C819700D0000001ull; // (checks' fingers: Scripted)

// A finger on a screen the picture is on (a phone's, a touch screen's), not a laptop's touchpad
bool OnScreen(const SDL_TouchFingerEvent &finger) {
    return finger.touchID == kScriptedTouch || SDL_GetTouchDeviceType(finger.touchID) == SDL_TOUCH_DEVICE_DIRECT;
}

// The stick's eight ways, by the angle of (dx, dy) (down the screen positive): each a quarter of the way round from
// its neighbours
uint32_t Way(float dx, float dy) {
    const float angle = std::atan2(-dy, dx) * 180.0f / 3.14159265f; // (0 right, 90 up)
    const int way = static_cast<int>(std::floor((angle + 360.0f + 22.5f) / 45.0f)) % 8;
    static const uint32_t kWays[8] = {kRight, kUp | kRight, kUp, kUp | kLeft, kLeft, kDown | kLeft, kDown, kDown | kRight};
    return kWays[way];
}

// The controls are drawn at half the window's size (stretched to it), their lines and letters in dots of about a
// 260th of the window's shorter side
constexpr float kDrawnAt = 0.5f;
// (FingersOnly's word about the picture: how much shows of the room's colour, and of the word on it, and of the two with
// nothing fired, and while what the word names is pressed)
constexpr float kRoomAlpha = 0.09f, kWordAlpha = 0.09f, kUnfired = 0.45f, kPressed = 2.0f;
float Dot(float width, float height) {
    return std::max(1.0f, std::round(std::min(width, height) * kDrawnAt / 260.0f));
}
// A label's letters' size, in the picture's pixels, in a button of this radius (the window's): as large as goes across
// the ring's inside, its dots whole (measured on its letters, not their cells' gap after the last), and no larger than
// one and a half dots; a long label smaller, to fit, in quarters of a pixel where whole ones would leave it at one
float LabelSize(float radius, size_t letters, float dot) {
    const float inside = std::max(0.0f, radius * kDrawnAt - 1.5f * dot) * 2 * 0.9f;
    const float fits = inside / static_cast<float>(std::max<size_t>(letters, 3) * recomp::text::kCharWidth - 1);
    const float size = fits < 2 ? std::floor(fits * 4) / 4 : std::floor(fits);
    return std::min(std::max(1.0f, size), dot * 1.5f);
}
// The radius of Menu, Coin and Start, from the size the layout gives them: larger by as little as keeps START's five
// letters from half the size of the others' four (one dot to their two, on a phone where a few pixels less room, as
// the picture filling the window or a navigation bar leaves, would have them so)
float RowButton(float radius, float dot) {
    for (int i = 0; i < 64 && LabelSize(radius, 5, dot) * 2 <= LabelSize(radius, 4, dot); ++i) {
        radius += 1;
    }
    return radius;
}

} // namespace

TouchControls::TouchControls(const std::string &buttons, const std::string &autoShotHides, const std::string &autoShotTop,
                             const std::string &autoShotBoth, const std::string &autoShotBomb, const std::string &autoShotTurn,
                             const std::string &autoShotFires, const std::string &fingersOnly) {
#ifdef __ANDROID__
    m_shown = !SDL_HasGamepad(); // (a phone's own controls, unless a gamepad is there from the start)
    m_touched = SDL_GetTicks();
#endif
    const auto upper = [](std::string name) {
        name.erase(0, name.find_first_not_of(' '));
        name.erase(name.find_last_not_of(' ') + 1);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return name;
    };
    std::vector<std::string> hides;
    for (size_t from = 0; from <= autoShotHides.size();) {
        const size_t bar = std::min(autoShotHides.find('|', from), autoShotHides.size());
        hides.push_back(upper(autoShotHides.substr(from, bar - from)));
        from = bar + 1;
    }
    // The game's buttons by its names (a shot, a bomb, and so on), else the board's four
    std::vector<std::string> whole; // (their names before they are shortened)
    for (size_t from = 0; !buttons.empty() && m_names.size() < static_cast<size_t>(kButtons);) {
        const size_t bar = buttons.find('|', from);
        std::string name = upper(buttons.substr(from, bar == std::string::npos ? std::string::npos : bar - from));
        whole.push_back(name);
        // (one Auto shot does without: what it does already, as a game's own rapid fire, or is done another way)
        const bool hidden = !name.empty() && std::find(hides.begin(), hides.end(), name) != hides.end();
        if (hidden) {
            m_autoShotHidden |= 1u << (kFirstButton + m_names.size());
        }
        // (a long name shortened to what tells it apart: SHOT L and SHOT R, AUTO for Full auto, C for Button C, GUARD for
        // Guard barrier)
        if (const size_t space = name.find(' '); name.size() > 7 && space != std::string::npos) {
            const std::string first = name.substr(0, space), last = name.substr(name.rfind(' ') + 1);
            name = first == "SHOT" ? "SHOT " + last.substr(0, 1) : first == "FULL" || first == "BUTTON" ? last : first;
        } else if (name.size() > 7) {
            name = name.substr(0, 4); // (Formation: FORM, as Set up buttons has it)
        }
        if (name == "AUTO" && !hidden) { // (one hidden is not fired either: the board as it comes has it off)
            m_fullAuto = 1u << (kFirstButton + m_names.size());
        }
        m_names.push_back(name.substr(0, 7));
        if (bar == std::string::npos) {
            break;
        }
        from = bar + 1;
    }
    // Auto shot's top button, where the game's shot held is not a laser (touch_auto_shot_top), and a big button pressing
    // the first two together (touch_auto_shot_both)
    const auto named = [&](const std::string &name) {
        const auto at = std::find(whole.begin(), whole.end(), name);
        return at == whole.end() ? -1 : static_cast<int>(at - whole.begin());
    };
    const std::string top = upper(autoShotTop);
    const size_t space = top.find(' ');
    const std::string first = top.substr(0, space), rest = space == std::string::npos ? "" : upper(top.substr(space + 1));
    // ("NAME FRAMES", after a word of the above: 0 where it is not that)
    const auto timed = [&](const std::string &text, std::string &name) {
        const size_t last = text.rfind(' ');
        const int frames = last == std::string::npos ? 0 : std::atoi(text.c_str() + last + 1);
        if (frames > 0) {
            name = upper(text.substr(0, last)).substr(0, 7);
        }
        return std::max(frames, 0);
    };
    // (what Auto shot fires, where not the first button by turns: touch_auto_shot_fires)
    const std::string fires = upper(autoShotFires);
    const bool other = fires.rfind("HELD ", 0) == 0; // ("Held NAME")
    m_fireHeld = other || fires == "HELD";
    m_shotButton = m_focusButton = std::max(named(other ? fires.substr(5) : fires), 0);
    if (first == "HOLD" || first == "REST") {
        // ("Hold NAME FRAMES", "Rest NAME FRAMES")
        if (const int frames = timed(rest, m_topName); frames > 0) {
            m_top = first == "HOLD" ? Top::kHold : Top::kRest;
            m_holdFrames = frames;
        }
    } else if (first == "ALONE" && named(rest) > 0) {
        m_top = Top::kButton;
        m_topButton = named(rest);
        m_topAlone = true;
    } else if (first == "SWITCH" && named(rest.substr(0, rest.find('|'))) == 1) {
        // (the buttons after the shot, as many as are named)
        m_top = Top::kSwitch;
        m_topButton = 1;
        m_switches = 2 + static_cast<int>(std::count(rest.begin(), rest.end(), '|'));
    } else if (first == "FOCUS" && named(rest) >= 0) {
        m_focusButton = named(rest); // (FOCUS as ever, holding it: ESP Ra.De.'s laser, its own button)
    } else if (top == "LOCK" || top == "UNLOCK") {
        m_focusLocks = true; // (UNLOCK/LOCK, from the start held, Deathsmiles' lock shot, or let go, Ibara's options)
        m_focusFirst = m_focused = top == "LOCK";
    } else if (top == "NONE") {
        m_top = Top::kNone;
    } else if (named(top) > 0) {
        m_top = Top::kButton;
        m_topButton = named(top);
    }
    // (BOMB's: where the game's bomb is not its second button, Muchi Muchi Pork!'s, or has another name, ESP Ra.De.'s
    // Guard barrier; a button letting the shot go, Pink Sweets' Rose; where the game has none, the big button
    // presses the first two together, touch_auto_shot_both)
    const std::string bombName = upper(autoShotBomb);
    if (bombName.rfind("REST ", 0) == 0) {
        m_restFrames = timed(bombName.substr(5), m_bombRest); // (or letting the shot go: Pink Sweets' Rose)
    }
    const int bomb = !bombName.empty() ? named(bombName) : named("BOMB");
    m_bomb = bomb > 0 ? bomb : 1;
    if (const std::string both = upper(autoShotBoth); !both.empty() && m_names.size() >= 2) {
        // ("NAME FRAMES": pressed that long from a tap)
        const size_t last = both.rfind(' ');
        const int frames = last == std::string::npos ? 0 : std::atoi(both.c_str() + last + 1);
        m_bothName = (frames > 0 ? both.substr(0, last) : both).substr(0, 7);
        m_castPress = frames > 0 ? frames : kCastPress;
        m_bothBig = bomb <= 0 && m_bombRest.empty();
    }
    if (!upper(autoShotTurn).empty() && m_names.size() >= 2) {
        m_turnName = upper(autoShotTurn).substr(0, 7);
        m_side = 1;
    }
    for (size_t from = 0, bar = fingersOnly.find('|'); bar != std::string::npos && from <= fingersOnly.size(); from = bar + 1) {
        bar = std::min(fingersOnly.find('|', from), fingersOnly.size());
        m_zones.push_back(upper(fingersOnly.substr(from, bar - from)));
    }
}

void TouchControls::Allow(bool allowed) {
    if (allowed == m_allowed) {
        return;
    }
    m_allowed = allowed;
    m_playing = m_quiet = false;
    m_switched = 0;
    m_focused = m_focusFirst;
    m_playingFor = 0;
    m_fingers.clear();
    m_lingering.clear();
    m_stick = 0;
    Changed();
}

void TouchControls::AutoShot(bool on) {
    if (m_autoShot != on) {
        m_autoShot = on;
        m_playing = m_quiet = false;
        m_switched = 0;
        m_focused = m_focusFirst;
        m_playingFor = 0;
        m_fingers.clear();
        m_lingering.clear();
        m_tied = false;
        m_width = 0; // rebuild the layout even if the picture has not moved
        Changed();
    }
}

void TouchControls::Follow(bool on) {
    if (on == m_follow) {
        return;
    }
    m_follow = on;
    m_fingers.clear();
    m_lingering.clear();
    m_stick = 0;
    m_tied = false;
    Changed();
}

void TouchControls::FingersOnly(bool on) {
    if (on != m_fingersOnly) {
        m_fingersOnly = on;
        m_fingers.clear();
        m_lingering.clear();
        m_tied = false;
        Changed();
    }
}

bool TouchControls::Followed() const {
    return std::any_of(m_fingers.begin(), m_fingers.end(), [](const auto &f) { return f.second.control == kFollowing; });
}

bool TouchControls::FingersPlay() const {
    return m_fingersOnly && m_autoShot && m_playing && !m_quiet;
}

int TouchControls::Zone(float x, float y) const {
    const bool picture = x >= m_picture.x && x < m_picture.x + m_picture.w && y >= m_picture.y && y < m_picture.y + m_picture.h;
    return picture ? m_inside : m_outside;
}

const TouchControls::Control &TouchControls::Placed(size_t control) const {
    const bool third = FingersPlay() && static_cast<int>(control) == m_third;
    return m_controls[third ? static_cast<size_t>(m_bombControl) : control];
}

void TouchControls::ButtonsRight(bool on) {
    if (on != m_buttonsRight) {
        m_buttonsRight = on;
        m_fingers.clear();
        m_lingering.clear();
        m_relayout = true;
        Changed();
    }
}

void TouchControls::Direct(bool on) {
    if (on == m_direct) {
        return;
    }
    m_direct = on;
    m_put = false;
    m_tied = false;
}

void TouchControls::Scripted(SDL_EventType type, float x, float y, SDL_FingerID finger) {
    SDL_Event event{};
    event.type = type;
    event.tfinger.touchID = kScriptedTouch;
    event.tfinger.fingerID = finger;
    event.tfinger.x = m_width > 0 ? x / m_width : 0;
    event.tfinger.y = m_height > 0 ? y / m_height : 0;
    Event(event);
}

void TouchControls::Relabel(int button, const char *label) {
    const std::string now = label ? label : "";
    const auto at = m_relabel.find(button);
    if (now == (at == m_relabel.end() ? std::string() : at->second)) {
        return;
    }
    if (now.empty()) {
        m_relabel.erase(button);
    } else {
        m_relabel[button] = now;
    }
    Changed();
}

std::string TouchControls::TopLabel() const {
    if (m_controls.empty()) {
        return "";
    }
    return m_autoShot && m_playing && !m_quiet ? AutoTop() : m_controls[0].label;
}

std::string TouchControls::AutoTop() const {
    switch (m_top) {
    case Top::kButton: return m_names[static_cast<size_t>(m_topButton)];
    case Top::kHold:
    case Top::kRest: return m_topName;
    case Top::kSwitch: return Choice((m_switched + 1) % m_switches);
    case Top::kNone: return "";
    default: return m_focusLocks ? (m_focused ? "UNLOCK" : "LOCK") : m_focused ? "RAPID" : "FOCUS";
    }
}

void TouchControls::Choose(int which) {
    if (m_top == Top::kSwitch) {
        m_switched = which;
    } else {
        m_focused = which != 0;
    }
    m_holdingSeen = false;
}

std::string TouchControls::Choice(int which) const {
    if (m_top != Top::kSwitch) {
        return which == 0 ? "RAPID" : m_focusLocks ? "LOCK" : "FOCUS";
    }
    const auto now = m_relabel.find(which);
    return now != m_relabel.end() ? now->second : m_names[static_cast<size_t>(which)];
}

bool TouchControls::TopChooses() const {
    return m_playing && !m_quiet && (m_top == Top::kFocus || m_top == Top::kSwitch);
}

bool TouchControls::Hidden(size_t control) const {
    const int at = static_cast<int>(control);
    if (FingersPlay() && at != m_third && (at == 0 || at == m_outside || at == m_inside)) {
        return true;
    }
    return control == 0 && m_autoShot && m_playing && !m_quiet && m_top == Top::kNone;
}

uint32_t TouchControls::Presses(int control) const {
    if (control == 0 && m_autoShot && m_playing && !m_quiet && m_top == Top::kButton) {
        return 1u << (kFirstButton + m_topButton);
    }
    return m_controls[static_cast<size_t>(control)].bits;
}

std::string TouchControls::Steering() const {
    return m_steering;
}

void TouchControls::Layout(int width, int height, const SDL_FRect &picture) {
    if (!m_relayout && width == m_width && height == m_height && picture.x == m_picture.x && picture.y == m_picture.y &&
        picture.w == m_picture.w && picture.h == m_picture.h) {
        return;
    }
    m_relayout = false;
    if (m_autoShot && (width > height) != (m_width > m_height)) {
        m_playing = m_tied = m_quiet = false;
        m_switched = 0;
        m_focused = m_focusFirst;
        m_playingFor = 0;
        m_fingers.clear();
        m_lingering.clear();
    }
    m_width = width;
    m_height = height;
    m_picture = picture;
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    m_controls.clear();
    m_bothControl = m_bombControl = m_turnControl = m_outside = m_inside = m_third = -1;
    const int count = m_names.empty() ? kButtons : static_cast<int>(m_names.size());
    // (the buttons in a row, or two rows of two for four, about the point (bx, by); in the game's order from the right,
    // so the first, the shot, is the furthest from the stick: AUTO BOMB SHOT)
    auto addButtons = [&](float bx, float by, float button) {
        const float gap = button * 2.35f;
        if (m_autoShot) {
            // Auto shot: FOCUS/RAPID over BOMB in one column near the edge where the thumb that does not steer rests (the
            // left; the right with ButtonsRight), and no Full auto, which the profile fires itself, nor those the game
            // has Auto shot do without (touch_auto_shot_hides). One more of the game's (Dai-Fukkatsu's HYPER) between
            // them, BOMB a place lower; more, at the other side, away from the steering thumb's
            const float edge = button * 1.6f, apart = button * 2.7f, middle = m_stickY + button * 0.6f;
            const float column = m_buttonsRight ? w - edge : edge, others = m_buttonsRight ? w - bx : bx;
            // (and not the one the top button is in play, nor the one fired by turns in place of the shot, nor the other
            // way's shot where TURN chooses)
            const auto label = [&](int i) { return m_names.empty() ? std::to_string(i + 1) : m_names[static_cast<size_t>(i)]; };
            const uint32_t both = (1u << kFirstButton) | (1u << (kFirstButton + 1));
            std::vector<Control> rest;
            for (int i = 1; i < count; i++) {
                if ((i != m_bomb || !m_bombRest.empty()) && i != m_focusButton && i != m_shotButton && (1u << (kFirstButton + i)) != m_fullAuto &&
                    !((1u << (kFirstButton + i)) & m_autoShotHidden) && !(i == 1 && !m_turnName.empty()) &&
                    !(m_top != Top::kFocus && m_top != Top::kHold && i == m_topButton) && !(m_top == Top::kSwitch && i < m_switches)) {
                    rest.push_back({0, 0, button, 1u << (kFirstButton + i), label(i)});
                }
            }
            // (the first two together where the game has a bomb too, between FOCUS and BOMB: Deathsmiles' POWER; the one
            // other button of the game's there otherwise, as Dai-Fukkatsu's HYPER)
            std::vector<Control> between;
            if (!m_bothName.empty() && !m_bothBig) {
                between.push_back({0, 0, button, both, m_bothName});
            } else if (rest.size() == 1) {
                between.swap(rest);
            }
            // (BOMB the larger, the one wanted at once: as far from the one over it, and from the window's side, as the
            // others are; the column raised where the window is too short for it)
            const float bomb = button * 1.5f, lower = bomb - button, side = bomb + edge - button;
            const float bombX = m_buttonsRight ? w - side : side;
            const float above = between.size() == 1 ? 2.0f : 1.0f;
            const float first = std::min(middle - apart * 0.5f, h - bomb * 1.4f - lower - apart * above);
            // (the big one the first two together where the game has no bomb: touch_auto_shot_both, Sol Divide's MAGIC;
            // or nothing, the shot let go meanwhile, Pink Sweets' ROSE. None in a game of one button, Nostradamus)
            const bool hasBig = m_bothBig || !m_bombRest.empty() || m_bomb < count;
            const uint32_t big = m_bothBig ? both : !m_bombRest.empty() ? 0u : 1u << (kFirstButton + m_bomb);
            const std::string bigLabel = m_bothBig ? m_bothName : !m_bombRest.empty() ? m_bombRest : hasBig ? label(m_bomb) : "";
            // (the first button even where the shot is another: it chooses, before a game. Named the shot there, its own
            // name or that of the button Auto shot fires: Suicide Club's third)
            const bool shotFirst = !m_names.empty() && m_names[0] == "SHOT";
            m_controls.push_back({column, first, button, 1u << kFirstButton, label(shotFirst ? 0 : m_shotButton)});
            if (between.size() == 1) {
                between[0].x = column;
                between[0].y = first + apart;
                m_bothControl = between[0].bits == both ? static_cast<int>(m_controls.size()) : -1;
                m_controls.push_back(between[0]);
            }
            const float bombY = first + apart * (1 + static_cast<float>(between.size())) + lower;
            if (hasBig) {
                m_bombControl = static_cast<int>(m_controls.size());
                m_bothControl = m_bothBig ? m_bombControl : m_bothControl;
                m_controls.push_back({bombX, bombY, bomb, big, bigLabel});
            }
            const int one = between.size() == 1 ? 1 : -1; // (between's)
            if (m_zones.size() == 3) {
                // (by its label; the top button's is another out of play)
                const auto zone = [&](const std::string &name) {
                    const auto named = std::find_if(m_controls.begin() + 1, m_controls.end(), [&](const Control &c) { return c.label == name; });
                    return named == m_controls.end() ? 0 : static_cast<int>(named - m_controls.begin());
                };
                m_outside = zone(m_zones[0]);
                m_inside = zone(m_zones[1]);
                m_third = zone(m_zones[2]);
            } else {
                m_outside = m_top != Top::kNone ? 0 : one > 0 ? one : m_bombControl;
                m_inside = m_outside != m_bombControl ? m_bombControl : -1;
                m_third = m_outside == 0 ? one : -1;
            }
            if (!m_turnName.empty()) {
                // (TURN as big, up from BOMB and in towards the picture, the thumb between the two)
                const float off = bomb * 1.6f;
                m_turnControl = static_cast<int>(m_controls.size());
                m_controls.push_back({m_buttonsRight ? bombX - off : bombX + off, bombY - off, bomb, 0, m_turnName});
            }
            for (size_t k = 0; k < rest.size(); k++) {
                rest[k].x = others + (static_cast<float>(k) - (static_cast<float>(rest.size()) - 1) * 0.5f) * gap;
                rest[k].y = by;
                m_controls.push_back(rest[k]);
            }
            return;
        }
        for (int i = 0; i < count; i++) {
            const int place = count - 1 - i;
            float x, y;
            if (count > 3) {
                const int row = place / 2, column = place % 2;
                x = bx + (column - 0.5f) * gap;
                y = by + (row - 0.5f) * gap;
            } else {
                // (a little rising to the right, as fingers lie)
                x = bx + (place - (count - 1) * 0.5f) * gap;
                y = by - (place - (count - 1) * 0.5f) * button * 0.5f;
            }
            const std::string label = m_names.empty() ? std::to_string(i + 1) : m_names[static_cast<size_t>(i)];
            m_controls.push_back({x, y, button, 1u << (kFirstButton + i), label});
        }
    };
    Control menu{0, 0, 0, 0, "MENU"};
    menu.menu = true;
    if (h > w) {
        // Upright: under the picture (at the top of the window), the stick at the left and the buttons at the right,
        // Menu, Coin and Start in a row along the bottom; over the picture's foot where there is little room
        const float room = std::max(h - (picture.y + picture.h), h * 0.3f);
        const float top = h - room;
        const float small = RowButton(std::min(w * 0.06f, room * 0.08f), Dot(w, h)), row = h - small * 1.8f;
        const float middle = top + (row - small * 1.5f - top) * 0.5f;
        m_stickRadius = std::min(w * 0.2f, (row - top) * 0.36f);
        m_stickX = w * 0.25f;
        m_stickY = middle;
        m_stickArea = {0, top, w * 0.5f, row - small * 1.2f - top};
        addButtons(w * 0.72f, middle, std::min(w * 0.075f, (row - top) * 0.14f));
        // (Auto shot: Menu in the middle, away from FOCUS and BOMB, and Coin and Start at the other side from them)
        const bool mirror = m_autoShot && m_buttonsRight;
        const auto across = [&](float x) { return (mirror ? 1 - x : x) * w; };
        menu.x = across(m_autoShot ? 0.5f : 0.15f);
        menu.y = row;
        menu.radius = small;
        m_controls.push_back(menu);
        m_controls.push_back({across(m_autoShot ? 0.69f : 0.65f), row, small, kCoinBit, "COIN"});
        m_controls.push_back({across(m_autoShot ? 0.87f : 0.85f), row, small, kStartBit, "START"});
    } else {
        // Sideways: each side, the room beside the picture, or a fifth of the window if there is less (then over the
        // picture); the stick at the left, the buttons at the right, Menu, Coin and Start at the top
        const float side = std::max(picture.x, w * 0.2f);
        m_stickRadius = std::min(side * 0.4f, h * 0.2f);
        m_stickX = side * 0.5f;
        m_stickY = h * 0.66f;
        const float small = RowButton(std::min(side * 0.12f, h * 0.06f), Dot(w, h)), top = small * 1.6f;
        m_stickArea = {0, top + small * 1.4f, side * 1.15f, h};
        addButtons(w - side * 0.5f, h * 0.62f, std::min(side * 0.16f, h * 0.09f));
        menu.x = side * 0.3f;
        menu.y = top;
        menu.radius = small;
        m_controls.push_back(menu);
        m_controls.push_back({w - side * 0.75f, top, small, kCoinBit, "COIN"});
        m_controls.push_back({w - side * 0.25f, top, small, kStartBit, "START"});
    }
    m_knobX = m_stickX;
    m_knobY = m_stickY;
    Changed();
}

int TouchControls::Hit(float x, float y) const {
    // (the nearest whose disc, a little larger than drawn, is under the finger)
    int found = -1;
    float best = 0;
    for (size_t i = 0; i < m_controls.size(); i++) {
        const Control &c = Placed(i);
        if (Hidden(i)) {
            continue;
        }
        const float d = std::hypot(x - c.x, y - c.y) / (c.radius * 1.3f);
        if (d < 1 && (found < 0 || d < best)) {
            found = static_cast<int>(i);
            best = d;
        }
    }
    return found;
}

bool TouchControls::InStick(float x, float y) const {
    return x >= m_stickArea.x && x < m_stickArea.x + m_stickArea.w && y >= m_stickArea.y && y < m_stickArea.y + m_stickArea.h;
}

void TouchControls::Feed() {
    SDL_Event events[16];
    int got;
    while ((got = SDL_PeepEvents(events, 16, SDL_GETEVENT, SDL_EVENT_FINGER_DOWN, SDL_EVENT_FINGER_CANCELED)) > 0) {
        for (int i = 0; i < got; i++) {
            Event(events[i]);
        }
    }
}

bool TouchControls::Event(const SDL_Event &event) {
    switch (event.type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_KEY_DOWN:
        // (a gamepad or the keys are being played with; not the system's Back, which a phone has too)
        if (m_shown && !(event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_AC_BACK)) {
            m_shown = false;
            m_playing = m_quiet = false;
            m_switched = 0;
            m_focused = m_focusFirst;
            m_playingFor = 0;
            m_fingers.clear();
            m_lingering.clear();
            m_stick = 0;
            Changed();
        }
        return false;
    default: return false;
    }
    if (before && OnScreen(event.tfinger) && before(event, event.tfinger.x * m_width, event.tfinger.y * m_height)) {
        return true;
    }
    if (!m_allowed || !OnScreen(event.tfinger)) {
        return true;
    }
    m_touched = SDL_GetTicks();
    if (!m_shown || m_idle) {
        m_shown = true;
        m_idle = false;
        Changed();
    }
    const float x = event.tfinger.x * m_width, y = event.tfinger.y * m_height;
    const SDL_FingerID finger = event.tfinger.fingerID;
    if (event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_FINGER_CANCELED) {
        if (auto it = m_fingers.find(finger); it != m_fingers.end()) {
            if (it->second.control == kStray) {
                // (nothing held)
            } else if (it->second.control == kChoosing) {
                // (let go with the finger, where there are two: with more each touch is the next)
                if (it->second.reads >= kHeldChoice && Choices() == 2 && Chosen() == it->second.chosen) {
                    Choose(1 - it->second.chosen);
                }
            } else if (it->second.control == kFollowing) {
                m_tied = false;
            } else if (it->second.control < 0) {
                if (it->second.reads < kLeast && m_stick) {
                    m_lingering.push_back({m_stick, kLeast - it->second.reads});
                }
                m_stick = 0;
                m_knobX = m_stickX;
                m_knobY = m_stickY;
            } else if (it->second.reads < kLeast) {
                m_lingering.push_back({Presses(it->second.control), kLeast - it->second.reads});
            }
            m_fingers.erase(it);
            Changed();
        }
        return true;
    }
    auto it = m_fingers.find(finger);
    if (event.type == SDL_EVENT_FINGER_DOWN) {
        // The stick takes a finger anywhere in its part of the screen away from the buttons; following the finger, a
        // finger anywhere away from them is followed. Not while another holds it: this one is stray (kStray), unless
        // the other is not on the screen any more (its lifting missed), when this one takes over
        int hit = Hit(x, y);
        bool stick = hit < 0 && (m_follow || InStick(x, y)), second = false;
        if (stick) {
            int count = 0;
            SDL_Finger **down = event.tfinger.touchID == kScriptedTouch ? nullptr : SDL_GetTouchFingers(event.tfinger.touchID, &count);
            for (auto other = m_fingers.begin(); other != m_fingers.end();) {
                bool there = true;
                if (down && (other->second.control == kFollowing || other->second.control == -1)) {
                    there = std::any_of(down, down + count, [&](const SDL_Finger *f) { return f->id == other->first; });
                }
                if (!there) {
                    if (other->second.control == -1) {
                        m_stick = 0;
                        m_knobX = m_stickX;
                        m_knobY = m_stickY;
                    }
                    other = m_fingers.erase(other);
                    m_tied = false;
                } else {
                    stick = stick && other->second.control != kFollowing && other->second.control != -1;
                    ++other;
                }
            }
            SDL_free(down);
            if (!stick) {
                hit = FingersPlay() ? Zone(x, y) : -1;
                second = hit >= 0;
                if (!second) {
                    m_fingers.emplace(finger, Finger{kStray, 0, x, y, x, y});
                    return true;
                }
            }
        }
        if (hit < 0 && !stick) {
            return true;
        }
        if (hit >= 0 && m_controls[static_cast<size_t>(hit)].menu) {
            m_menuPressed = true;
        }
        if (TopChooses() && hit == 0) {
            Choose((Chosen() + 1) % Choices());
            if (second) {
                m_fingers.emplace(finger, Finger{kChoosing, 0, x, y, x, y, Chosen()});
            }
            Changed();
            return true; // neither a held button nor a tap to stretch across frames
        }
        if (m_playing && !m_quiet && hit == 0 && (m_top == Top::kHold || m_top == Top::kRest)) {
            (m_top == Top::kHold ? m_holdLeft : m_restLeft) = m_holdFrames; // (held alone, or let go, from a tap: Read)
        }
        if (m_playing && !m_quiet && hit == 0 && m_topAlone) {
            m_aloneLeft = kAloneGap + kLeast; // (the shot let go, then the button, from a tap: Read)
        }
        if (m_autoShot && hit >= 0 && hit == m_bothControl) {
            m_castLeft = kCastGap + m_castPress;
        }
        if (m_autoShot && hit >= 0 && hit == m_turnControl) {
            m_side ^= m_playing ? 1 : 0; // (TURN: the other way's shot fired, and held, from now; nothing out of play)
            Changed();
            return true;
        }
        if (m_playing && m_autoShot && hit >= 0 && hit == m_bombControl && !m_bombRest.empty()) {
            m_restLeft = m_restFrames; // (the shot let go from a tap: Read)
        }
        if (stick && m_follow) {
            m_tied = false;
        }
        it = m_fingers.emplace(finger, Finger{stick ? (m_follow ? kFollowing : -1) : hit, 0, x, y, x, y}).first;
    } else if (it == m_fingers.end()) {
        return true;
    }
    it->second.nowX = x;
    it->second.nowY = y;
    if (it->second.control == kStray) {
        // (slid onto a button: that one pressed, as on a panel; not the menu's, pressed only where a finger goes down)
        const int hit = Hit(x, y);
        if (event.type == SDL_EVENT_FINGER_MOTION && hit >= 0 && !m_controls[static_cast<size_t>(hit)].menu &&
            !(TopChooses() && hit == 0)) {
            it->second = {hit, 0, it->second.x, it->second.y, x, y};
        }
    } else if (it->second.control == kFollowing || it->second.control == kChoosing) {
        // (steered at each frame's read: Steer; or done as it went down)
        if (event.type == SDL_EVENT_FINGER_MOTION) {
            return true; // (nothing drawn goes with it: their picture is not made again each frame of a drag)
        }
    } else if (it->second.control < 0) {
        // Eight ways: each a quarter of the way round from its neighbours, none within a fifth of the reach
        const float dx = x - m_stickX, dy = y - m_stickY, d = std::hypot(dx, dy);
        const float reach = std::min(d, m_stickRadius);
        m_knobX = d > 0 ? m_stickX + dx / d * reach : m_stickX;
        m_knobY = d > 0 ? m_stickY + dy / d * reach : m_stickY;
        m_stick = d > m_stickRadius * 0.2f ? Way(dx, dy) : 0;
    } else if (event.type == SDL_EVENT_FINGER_MOTION) {
        // (a finger slid from one button onto another presses that one instead, as on a panel; not onto or off the
        // menu's, which is pressed once, where the finger goes down)
        const int hit = Hit(x, y);
        const auto own = [&](int control) { return m_controls[static_cast<size_t>(control)].menu; };
        if (hit < 0 || hit == it->second.control || own(hit) || own(it->second.control)) {
            return true;
        }
        it->second = {hit, 0};
    }
    Changed();
    return true;
}

uint32_t TouchControls::Steer(bool menuOpen) {
    return m_steered = SteerNow(menuOpen);
}

uint32_t TouchControls::SteerNow(bool menuOpen) {
    if (!menuOpen && m_ship.busy && m_ship.busy()) {
        // The game slowed down, its own frame taking two or more of the screen's: all as it was until it is done. The ship
        // is seen where it is, and may be put, only between the game's frames
        m_steering = "the game still at its frame";
        return m_steered;
    }
    const Finger *following = nullptr;
    for (const auto &[finger, held] : m_fingers) {
        following = held.control == kFollowing ? &held : following;
    }
    m_steering.clear();
    float sx = 0, sy = 0;
    const bool automatic = m_autoShot && Shown() && !menuOpen;
    const bool game = !m_ship.playing || m_ship.playing();
    const bool ship = (following || automatic) && !menuOpen && (!automatic || game) && m_ship.where && m_ship.fromWindow && m_ship.where(sx, sy);
    // (Auto shot's firing, and FOCUS and RAPID, from a ship in play a few frames, and to none a few more: some screens
    // have it and not at every other frame, as a stage's tally does, where they would flicker. FOCUS or RAPID is kept. Some
    // games hold the ship themselves for a second and a half as its bomb goes off, Strikers 1945: it is not gone)
    constexpr int kBombFrames = 240, kBombAway = 120;
    m_sinceBomb = (m_read & (1u << (kFirstButton + m_bomb))) ? 0 : std::min(m_sinceBomb + 1, kBombFrames);
    if (menuOpen && m_playing) {
        m_playing = false; // (at once: the menu's choose is the shot)
        m_playingFor = 0;
        Changed();
    } else if ((automatic && ship) == m_playing) {
        m_playingFor = 0;
    } else if (++m_playingFor >= (!m_playing ? 4 : game && m_sinceBomb < kBombAway ? kBombAway : 12)) {
        m_playing = !m_playing;
        m_playingFor = 0;
        if (m_playing && m_awayFor > kStageAway) {
            m_side = m_turnName.empty() ? 0 : 1; // (a stage begins: the character faces the way it goes, not as TURN left it)
        }
        Changed();
    }
    m_awayFor = m_playing ? 0 : m_awayFor + 1;
    // (Ship::holding: what the second button brings ended by itself, the shot fired again)
    if (m_switched && m_playing && m_ship.holding) {
        const bool holding = m_ship.holding();
        if (m_holdingSeen && !holding) {
            m_switched = 0;
            Changed();
        }
        m_holdingSeen = holding;
    }
    // (Ship::firing: m_quiet)
    constexpr int kQuietFrames = 60;
    // (nor the shot held alone from the top button: the Strikers' charge has none of the ship's shots out; nor let go)
    const bool quiet = m_playing && m_ship.firing && !m_ship.firing() && m_sinceBomb >= kBombFrames && !m_rested;
    // (nothing fired for want of a finger, FingersOnly: it stays as it was)
    const bool unfired = m_fingersOnly && m_playing && !following;
    m_quietFor = unfired ? m_quietFor : quiet ? m_quietFor + 1 : 0;
    if (const bool was = m_quiet; (m_quiet = m_playing && m_quietFor >= kQuietFrames) != was) {
        m_focused = m_focusFirst;
        Changed();
    }
    if (!following) {
        return 0;
    }
    const float fx = following->nowX, fy = following->nowY;
    if (!ship) {
        // No ship (or the menu): a stick centred where the finger went down; turned as the cabinet stood, for the
        // game's own screens, the menu as it is drawn (upright on the window)
        m_tied = false;
        m_put = false;
        m_steering = menuOpen ? "the menu" : "no ship";
        float dx = fx - following->x, dy = fy - following->y;
        if (std::hypot(dx, dy) <= m_stickRadius * 0.2f) {
            return 0;
        }
        if (!menuOpen && m_ship.fromWindow) {
            const float wx = dx, wy = dy;
            m_ship.fromWindow(wx, wy, dx, dy);
        }
        return Way(dx, dy);
    }
    // The ship and the finger tied (where the finger went down, or where it was when the ship came back)
    if (!m_tied) {
        m_tied = true;
        m_put = false;
        m_fingerX = fx;
        m_fingerY = fy;
        m_axis[0].anchor = m_axis[0].last = sx;
        m_axis[1].anchor = m_axis[1].last = sy;
        m_axis[0].push = m_axis[1].push = 0;
        m_against = 0;
    }
    float moved[2];
    m_ship.fromWindow(fx - m_fingerX, fy - m_fingerY, moved[0], moved[1]);
    const float now[2] = {sx, sy};
    if (m_direct && m_ship.moveTo) {
        // 1:1: the ship where the finger says after this frame, within the game's edges. The stick pushed the way it
        // goes (the game draws it leaning) and the ship put a step short, the game's own step then taking it there.
        // Past an edge, or not where it was to be (the game moved it: lost, brought back), the finger is tied to it
        // again where it is, so that its way back moves the ship at once, as the stick's does at an edge
        constexpr float kLean = 0.5f; // (a move of less than this in a frame is put, the stick not pushed)
        // In the game's slowdown its frame takes two or more of the screen's, and one behind begins its next at once, before
        // the screen's. The ship not come to where it was to be, but still where it was, or where it was put, a step short:
        // the game has yet to take its step. It is not the game moving it (the finger would be tied to it again, and its way
        // lost), and nothing is put in the middle of the game's frame: the stick held as it was, until it has. A few such
        // frames in a row (a game holding the ship still, not slowed down): as ever
        constexpr int kLateMost = 4;
        char line[160];
        const auto at = [&](float x, float y) { return std::fabs(now[0] - x) < 1 / 64.0f && std::fabs(now[1] - y) < 1 / 64.0f; };
        if (m_put && m_late < kLateMost && !at(m_putAt[0], m_putAt[1]) &&
            (at(m_axis[0].last, m_axis[1].last) || at(m_wrote[0], m_wrote[1]))) {
            m_late++;
            snprintf(line, sizeof line, "ship %.1f,%.1f late (the game's step to come)", sx, sy);
            m_steering = line;
            return m_steered;
        }
        m_late = 0;
        const bool acrossBefore = m_pushed[0] && m_pushed[1];
        float to[2];
        int push[2];
        for (int a = 0; a < 2; a++) {
            float slack = 0.5f;
            if (m_put && m_pushed[a]) {
                // (the game's step, from where the ship was put to where it went; the step can change, as it does with
                // the shot held: a step's difference is not the game moving it)
                const float went = (now[a] - m_wrote[a]) * static_cast<float>(m_pushed[a]);
                if (went > 0.25f && went < 16.0f && std::fabs(went - m_went[a][acrossBefore]) < 1 / 256.0f) {
                    m_step[a][acrossBefore] = went;
                }
                m_went[a][acrossBefore] = went;
                slack = std::max(slack, m_step[a][acrossBefore]);
            }
            // (nor one held against the side, the view going on that way taking it back from there)
            const float off = m_put ? std::fabs(now[a] - m_putAt[a]) : 0;
            if (off > slack && !(a == m_ship.sides && m_against && off < 16.0f)) {
                m_axis[a].anchor = now[a] - moved[a];
            }
            to[a] = m_axis[a].anchor + moved[a];
            m_axis[a].last = now[a];
            m_axis[a].push = 0;
        }
        const float wanted[2] = {to[0], to[1]};
        if (!m_ship.moveTo(to[0], to[1], false)) {
            // (not now: the game's own, a ship lost and falling; tied again where it is once it can be put)
            m_tied = m_put = false;
            m_pushed[0] = m_pushed[1] = 0;
            snprintf(line, sizeof line, "ship %.1f,%.1f not put", sx, sy);
            m_steering = line;
            return 0;
        }
        for (int a = 0; a < 2; a++) {
            if (std::fabs(to[a] - wanted[a]) > 1 / 64.0f) {
                m_axis[a].anchor = to[a] - moved[a]; // (past the edge: the finger's further way forgotten)
                if (a == m_ship.sides) {
                    m_against = wanted[a] > to[a] ? 1 : -1;
                    m_edge = to[a];
                }
            } else if (a == m_ship.sides && std::fabs(to[a] - m_edge) > 1 / 64.0f) {
                m_against = 0;
            }
            push[a] = to[a] - now[a] > kLean ? 1 : to[a] - now[a] < -kLean ? -1 : 0;
        }
        // Held against the field's side, the stick still pushed that way, as a player's is: in a game whose field is wider
        // than the picture the view goes on to the side only so
        if (m_against && !push[m_ship.sides]) {
            push[m_ship.sides] = m_against;
        }
        const bool across = push[0] && push[1];
        float place[2] = {to[0] - static_cast<float>(push[0]) * m_step[0][across], to[1] - static_cast<float>(push[1]) * m_step[1][across]};
        const bool still = !push[0] && !push[1] && std::fabs(to[0] - now[0]) < 1 / 64.0f && std::fabs(to[1] - now[1]) < 1 / 64.0f;
        uint32_t bits = 0;
        if (still || m_ship.moveTo(place[0], place[1], true)) {
            m_put = true;
            for (int a = 0; a < 2; a++) {
                m_putAt[a] = to[a];
                m_wrote[a] = still ? now[a] : place[a];
                m_pushed[a] = push[a];
            }
            bits = (push[0] > 0 ? kRight : push[0] < 0 ? kLeft : 0) | (push[1] > 0 ? kDown : push[1] < 0 ? kUp : 0);
            snprintf(line, sizeof line, "ship %.1f,%.1f put %.1f,%.1f to %.1f,%.1f step %.2f,%.2f", sx, sy, place[0], place[1], to[0], to[1],
                     m_step[0][across], m_step[1][across]);
        } else {
            m_tied = m_put = false;
            m_pushed[0] = m_pushed[1] = 0;
            snprintf(line, sizeof line, "ship %.1f,%.1f not put", sx, sy);
        }
        m_steering = line;
        return bits;
    }
    uint32_t bits = 0;
    for (int a = 0; a < 2; a++) {
        Axis &axis = m_axis[a];
        if (axis.push) {
            // (the ship's step learnt as it goes: the game's speed, slower with a shot held in most of Cave's; less
            // than a pixel is a nudge, not its step; pushed and not moving for a few frames, it is against the
            // screen's edge: the finger's further way forgotten, so that its way back moves the ship at once)
            const float went = (now[a] - axis.last) * static_cast<float>(axis.push);
            if (went >= 1.0f) {
                axis.step = std::min(went, 16.0f);
                axis.stuck = 0;
            } else if (went > 0.25f) {
                axis.stuck = 0;
            } else if (++axis.stuck >= 4) {
                axis.anchor = now[a] - moved[a];
                axis.stuck = 0;
            }
        } else {
            axis.stuck = 0;
        }
        axis.last = now[a];
        const float off = axis.anchor + moved[a] - now[a];
        // (let go within half a step, and at least a pixel: held still, the ship stays still)
        const float near = std::max(axis.step * 0.5f, 1.0f);
        axis.push = off > near ? 1 : off < -near ? -1 : 0;
        bits |= a == 0 ? (axis.push > 0 ? kRight : axis.push < 0 ? kLeft : 0) : (axis.push > 0 ? kDown : axis.push < 0 ? kUp : 0);
    }
    char line[128];
    snprintf(line, sizeof line, "ship %.1f,%.1f to %.1f,%.1f step %.1f,%.1f", sx, sy, m_axis[0].anchor + moved[0], m_axis[1].anchor + moved[1],
             m_axis[0].step, m_axis[1].step);
    m_steering = line;
    return bits;
}

uint32_t TouchControls::Read(bool menuOpen) {
    const uint32_t stick = m_follow ? Steer(menuOpen) : m_stick;
    m_stickHeld = stick && stick == m_stickBefore ? m_stickHeld + 1 : 0;
    m_stickBefore = stick;
    // (held past a moment in the menu, let go for a frame in every four: another press of it, on to the next row)
    uint32_t bits = menuOpen && m_stickHeld > 18 && m_stickHeld % 4 == 0 ? 0 : stick;
    bool topHeld = false, bothHeld = false, bombHeld = false;
    for (auto &[finger, held] : m_fingers) {
        if (held.control >= 0) {
            bits |= Presses(held.control);
            topHeld = topHeld || held.control == 0;
            bothHeld = bothHeld || held.control == m_bothControl;
            bombHeld = bombHeld || held.control == m_bombControl;
        }
        held.reads++;
    }
    for (auto &[lingering, left] : m_lingering) {
        bits |= lingering;
        left--;
    }
    m_lingering.erase(std::remove_if(m_lingering.begin(), m_lingering.end(), [](const auto &l) { return l.second <= 0; }), m_lingering.end());
    const uint32_t shot = 1u << kFirstButton, second = 1u << (kFirstButton + 1);
    if (m_holdLeft > 0 && m_holdLeft + kLeast < m_holdFrames && !topHeld && m_ship.charged && m_ship.charged()) {
        m_holdLeft = 0; // (the shot held is charged: let go)
        Changed();
    }
    // (the shot held alone from the top button, touch_auto_shot_top's Hold, and the first two pressed together from the
    // big button, touch_auto_shot_both: for a while from a tap, and as long as the finger stays)
    const bool holding = m_playing && !m_quiet && m_top == Top::kHold && (m_holdLeft > 0 || topHeld);
    const bool casting = m_bothControl >= 0 && (m_castLeft > 0 || bothHeld), gap = m_castLeft > m_castPress;
    // (the button pressed alone, touch_auto_shot_top's Alone: a moment after the shot is let go)
    const bool alone = m_playing && !m_quiet && m_topAlone && (m_aloneLeft > 0 || topHeld);
    m_aloneFor = alone ? m_aloneFor + 1 : 0;
    m_aloneLeft = std::max(0, m_aloneLeft - 1);
    if (m_playing && !m_quiet && m_topAlone) {
        const uint32_t top = 1u << (kFirstButton + m_topButton);
        bits = m_aloneFor > kAloneGap ? bits | top : bits & ~top;
    }
    // (the shot let go for it, or for what the game does when it is not pressed, and fired again after:
    // touch_auto_shot_top's Rest, Batrider's aura, touch_auto_shot_bomb's, Pink Sweets' Rose Cracker)
    const bool resting = m_playing && !m_quiet &&
                         (alone || m_restLeft > 0 || (m_top == Top::kRest && topHeld) || (!m_bombRest.empty() && bombHeld));
    m_rested = resting || holding;
    const bool unfired = m_fingersOnly && !Followed();
    if (m_holdLeft == 1 || m_restLeft == 1) {
        Changed(); // (its button lit no more: Draw)
    }
    m_holdLeft = std::max(0, m_holdLeft - 1);
    m_castLeft = std::max(0, m_castLeft - 1);
    m_restLeft = m_playing ? std::max(0, m_restLeft - 1) : 0;
    // (where TURN chooses, the shot the way it faces: Deathsmiles' left or right, and its Rapid shot)
    const uint32_t facing = 1u << (kFirstButton + (m_turnName.empty() ? m_focusButton : m_side));
    const uint32_t rapid = !m_turnName.empty() && m_side ? kRapid2Bit : kRapidBit;
    const uint32_t fired = 1u << (kFirstButton + m_shotButton);
    if (m_playing && m_quiet && (bits & (shot | fired))) {
        // (where the ship cannot fire: the shot's button held, the shot alone, as before a game)
        bits &= ~m_fullAuto;
    } else if (m_playing) {
        // Use the board's Full auto where present, otherwise the player's Rapid shot cadence (or, the top button
        // switched, the second button's: Sol Divide's sword; or the shot held, where the game's own is faster than
        // presses, V-Five's, or another button, Raiden DX's own rapid shot; or another by turns, as Rapid shot comes,
        // Suicide Club's shot, its third)
        const auto byTurns = [this](uint32_t button) { return m_turns++ % (kTurnOn + kTurnOff) < kTurnOn ? button : 0u; };
        const uint32_t turns = m_fullAuto ? m_fullAuto : m_fireHeld ? fired : m_shotButton ? byTurns(fired) : rapid;
        bits &= ~(shot | fired | m_fullAuto | (m_turnName.empty() ? 0u : second));
        if (casting) {
            bits = gap ? bits & ~second : bits | shot | second;
        } else if (holding) {
            bits |= shot;
        } else if (resting || unfired) {
            // (nothing fired)
        } else if (m_top == Top::kSwitch && m_switched) {
            const uint32_t other = 1u << (kFirstButton + m_switched);
            bits |= m_fireHeld ? other : m_switched == 1 ? kRapid2Bit : byTurns(other);
        } else {
            // (FOCUS's button held in place of the shot, or, where the shot is not the first button, as well)
            bits |= m_focused ? facing | (m_shotButton && m_focusButton != m_shotButton ? turns : 0u) : turns;
        }
    }
    m_read = Shown() ? bits : 0;
    return m_read;
}

uint32_t TouchControls::Held() const {
    uint32_t bits = 0;
    for (const auto &[finger, held] : m_fingers) {
        bits |= held.control >= 0 ? m_controls[static_cast<size_t>(held.control)].bits : 0u;
    }
    for (const auto &[lingering, left] : m_lingering) {
        bits |= lingering;
    }
    return Shown() ? bits : 0;
}

unsigned TouchControls::Menu() const {
    const uint32_t pad = m_read;
    return (pad & kUp ? recomp::kMenuUp : 0) | (pad & kDown ? recomp::kMenuDown : 0) | (pad & kLeft ? recomp::kMenuLeft : 0) |
           (pad & kRight ? recomp::kMenuRight : 0) | (pad & (1u << kFirstButton) ? recomp::kMenuConfirm : 0) |
           (pad & (1u << (kFirstButton + 1)) ? recomp::kMenuBack : 0);
}

bool TouchControls::TakeMenuPress() {
    const bool pressed = m_menuPressed;
    m_menuPressed = false;
    return pressed;
}

bool TouchControls::TakePicture(std::vector<uint32_t> &pixels, int &width, int &height) {
    if (Shown() && !m_idle && m_fingers.empty() && SDL_GetTicks() - m_touched > kIdleMs) {
        m_idle = true;
        Changed();
    }
    if (!m_changed) {
        return false;
    }
    m_changed = false;
    if (!Shown() || m_idle || m_width <= 0 || m_height <= 0) {
        pixels.clear();
        return true;
    }
    Draw();
    // (the overlays take colours as they are, not premultiplied)
    pixels.resize(m_pixels.size());
    for (size_t i = 0; i < m_pixels.size(); i++) {
        const uint32_t p = m_pixels[i], a = p >> 24;
        if (a == 0) {
            pixels[i] = 0;
            continue;
        }
        if (i > 0 && p == m_pixels[i - 1]) {
            pixels[i] = pixels[i - 1]; // (most of a room of one colour)
            continue;
        }
        const auto un = [a](uint32_t c) { return std::min<uint32_t>(255, (c * 255 + a / 2) / a); };
        pixels[i] = un(p & 0xFF) | un((p >> 8) & 0xFF) << 8 | un((p >> 16) & 0xFF) << 16 | a << 24;
    }
    width = m_pictureWidth;
    height = m_pictureHeight;
    return true;
}

void TouchControls::Draw() {
    // At half the window's size (stretched to it)
    const float by = kDrawnAt;
    m_pictureWidth = std::max(1, m_width / 2);
    m_pictureHeight = std::max(1, m_height / 2);
    m_pixels.assign(static_cast<size_t>(m_pictureWidth) * m_pictureHeight, 0);
    Picture p{m_pixels, m_pictureWidth, m_pictureHeight};
    const float dot = Dot(static_cast<float>(m_width), static_cast<float>(m_height));
    std::vector<bool> down(m_controls.size(), false);
    for (const auto &[finger, held] : m_fingers) {
        if (held.control >= 0) {
            down[static_cast<size_t>(held.control)] = true;
        }
    }
    // (the button whose tap holds the shot, or lets it go, for a while: lit until it has, a charge seen to be on its way)
    if (m_playing && !m_quiet && !m_controls.empty() && (m_top == Top::kHold ? m_holdLeft > 0 : m_top == Top::kRest && m_restLeft > 0)) {
        down[0] = true;
    }
    if (m_playing && !m_quiet && m_bombControl >= 0 && !m_bombRest.empty() && m_restLeft > 0) {
        down[static_cast<size_t>(m_bombControl)] = true;
    }
    if (FingersPlay()) {
        // A word behind the rest, in all the room about the picture, known without being looked at and too dark to take
        // anything from the picture; darker yet with no finger down, nothing fired. Where a second finger there chooses, it is
        // what is chosen, each in its colour; else what it presses, lit while it does. Under the picture, over the row of Menu,
        // Coin and Start; or at both its sides, under it; over the button still on show
        const float w = static_cast<float>(m_width), h = static_cast<float>(m_height);
        const float right = m_picture.x + m_picture.w, foot = m_picture.y + m_picture.h;
        const bool chooses = TopChooses();
        const std::string word = chooses ? Choice(Chosen()) : m_outside == 0 ? AutoTop() : m_controls[static_cast<size_t>(m_outside)].label;
        float widest = TouchWordWidth(word); // (all it chooses from as tall)
        int named = 0; // (the first of that name)
        for (int i = Choices() - 1; chooses && i >= 0; i--) {
            widest = std::max(widest, TouchWordWidth(Choice(i)));
            named = Choice(i) == word ? i : named;
        }
        const float lit = !chooses && down[static_cast<size_t>(m_outside)] ? kPressed : Followed() ? 1.0f : kUnfired;
        static const int kRooms[4][3] = {{255, 80, 60}, {60, 130, 255}, {70, 215, 110}, {255, 170, 40}}; // (what is pressed: the last)
        const int *colour = kRooms[chooses ? std::min(named, 2) : 3];
        const int r = colour[0], g = colour[1], b = colour[2];
        const auto room = [&](float x0, float y0, float x1, float y1) {
            p.Fill(x0 * by, y0 * by, x1 * by, y1 * by, r, g, b, kRoomAlpha * lit);
        };
        room(0, 0, w, m_picture.y);
        room(0, foot, w, h);
        room(0, m_picture.y, m_picture.x, foot);
        room(right, m_picture.y, w, foot);
        const auto say = [&](float x0, float y0, float x1, float y1) {
            const float tall = std::floor(std::min((x1 - x0) * by * 0.92f / widest, (y1 - y0) * by * 0.86f));
            if (tall < 10 * dot) {
                return; // (no room)
            }
            if (word != m_wordSaid || tall != m_wordTall) {
                m_word = DrawTouchWord(word, tall);
                m_wordSaid = word;
                m_wordTall = tall;
            }
            p.Cover((x0 + x1) * 0.5f * by, (y0 + y1) * 0.5f * by, m_word, kWordAlpha * lit);
        };
        const auto menu = std::find_if(m_controls.begin(), m_controls.end(), [](const Control &c) { return c.menu; });
        float low = h > w ? menu->y - menu->radius : h;
        if (m_third >= 0) {
            const Control &third = Placed(static_cast<size_t>(m_third));
            low = std::min(low, third.y - third.radius);
        }
        if (h > w) {
            say(0, foot, w, low);
        } else {
            say(0, menu->y + menu->radius, m_picture.x, low);
            say(right, menu->y + menu->radius, w, low);
        }
    }
    if (!m_follow) {
        // The stick: its reach, and the knob where the finger holds it
        p.Disc(m_stickX * by, m_stickY * by, m_stickRadius * by, 0, 255, 255, 255, 0.10f);
        p.Disc(m_stickX * by, m_stickY * by, m_stickRadius * by, 2 * dot, 255, 255, 255, 0.35f);
        p.Disc(m_knobX * by, m_knobY * by, m_stickRadius * 0.42f * by, 0, 255, 255, 255, m_stick ? 0.55f : 0.35f);
    }
    // The game's buttons each in a colour (the shot red, the bomb blue, ...), the rest grey
    static const int kColours[4][3] = {{240, 70, 70}, {70, 140, 255}, {255, 200, 50}, {90, 210, 140}};
    for (size_t i = 0; i < m_controls.size(); i++) {
        const Control &c = m_controls[i], &at = Placed(i);
        if (Hidden(i)) {
            continue;
        }
        int button = -1;
        for (int b = 0; b < kButtons; b++) {
            button = c.bits == (1u << (kFirstButton + b)) ? b : button;
        }
        // (the big button pressing the first two together in the bomb's colour, where the bomb is)
        const int *colour = button >= 0 ? kColours[button] : static_cast<int>(i) == m_bothControl ? kColours[1] : nullptr;
        const int r = colour ? colour[0] : 200, g = colour ? colour[1] : 200, b = colour ? colour[2] : 200;
        p.Disc(at.x * by, at.y * by, at.radius * by, 0, r, g, b, down[i] ? 0.65f : 0.25f);
        p.Disc(at.x * by, at.y * by, at.radius * by, 1.5f * dot, r, g, b, 0.7f);
        std::string label = c.label;
        if (const auto named = m_relabel.find(button); button >= 0 && named != m_relabel.end()) {
            label = named->second;
        }
        if (m_playing && !m_quiet && i == 0) {
            label = AutoTop();
        }
        p.Text(at.x * by, at.y * by, LabelSize(at.radius, label.size(), dot), label, 0.85f);
    }
}

} // namespace port

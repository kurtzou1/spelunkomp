// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// What the port writes over the game's picture (the training tools' notes and readouts): a picture of its own, three
// times the game's size so its text is fine, see-through where nothing is written. The GPU lays it over the screen
// (Gpu::SetOverlay); the software path blends it into the picture.
#pragma once

#include "../recomp-common/menu_turn.h"
#include "../recomp-common/overlay_letters.h"
#include "../recomp-common/overlay_text.h"
#include "../recomp-common/text.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace port {

// The Overlay opacity (the feature "overlay_opacity", as cps2recomp's: Soft, Faint, High contrast): how solid the boxes
// behind the words are (`panel`), and the words and marks themselves (`ink`). Soft is how everything was drawn before
// the choice, so each alpha is taken as Soft's and made the choice's share of it
struct OverlayOpacity {
    uint8_t panel, ink;
};
constexpr OverlayOpacity kOverlayOpacity[] = {{112, 232}, {64, 190}, {220, 255}};
// The Overlay text (the feature "overlay_text"), in the order of its choices
inline recomp::overlay::Size OverlaySizeOf(int choice) {
    using recomp::overlay::Size;
    constexpr Size kSizes[] = {Size::Medium, Size::Large, Size::ExtraLarge};
    return kSizes[std::clamp(choice, 0, 2)];
}
inline const OverlayOpacity &OverlayOpacityOf(int choice) {
    return kOverlayOpacity[std::clamp(choice, 0, 2)];
}
// Whether what is written has a box behind it: in the screen's letters, which have an outline, only with High contrast
inline bool Plates(const OverlayOpacity &o) {
    return !recomp::overlay::g_layer || o.panel == kOverlayOpacity[2].panel;
}
// (a colour's alpha, red in the low byte, as Soft's made `share` of `soft`'s, at most `most`)
inline uint32_t Faded(uint32_t colour, unsigned share, unsigned soft, unsigned most) {
    const unsigned a = std::min(most, (colour >> 24) * share / soft);
    return (colour & 0x00FFFFFFu) | (a << 24);
}
// A box behind words, a see-through one (kept under 255, so the words' pass below never takes it for words)
inline uint32_t PlateAlpha(uint32_t colour, const OverlayOpacity &o) {
    return Faded(colour, o.panel, 112, 254);
}
// Every pixel of a picture as the opacity has it: the solid ones (words, lines) the ink's, the see-through ones the
// panel's (`plates`: those are boxes; else they were made with PlateAlpha already, and only the solid are changed)
inline void FadePixels(std::vector<uint32_t> &pixels, const OverlayOpacity &o, bool plates) {
    if (o.panel == kOverlayOpacity[0].panel && o.ink == kOverlayOpacity[0].ink) {
        return; // (Soft: as drawn)
    }
    for (uint32_t &p : pixels) {
        const uint32_t a = p >> 24;
        if (a == 255) {
            p = Faded(p, o.ink, 232, 255);
        } else if (a && plates) {
            p = PlateAlpha(p, o);
        }
    }
}

class Hud {
public:
    static constexpr int kScale = 3;
    int width = 0, height = 0;
    std::vector<uint32_t> pixels; // red in the low byte, alpha in the high

    // A frame's writing begins: nothing written yet. `turn`: the words' turn on this picture, in degrees clockwise
    // (the Menu orientation: recomp-common/menu_turn.h), so they stand upright on a monitor turned on its side; the
    // marks (the hit boxes) are the picture's own, never turned
    // `large`: the words' letters a board pixel a dot (8 of the board's lines tall, not 16 of the 3x picture's 24): an
    // arcade monitor at the board's own lines (the compact menu's screen), where the small ones are a few lines and blur
    void Begin(int w, int h, int turn = 0, bool large = false) {
        m_wordsBefore.swap(m_words);
        m_words.clear();
        if (w != width || h != height || recomp::turn::Normal(turn) != m_turn || large != m_large) {
            m_large = large;
            width = w;
            height = h;
            m_turn = recomp::turn::Normal(turn);
            pixels.assign(static_cast<size_t>(w) * h, 0);
            m_wordsBefore = "\x01"; // (drawn again)
        }
        m_drawn = false;
        m_under.clear();
        m_marks.clear();
        m_shapes.clear();
        m_showInputs = false;
        m_showCorner = false;
        m_showLine = false;
        m_bar = -1;
        m_texts.clear();
    }
    // The Overlay font (the feature "overlay_font"): the frame's words in letters of the screen's own size
    // (recomp-common/overlay_letters.h), Retro or Smooth, kept apart from this picture (Letters) for a layer over it, `w` x
    // `h` pixels, the picture's place on the screen. Not on an arcade monitor or in a small window. Called after Begin
    void Font(bool retro, int w, int h) {
        // (at most 1440 lines: letters are as good stretched from there, and the layer is not too large to make)
        const float scale = std::min(1.0f, 1440.0f / static_cast<float>(std::max(1, h)));
        const int lw = std::max(1, static_cast<int>(w * scale)), lh = std::max(1, static_cast<int>(h * scale));
        int uw = 0, uh = 0, cw = 0, ch = 0;
        recomp::turn::TurnedSize(m_turn, lw, lh, uw, uh);
        recomp::turn::TurnedSize(m_turn, width, height, cw, ch);
        m_screen.Retro(retro);
        m_own.Retro(retro);
        const bool on = !m_large && m_screen.Fit(static_cast<float>(uw), static_cast<float>(uh), ch / kScale) &&
                        m_own.Fit(static_cast<float>(cw), static_cast<float>(ch), ch / kScale);
        if (on != m_fontOn || retro != m_retro || lw != m_layerW || lh != m_layerH) {
            m_fontOn = on;
            m_retro = retro;
            m_layerW = lw;
            m_layerH = lh;
            m_wordsBefore = "\x01"; // (drawn again)
        }
    }
    // The words' layer is to be shown again (call each frame after Changed): it differs from the last, and that was a tenth
    // of a second ago or more, as readings change all the time (`now`: milliseconds; `atOnce`: whenever it was)
    bool LettersChanged(uint64_t now, bool atOnce = false) {
        if (!m_lettersStale || (!atOnce && m_lettersShown && now < m_lettersNext)) {
            return false;
        }
        m_lettersStale = false;
        const bool any = m_apart && m_screen.Any();
        const std::string key = any ? m_screen.Key() + "|" + std::to_string(m_turn) + "|" + std::to_string(m_opacity.ink) : std::string();
        if (key == m_lettersKey) {
            return false;
        }
        m_lettersKey = key;
        m_lettersShown = any;
        m_lettersNext = now + 100;
        if (!any) {
            return true;
        }
        int uw = 0, uh = 0;
        recomp::turn::TurnedSize(m_turn, m_layerW, m_layerH, uw, uh);
        std::vector<uint32_t> &upright = m_turn ? m_lettersUpright : m_letters;
        upright.assign(static_cast<size_t>(uw) * uh, 0);
        m_screen.Paint(upright.data(), uw, uh, 0, 0, m_opacity.ink);
        if (m_turn) {
            m_letters.resize(upright.size());
            recomp::turn::TurnPixels(upright.data(), uw, uh, m_turn, m_letters.data());
        }
        return true;
    }
    // The layer: LettersWide() x LettersTall() pixels, as this picture's (nullptr: no words on it)
    const uint32_t *LettersLayer() const {
        return m_lettersShown ? m_letters.data() : nullptr;
    }
    int LettersWide() const {
        return m_layerW;
    }
    int LettersTall() const {
        return m_layerH;
    }
    // Whoever shows the layer has lost it: it is given again
    void LettersLost() {
        m_lettersStale = true;
        m_lettersKey = "\x01";
    }
    // The Overlay opacity the frame's writing is drawn with (a change draws it again)
    void Opacity(const OverlayOpacity &o) {
        m_opacity = o;
    }
    // A line of words in a box near the top, in the middle
    void Note(const char *words) {
        m_words += "N:";
        m_words += words;
        m_words += '\n';
        m_note = words;
    }
    // The stick and buttons held (machine/cv1000.h's kIn bits), in the bottom left corner
    void Inputs(uint32_t bits) {
        m_words += "I:" + std::to_string(bits & 0xFF) + "\n";
        m_inputs = bits & 0xFF;
        m_showInputs = true;
    }
    // A box over the picture (the hit boxes), in this picture's pixels: from x0, y0 up to x1, y1; filled with `fill`
    // (its alpha as how much shows) inside an outline of `edge` (none if its alpha is 0)
    void Mark(int x0, int y0, int x1, int y1, uint32_t fill, uint32_t edge) {
        m_marks.push_back({x0, y0, x1, y1, fill, edge});
        m_words += "M:" + std::to_string(x0) + "," + std::to_string(y0) + "," + std::to_string(x1) + "," + std::to_string(y1) + "," +
                   std::to_string(fill) + "\n";
    }
    // A triangle under the boxes (the ghost), in this picture's pixels: each in its color over those before it, none of it
    // blended, so that one of no color (0) opens what is under it
    struct Point {
        float x, y;
    };
    void Triangle(Point a, Point b, Point c, uint32_t color) {
        m_shapes.push_back({{a, b, c}, color});
    }
    // (after the last of them: whether they differ from the last frame's)
    void ShapesDone() {
        uint64_t hash = 0xCBF29CE484222325ull;
        for (const Shape &s : m_shapes) {
            for (const Point &c : s.at) {
                hash = (hash ^ static_cast<uint64_t>(static_cast<int64_t>(c.x * 4))) * 0x100000001B3ull;
                hash = (hash ^ static_cast<uint64_t>(static_cast<int64_t>(c.y * 4))) * 0x100000001B3ull;
            }
            hash = (hash ^ s.color) * 0x100000001B3ull;
        }
        m_words += "G:" + std::to_string(hash) + "\n";
    }
    // A picture under all the rest (Game::drawOver), of w x h pixels, already turned as the picture is: stretched over
    // the whole of this one, each pixel as it is (the Overlay opacity is not its)
    void Under(const std::vector<uint32_t> &picture, int w, int h) {
        m_under = picture;
        m_underW = w;
        m_underH = h;
        uint64_t hash = 0xCBF29CE484222325ull; // (FNV-1a: whether it differs from the last frame's)
        for (const uint32_t p : picture) {
            hash = (hash ^ p) * 0x100000001B3ull;
        }
        m_words += "U:" + std::to_string(hash) + "\n";
    }
    // A short line in the bottom right corner (the game's speed)
    void Corner(const char *words) {
        m_words += "C:";
        m_words += words;
        m_words += '\n';
        m_corner = words;
        m_showCorner = true;
    }
    // A line along the bottom, in the middle (the input lag readout), at the foot of the picture where the input
    // display and the corner leave it room, above them where they do not
    void Line(const char *words) {
        m_words += "L:";
        m_words += words;
        m_words += '\n';
        m_line = words;
        m_showLine = true;
    }
    // A replay's bar along the top: how much of it is behind (0 to 1), and where its stages begin
    void Bar(float done, const std::vector<float> &begun) {
        m_bar = done;
        m_barBegun = begun;
        m_words += "B:" + std::to_string(static_cast<int>(done * 2000));
        for (const float at : begun) {
            m_words += "," + std::to_string(static_cast<int>(at * 2000));
        }
        m_words += "\n";
    }
    // The Overlay text the frame's words are written in (a change draws them again)
    void Size(recomp::overlay::Size size) {
        m_size = size;
    }
    // How a line's words are sized (Text): as Overlay text has it; as large as fits (a match's code); or the letters a
    // game's own readouts are in, whose rows are set for them
    enum { kChosen, kLargest, kReadout };
    // Words anywhere (online play's names, ping, chat and notes): at x, y (fractions of the picture's width and height:
    // its left, middle or right at x as `align` is -1, 0 or 1; its top at y), in a colour (red in the low byte), on a
    // dark box
    void Text(float x, float y, int align, const std::string &words, uint32_t colour = 0xFFFFFFFFu, int size = kChosen) {
        if (words.empty()) {
            return;
        }
        m_texts.push_back({x, y, align, words, colour, size});
        m_words += "T:" + std::to_string(size) + "," + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(align) + "," + std::to_string(colour) + ":" + words + "\n";
    }
    // Something is written this frame
    bool Any() const {
        return !m_words.empty();
    }
    // What is written differs from the frame before: the picture is drawn again (call once, after the frame's writing)
    bool Changed() {
        const bool sameOpacity = m_opacity.panel == m_drawnOpacity.panel && m_opacity.ink == m_drawnOpacity.ink;
        if (m_words == m_wordsBefore && sameOpacity && m_size == m_drawnSize) {
            return false;
        }
        m_drawnOpacity = m_opacity;
        m_lettersStale = true;
        m_mergedFresh = false;
        m_drawnSize = m_size;
        m_apart = m_fontOn;
        Draw(!m_apart);
        return true;
    }
    // What is written this frame without the marks and the note (the scene export's readout layer, port/scene.h: the
    // note is what the port says, as "SCENE SAVED"), drawn again into `out`, this picture's size, see-through where
    // nothing is written. The picture itself is left as it is.
    void WordsPicture(std::vector<uint32_t> &out) {
        out.assign(pixels.size(), 0);
        std::vector<MarkBox> marks;
        marks.swap(m_marks);
        std::vector<Shape> shapes;
        shapes.swap(m_shapes);
        std::string note;
        note.swap(m_note);
        DrawInto(out);
        marks.swap(m_marks);
        shapes.swap(m_shapes);
        note.swap(m_note);
    }
    // Blended into a picture of the same size (the software path)
    void Over(uint32_t *picture) {
        if (m_apart && !m_mergedFresh) {
            DrawInto(m_merged);
            m_mergedFresh = true;
        }
        const std::vector<uint32_t> &from = m_apart ? m_merged : pixels;
        for (size_t i = 0; i < from.size(); i++) {
            const uint32_t o = from[i], a = o >> 24;
            if (!a) {
                continue;
            }
            const uint32_t p = picture[i];
            const uint32_t r = ((p & 0xFF) * (255 - a) + (o & 0xFF) * a) / 255;
            const uint32_t g = (((p >> 8) & 0xFF) * (255 - a) + ((o >> 8) & 0xFF) * a) / 255;
            const uint32_t b = (((p >> 16) & 0xFF) * (255 - a) + ((o >> 16) & 0xFF) * a) / 255;
            picture[i] = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    }

private:
    // This picture as Draw makes it with everything on it, into `out`; the picture itself and the layer's words are left as they are
    void DrawInto(std::vector<uint32_t> &out) {
        out.assign(pixels.size(), 0);
        out.swap(pixels);
        const recomp::overlay::ScreenLetters::Kept kept = m_screen.Take();
        Draw(true);
        m_screen.Give(kept);
        out.swap(pixels);
        m_to = pixels.data();
    }
    // The picture drawn from the frame's writing. `merged`: the screen's letters, if those are chosen, on it as the rest (as large
    // as its own pixels allow), else kept in m_screen for the layer
    void Draw(bool merged) {
        std::fill(pixels.begin(), pixels.end(), 0u);
        m_screen.Begin(1, 1); // (none yet)
        if (m_words.empty()) {
            return;
        }
        m_to = pixels.data();
        m_toW = width;
        m_toH = height;
        for (const Shape &s : m_shapes) {
            Fill(s);
        }
        for (const MarkBox &m : m_marks) {
            Box(m.x0, m.y0, m.x1 - m.x0, m.y1 - m.y0, Faded(m.fill, m_opacity.ink, 232, 254));
            if (m.edge >> 24) {
                const int t = 2; // (the outline's thickness)
                Box(m.x0 - t, m.y0 - t, m.x1 - m.x0 + 2 * t, t, m.edge);
                Box(m.x0 - t, m.y1, m.x1 - m.x0 + 2 * t, t, m.edge);
                Box(m.x0 - t, m.y0, t, m.y1 - m.y0, m.edge);
                Box(m.x1, m.y0, t, m.y1 - m.y0, m.edge);
            }
        }
        if (m_turn == 0) {
            WordsIn(width, height, merged);
            FadePixels(pixels, m_opacity, false);
            PutUnder();
            return;
        }
        // (turned: the words drawn upright on a picture of the turned screen's shape, then turned onto this one over
        // the marks)
        int uw = 0, uh = 0;
        recomp::turn::TurnedSize(m_turn, width, height, uw, uh);
        m_upright.assign(static_cast<size_t>(uw) * uh, 0);
        m_to = m_upright.data();
        m_toW = uw;
        m_toH = uh;
        WordsIn(uw, uh, merged);
        m_turned.resize(pixels.size());
        recomp::turn::TurnPixels(m_upright.data(), uw, uh, m_turn, m_turned.data());
        for (size_t i = 0; i < pixels.size(); i++) {
            if (m_turned[i] >> 24) {
                pixels[i] = m_turned[i];
            }
        }
        m_to = pixels.data();
        m_toW = width;
        m_toH = height;
        FadePixels(pixels, m_opacity, false);
        PutUnder();
    }
    // The words, measured in the letters they are written in
    void WordsIn(int w, int h, bool merged) {
        m_writing = !m_fontOn ? nullptr : merged ? &m_own : &m_screen;
        if (m_writing) {
            m_writing->Begin(w / kScale, h / kScale);
        }
        recomp::overlay::g_layer = m_writing;
        Words(w, h);
        recomp::overlay::g_layer = nullptr;
        if (merged) {
            PaintMerged(w, h);
        }
    }
    void PaintMerged(int w, int h) {
        if (m_writing == &m_own) {
            m_own.Paint(m_to, w, h);
            m_own.Begin(w / kScale, h / kScale);
        }
    }
    // Under's picture where nothing is written, and through what is see-through
    void PutUnder() {
        if (m_under.empty()) {
            return;
        }
        for (int y = 0; y < height; y++) {
            const uint32_t *from = &m_under[static_cast<size_t>(y * m_underH / height) * m_underW];
            uint32_t *to = &pixels[static_cast<size_t>(y) * width];
            for (int x = 0; x < width; x++) {
                const uint32_t under = from[x * m_underW / width], ua = under >> 24, over = to[x], oa = over >> 24;
                if (!ua || oa == 255) {
                    continue;
                }
                if (!oa) {
                    to[x] = under;
                    continue;
                }
                const uint32_t shows = ua * (255 - oa) / 255, a = oa + shows;
                uint32_t out = a << 24;
                for (int c = 0; c < 24; c += 8) {
                    out |= (((over >> c) & 0xFF) * oa + ((under >> c) & 0xFF) * shows) / a << c;
                }
                to[x] = out;
            }
        }
    }
    // The words (all but the marks) on the picture m_to is (width x height: this one's, or the turned screen's)
    void Words(int width, int height) {
        const recomp::text::Canvas canvas{m_to, width, height};
        if (m_bar >= 0) {
            const int x = width / 24, w = width - 2 * x, y = height / 48, h = std::max(height / 120, 4);
            Box(x - 2, y - 2, w + 4, h + 4, 0xC0000000u);
            Box(x, y, w, h, 0xFF605048u);
            Box(x, y, static_cast<int>(static_cast<float>(w) * m_bar), h, 0xFFFFD278u);
            for (const float at : m_barBegun) {
                Box(x + static_cast<int>(static_cast<float>(w - 3) * at), y - h / 2, 3, 2 * h, 0xFFFFFFFFu);
            }
        }
        if (!m_note.empty() && m_words.find("N:") != std::string::npos) {
            // (a long one, a shader's error say, in lines across the picture)
            const float dot = Dot(), most = static_cast<float>(width) - 48;
            const bool one = WordsWidth(m_note, dot) <= most; // (else the menu's letters, which break into lines)
            const float w = one ? WordsWidth(m_note, dot) : most;
            const int lines = one ? 1 : recomp::text::TextLines(m_note.c_str(), dot, most);
            const float x = (width - w) / 2, y = height * 0.12f;
            Plate(static_cast<int>(x - 8), static_cast<int>(y - 6), static_cast<int>(w + 16),
                static_cast<int>((lines - 1) * recomp::text::kLineHeight * dot + 8 * dot + 12), PlateAlpha(0xC0000000u, m_opacity));
            if (one) {
                WordsAt(canvas, x, y, dot, {255, 255, 255, 255}, m_note);
            } else {
                Box(static_cast<int>(x - 8), static_cast<int>(y - 6), static_cast<int>(w + 16),
                    static_cast<int>((lines - 1) * recomp::text::kLineHeight * dot + 8 * dot + 12), PlateAlpha(0xC0000000u, m_opacity));
                canvas.Text(x, y, dot, most, {255, 255, 255, 255}, m_note.c_str());
            }
        }
        // (in order, each clear of the bottom's readouts and of those before it: moved up in the lower half of the picture,
        // down in the upper, where the size chosen makes them meet)
        struct Room {
            float x0, y0, x1, y1;
        };
        std::vector<Room> placed, taken; // (taken: those along the bottom, for the line below)
        if (m_showInputs) {
            taken.push_back({8, static_cast<float>(InputsTop(height)) - 6, static_cast<float>(14 + 7 * (kCell + kCellGap) + 10),
                             static_cast<float>(height)});
        }
        if (m_showCorner) {
            const Letters l = LettersFor(m_corner, 0, width);
            const float x = width - l.width - 14, y = height - l.height - 14;
            Plate(static_cast<int>(x - 6), static_cast<int>(y - 5), static_cast<int>(l.width + 12), static_cast<int>(l.height + 10), PlateAlpha(0x90000000u, m_opacity));
            Put(canvas, l, x, y, {255, 255, 255, 255}, m_corner);
            taken.push_back({x - 6, y - 5, static_cast<float>(width), static_cast<float>(height)});
        }
        placed = taken;
        for (const TextAt &t : m_texts) {
            const Letters l = LettersFor(t.words, t.size, width);
            const float w = l.width, h = l.height;
            float x = t.x * width - (t.align == 0 ? w / 2 : t.align > 0 ? w : 0);
            x = std::max(8.0f, std::min(x, width - w - 8.0f));
            float y = std::max(6.0f, std::min(t.y * height, height - h - 6.0f));
            for (size_t tries = 0; tries <= placed.size(); tries++) {
                const auto met = std::find_if(placed.begin(), placed.end(), [&](const Room &r) {
                    return r.x0 < x + w + 6 && r.x1 > x - 6 && r.y0 < y + h + 5 && r.y1 > y - 5;
                });
                if (met == placed.end()) {
                    break;
                }
                y = t.y > 0.6f ? met->y0 - h - 6 : met->y1 + 6;
            }
            const Room room{x - 6, y - 5, x + w + 6, y + h + 5};
            placed.push_back(room);
            if (t.y > 0.85f) {
                taken.push_back({room.x0, room.y0, room.x1, static_cast<float>(height)});
            }
            Plate(static_cast<int>(x - 6), static_cast<int>(y - 5), static_cast<int>(w + 12), static_cast<int>(h + 10), PlateAlpha(0xA0000000u, m_opacity));
            Put(canvas, l, x, y, {static_cast<uint8_t>(t.colour), static_cast<uint8_t>(t.colour >> 8), static_cast<uint8_t>(t.colour >> 16), 255}, t.words);
        }
        if (m_showLine) {
            // (at the foot of the picture, on the corner's line, clear of the game's play; moved over in the room
            // between the input display and the corner, or above whichever of those, or words along the bottom, it
            // would cover)
            const Letters l = LettersFor(m_line, 0, width);
            const float w = l.width, h = l.height + 10;
            // (the room on the line at y: from left to right, the boxes there; the line centred in it if it can be)
            float y = height - l.height - 14, x = (width - w) / 2;
            for (int tries = 0; tries < 4; tries++) {
                float left = 8, right = static_cast<float>(width) - 8, top = y - 5;
                bool clear = true;
                for (const Room &r : taken) {
                    if (r.y1 <= y - 5 || r.y0 >= y - 5 + h) {
                        continue;
                    }
                    if (r.x0 + r.x1 < width) {
                        left = std::max(left, r.x1 + 4); // (one in the left half: the room begins after it)
                    } else {
                        right = std::min(right, r.x0 - 4);
                    }
                    top = std::min(top, r.y0);
                }
                if (right - left >= w + 12) {
                    x = std::clamp((width - w) / 2, left + 6, right - 6 - w);
                } else {
                    clear = false;
                }
                // (a box in the middle, words along the bottom, is in the way too)
                for (const Room &r : taken) {
                    if (clear && !(r.y1 <= y - 5 || r.y0 >= y - 5 + h) && r.x0 < x + w + 6 && r.x1 > x - 6) {
                        clear = false;
                    }
                }
                if (clear) {
                    break;
                }
                y = top - h - 4 + 5; // (above the highest in the way)
                x = (width - w) / 2;
            }
            Plate(static_cast<int>(x - 6), static_cast<int>(y - 5), static_cast<int>(w + 12), static_cast<int>(h), PlateAlpha(0x90000000u, m_opacity));
            Put(canvas, l, x, y, {255, 255, 255, 255}, m_line);
        }
        if (m_showInputs) {
            // (the stick as a 3 x 3 grid with the way it leans lit, then the four buttons)
            const int cell = kCell, gap = kCellGap, x0 = 14, y0 = InputsTop(height);
            Box(x0 - 6, y0 - 6, 7 * (cell + gap) + 16, 3 * (cell + gap) + 9, PlateAlpha(0x90000000u, m_opacity));
            const int sx = (m_inputs & 0x08 ? 1 : 0) - (m_inputs & 0x04 ? 1 : 0), sy = (m_inputs & 0x02 ? 1 : 0) - (m_inputs & 0x01 ? 1 : 0);
            for (int gy = -1; gy <= 1; gy++) {
                for (int gx = -1; gx <= 1; gx++) {
                    const bool lit = gx == sx && gy == sy;
                    Box(x0 + (gx + 1) * (cell + gap), y0 + (gy + 1) * (cell + gap), cell, cell, lit ? 0xFF40E0FFu : PlateAlpha(0xA0404040u, m_opacity));
                }
            }
            for (int b = 0; b < 4; b++) {
                const bool held = m_inputs & (0x10u << b);
                const int bx = x0 + 3 * (cell + gap) + 8 + b * (cell + gap), by = y0 + (cell + gap);
                Box(bx, by, cell, cell, held ? 0xFF60FF60u : PlateAlpha(0xA0404040u, m_opacity));
                const char digit[2] = {static_cast<char>('1' + b), 0};
                WordsAt(canvas, static_cast<float>(bx + 5), static_cast<float>(by - cell + 2), 2, {220, 220, 220, 255}, digit);
            }
        }
    }

    // (the input display's: its squares and the gap between, and its top on a picture `height` tall)
    static constexpr int kCell = 20, kCellGap = 4;
    static int InputsTop(int height) {
        return height - 12 - 3 * (kCell + kCellGap);
    }

    // A box behind words (none behind the screen's letters: Plates)
    void Plate(int x, int y, int w, int h, uint32_t colour) {
        if (Plates(m_opacity)) {
            Box(x, y, w, h, colour);
        }
    }
    struct MarkBox {
        int x0, y0, x1, y1;
        uint32_t fill, edge;
    };
    std::vector<MarkBox> m_marks;
    struct Shape {
        Point at[3];
        uint32_t color;
    };
    std::vector<Shape> m_shapes;
    // (each row's pixels whose middles are in it)
    void Fill(const Shape &s) {
        const float top = std::min({s.at[0].y, s.at[1].y, s.at[2].y}), end = std::max({s.at[0].y, s.at[1].y, s.at[2].y});
        for (int y = std::max(static_cast<int>(std::ceil(top - 0.5f)), 0); y < m_toH && static_cast<float>(y) + 0.5f < end; y++) {
            const float at = static_cast<float>(y) + 0.5f;
            float from = 1e9f, to = -1e9f;
            for (int i = 0; i < 3; i++) {
                const Point &a = s.at[i], &b = s.at[(i + 1) % 3];
                if ((a.y <= at) == (b.y <= at)) {
                    continue;
                }
                const float x = a.x + (b.x - a.x) * (at - a.y) / (b.y - a.y);
                from = std::min(from, x);
                to = std::max(to, x);
            }
            const int x0 = std::max(static_cast<int>(std::ceil(from - 0.5f)), 0), x1 = std::min(static_cast<int>(std::ceil(to - 0.5f)), m_toW);
            if (x0 < x1) {
                std::fill_n(m_to + static_cast<size_t>(y) * m_toW + x0, x1 - x0, s.color);
            }
        }
    }
    std::vector<uint32_t> m_under; // (Under's: empty, none)
    int m_underW = 0, m_underH = 0;
    struct TextAt {
        float x, y;
        int align;
        std::string words;
        uint32_t colour;
        int size;
    };
    std::vector<TextAt> m_texts;
    std::string m_words, m_wordsBefore, m_note;
    bool m_large = false;
    OverlayOpacity m_opacity = kOverlayOpacity[0], m_drawnOpacity = kOverlayOpacity[0];
    recomp::overlay::Size m_size = recomp::overlay::Size::Medium, m_drawnSize = recomp::overlay::Size::Medium;
    // A line's letters: recomp-common's overlay_text.h's, a dot of theirs a whole pixel of the board's (kScale), in the size
    // asked for or the largest under it that fits the picture; smaller dots only where the smallest is too wide
    struct Letters {
        bool plain; // (kReadout: the menu's font, Dot() a dot)
        recomp::overlay::Size size;
        int dot;
        float width, height;
    };
    Letters LettersFor(const std::string &words, int kind, int across) const {
        namespace overlay = recomp::overlay;
        if (kind == kReadout) {
            return {true, overlay::Size::Small, 0, WordsWidth(words, Dot()), 8 * Dot()};
        }
        int dot = kScale;
        const overlay::Size size = overlay::Fitting(words, kind == kLargest ? overlay::Size::ExtraLarge : m_size, (across - 16) / dot);
        while (!recomp::overlay::g_layer && dot > 1 && overlay::Width(words, size) * dot > across - 16) {
            dot--;
        }
        return {false, size, dot, static_cast<float>(overlay::Width(words, size) * dot), static_cast<float>(overlay::LineHeight(size) * dot)};
    }
    void Put(const recomp::text::Canvas &canvas, const Letters &l, float x, float y, recomp::text::Color colour, const std::string &words) const {
        if (l.plain) {
            WordsAt(canvas, x, y, Dot(), colour, words);
        } else {
            recomp::overlay::Draw(canvas, x, y, l.size, colour, words, l.dot);
        }
    }
    // Words in the size the readouts are laid out for: the menu's letters, `dot` a dot, or the screen's
    static float WordsWidth(const std::string &words, float dot) {
        return recomp::overlay::WordsWidth(words.c_str(), dot, kScale);
    }
    static void WordsAt(const recomp::text::Canvas &canvas, float x, float y, float dot, recomp::text::Color colour, const std::string &words) {
        recomp::overlay::Words(canvas, x, y, dot, colour, words.c_str(), kScale);
    }
    // (the screen's letters: the layer's, and this picture's own where they go on it; which the words are being written in)
    recomp::overlay::ScreenLetters m_screen, m_own, *m_writing = nullptr;
    bool m_fontOn = false, m_retro = true, m_apart = false; // (chosen and fitting; Retro; the frame's words on the layer)
    int m_layerW = 0, m_layerH = 0;
    std::vector<uint32_t> m_letters, m_lettersUpright, m_merged; // (the layer; upright, before its turn; Over's)
    bool m_lettersStale = false, m_lettersShown = false, m_mergedFresh = false;
    uint64_t m_lettersNext = 0;
    std::string m_lettersKey;
    float Dot() const {
        return m_large ? static_cast<float>(kScale) : 2.0f;
    }
    bool m_drawn = false, m_showInputs = false, m_showCorner = false, m_showLine = false;
    std::string m_corner, m_line;
    float m_bar = -1; // (under 0: none)
    std::vector<float> m_barBegun;
    uint32_t m_inputs = 0;
    int m_turn = 0;
    std::vector<uint32_t> m_upright, m_turned; // (the words upright, and turned: m_turn)
    uint32_t *m_to = nullptr;                  // (where Box draws, m_toW x m_toH)
    int m_toW = 0, m_toH = 0;
    void Box(int x, int y, int w, int h, uint32_t colour) {
        for (int py = std::max(y, 0); py < std::min(y + h, m_toH); py++) {
            for (int px = std::max(x, 0); px < std::min(x + w, m_toW); px++) {
                m_to[static_cast<size_t>(py) * m_toW + px] = colour;
            }
        }
    }
};

} // namespace port

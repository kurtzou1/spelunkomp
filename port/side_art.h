// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
//
// The feature "Side art": the game's own pictures (its title screen, a stage's card) in the space the picture leaves
// at its sides in a wide window, one each side, over a blurred, darkened copy of themselves that fills the side.
// Nothing is shipped: each picture is made from the player's own ROM set, by the game program run again unseen
// (--make-side-art FOLDER) through moments game.cfg names, each a frame of a run from the power on:
//
//   side_art_1 = Title | 2650 | 0 0 240 244      (its name, the frame, then the part kept: x y width height, in the
//                                                 picture as the player sees it, stood up; none: all of it)
//   side_art_4 = Stage 3 | 4830 | vram 4096 0 320 240   (or parts of VRAM as they are at that frame, x y width
//                                                 height, more joined by + with where each goes: "vram 3840 256 256 256
//                                                 0 0 + 4096 256 192 256 256 0": a bitmap the game draws, clean of what
//                                                 is drawn over it, stood up as the screen is. CV1000 only; the
//                                                 headless runner's --find-art finds them: port/art_finder.h)
//   side_art_6 = Stage 1 | 9000 | layers background 0 84 224 340
//                                                (or only some of the board's layers, as the scene export takes them
//                                                apart, joined by +, back to front as the board has them, over its
//                                                backdrop colour; then, as before, the part kept of the picture stood
//                                                up: an illustration clean of the HUD and sprites over it. PGM:
//                                                background, sprites-behind, sprites, text, a sprites layer with
//                                                ":N" only its sprites at least N pixels both ways and "!P,Q" those
//                                                of palettes P and Q left out; port/hw_pgm.h's LayerArt.
//                                                Seibu's V30 boards: the scene export's names, port/hw_seibuv30.h)
//   side_art_3 = Stage 2 | 4830 | 0 34 240 268 | start_stage=2
//                                                (then, if it needs them, the features of a run of its own, as
//                                                 side_art_features names them, and that run's controls, as
//                                                 side_art_press: none, side_art_press's. The moments that need the
//                                                 same are made in one run, and each set of them in a run of its own)
//   side_art_5 = Stage 2 b | 4900 | ...           (a second picture of stage 2, "Stage 2 c" a third: Follow the stage
//                                                 shows the first on the left and the second on the right; more
//                                                 than two, the right one moves on every 8 seconds)
//   side_art_2 = ...                              (up to 32: the first on the left, the second on the right)
//   side_art_features = start_stage=2             (the features the run has, as --features names them; free play always)
//   side_art_press = 3000:4:0x10 4100:2:0x10:2    (the controls held, as --press: FRAME:COUNT:BITS[:PLAYER]; a
//                                                 FRAME:COUNT:BITS written s... is the switches', as --system;
//                                                 FRAME:COUNT:BITS:PLAYER:EVERY:UNTIL pressed again every EVERY
//                                                 frames up to frame UNTIL)
//
// The pictures go to the game's folder (side-art/: <name>.png, and side-art.txt, which says which game.cfg's moments
// they were made for and each one's pixel shape). A player's own left.png or right.png there is shown in that side's
// place instead of what was made, and split.png for Split. Shown one each side, or one split across both sides (its
// left half on the left), each fitted whole over a blurred copy of itself or made to fill its side. Drawn on the
// window's layer as the gadgets are (port/gadgets.h), with them over it where both are on (With; each picture fits
// below their panels, Frame), while the touch controls show nothing; never over the picture, never read by or
// written to the board.
//
// "Cover" shows the game's covers instead, the launcher's (recomp-common/game_covers.h: its arcade flyers, downloaded for
// the player, or the player's own): the one the Library shows, on both sides, or with "Two covers" the next one on the
// right. They are only read where they are. A game with no pictures made shows them too.
#pragma once

#include <SDL3/SDL.h>

#include "game_covers.h"
#include "png_write.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace port {

struct SideArtMoment {
    std::string name, file; // (file: the name made safe, "title.png")
    std::string features, press; // (its run's, beside side_art_features: the 4th and 5th fields)
    std::string Run() const { return features + "\n" + press; } // (moments with the same are made in one run)
    uint64_t frame = 0;
    int x = 0, y = 0, w = 0, h = 0; // (w 0: the whole picture)
    std::string vram;               // (else: parts of VRAM, as port/art_finder.h's ReadVramParts reads them)
    std::string layers;             // (or: only these of the board's layers, "background+text", Hw::LayerArt's)
};

struct SideArtPlan {
    std::vector<SideArtMoment> moments;
    std::string features, press;
    std::string Key() const { // (what the pictures were made from: they are made again when it changes)
        std::string key = "5|" + features + "|" + press;
        for (const SideArtMoment &m : moments) {
            key += "|" + m.name + ":" + std::to_string(m.frame) + ":" + std::to_string(m.x) + "," + std::to_string(m.y) + "," +
                   std::to_string(m.w) + "," + std::to_string(m.h) + (m.vram.empty() ? "" : "v" + m.vram) +
                   (m.layers.empty() ? "" : "l" + m.layers) + ":" + m.features + ":" + m.press;
        }
        return key;
    }
    // The runs the moments need, in the order of their first moments
    std::vector<std::string> Runs() const {
        std::vector<std::string> runs;
        for (const SideArtMoment &m : moments) {
            if (std::find(runs.begin(), runs.end(), m.Run()) == runs.end()) {
                runs.push_back(m.Run());
            }
        }
        return runs;
    }
};

// game.cfg's moments (none: the game has no side art yet)
inline SideArtPlan ReadSideArtPlan(const std::map<std::string, std::string> &config) {
    SideArtPlan plan;
    for (int i = 1; i <= 32; i++) {
        const auto it = config.find("side_art_" + std::to_string(i));
        if (it == config.end()) {
            continue;
        }
        SideArtMoment m;
        std::vector<std::string> fields;
        std::stringstream in(it->second);
        for (std::string f; std::getline(in, f, '|');) {
            const size_t a = f.find_first_not_of(" \t"), b = f.find_last_not_of(" \t");
            fields.push_back(a == std::string::npos ? std::string() : f.substr(a, b - a + 1));
        }
        if (fields.size() < 2 || fields[0].empty()) {
            continue;
        }
        m.name = fields[0];
        m.frame = strtoull(fields[1].c_str(), nullptr, 0);
        if (fields.size() > 2) {
            if (fields[2].rfind("vram", 0) == 0) {
                m.vram = fields[2].substr(4);
            } else if (fields[2].rfind("layers", 0) == 0) {
                // ("layers NAMES [X Y W H]": the names, then the part kept as for a whole picture)
                char names[256] = {};
                if (sscanf(fields[2].c_str() + 6, "%255s %d %d %d %d", names, &m.x, &m.y, &m.w, &m.h) >= 1) {
                    m.layers = names;
                }
            } else {
                sscanf(fields[2].c_str(), "%d %d %d %d", &m.x, &m.y, &m.w, &m.h);
            }
        }
        if (fields.size() > 3) {
            m.features = fields[3];
        }
        if (fields.size() > 4) {
            m.press = fields[4];
        }
        for (char c : m.name) {
            m.file += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : '-';
        }
        m.file += ".png";
        plan.moments.push_back(m);
    }
    if (const auto it = config.find("side_art_features"); it != config.end()) {
        plan.features = it->second;
    }
    if (const auto it = config.find("side_art_press"); it != config.end()) {
        plan.press = it->second;
    }
    for (SideArtMoment &m : plan.moments) {
        if (m.press.empty()) {
            m.press = plan.press;
        }
    }
    return plan;
}

inline std::filesystem::path SideArtPath(const std::string &folder) {
    return std::filesystem::path(std::u8string(folder.begin(), folder.end()));
}

// The player's own pictures as they are now (left.png, right.png, split.png: each one's time, or none), to see one
// put in the folder or changed after Show side art folder opened it, and show it at once
inline std::string OwnSideArtStamp(const std::string &folder) {
    std::string stamp;
    for (const char *name : {"left.png", "right.png", "split.png"}) {
        std::error_code e;
        const auto when = std::filesystem::last_write_time(SideArtPath(folder) / name, e);
        stamp += e ? std::string("-") : std::to_string(static_cast<long long>(when.time_since_epoch().count()));
        stamp += ' ';
    }
    return stamp;
}

// Whether the folder has pictures made for this plan (side-art.txt's first line its key)
inline bool SideArtMade(const std::string &folder, const SideArtPlan &plan) {
    std::ifstream in(SideArtPath(folder) / "side-art.txt");
    std::string key;
    return std::getline(in, key) && key == plan.Key();
}

// A moment's picture (the board's, as the player sees it: w x h, red in the low byte) cut to its part and written;
// `pixelAspect`: a pixel's width over its height as the screen shows it
inline bool SaveSideArt(const std::string &folder, const SideArtMoment &m, const std::vector<uint32_t> &picture, int w, int h) {
    int x0 = std::clamp(m.x, 0, w), y0 = std::clamp(m.y, 0, h);
    int cw = m.w > 0 ? std::min(m.w, w - x0) : w - x0, ch = m.h > 0 ? std::min(m.h, h - y0) : h - y0;
    if (cw <= 0 || ch <= 0 || picture.size() < static_cast<size_t>(w) * h) {
        return false;
    }
    std::vector<uint32_t> cut(static_cast<size_t>(cw) * ch);
    for (int y = 0; y < ch; y++) {
        for (int x = 0; x < cw; x++) {
            cut[static_cast<size_t>(y) * cw + x] = picture[static_cast<size_t>(y0 + y) * w + x0 + x] | 0xFF000000u;
        }
    }
    std::error_code e;
    std::filesystem::create_directories(SideArtPath(folder), e);
    const std::string path = (SideArtPath(folder) / m.file).string();
    return WritePng(path.c_str(), cut.data(), static_cast<uint32_t>(cw), static_cast<uint32_t>(ch));
}

// side-art.txt: the plan's key, then each picture and its pixel shape. Written after each run too (`done` false),
// "making" in the key's place, so that the game shows the pictures made so far (one not made yet reads as none) and
// makes them all again next time if it is stopped
inline void FinishSideArt(const std::string &folder, const SideArtPlan &plan, double pixelAspect, bool done = true) {
    std::ofstream out(SideArtPath(folder) / "side-art.txt");
    out << (done ? plan.Key() : std::string("making")) << "\n";
    for (const SideArtMoment &m : plan.moments) {
        out << m.file << " " << pixelAspect << "\n";
    }
}

// Export pictures (the Capture tab's): each picture made for the plan copied to `out` as "<game> <name>.png",
// a name that is a file name everywhere; the number copied, or -1 with none copied
inline int ExportSideArt(const std::string &folder, const SideArtPlan &plan, const std::string &out, const std::string &game) {
    std::error_code e;
    const std::filesystem::path to = SideArtPath(out);
    std::filesystem::create_directories(to, e);
    int copied = 0;
    for (const SideArtMoment &m : plan.moments) {
        std::string name;
        for (const char c : game + " " + m.name) { // (other marks left out: "Ketsui: Kizuna" as "Ketsui Kizuna")
            const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ' ';
            if (ok && !(c == ' ' && (name.empty() || name.back() == ' '))) {
                name += c;
            }
        }
        e.clear();
        std::filesystem::copy_file(SideArtPath(folder) / m.file, to / (name + ".png"), std::filesystem::copy_options::overwrite_existing, e);
        copied += e ? 0 : 1;
    }
    return copied ? copied : -1;
}

class SideArt {
public:
    std::vector<uint32_t> pixels; // red in the low byte, alpha in the high; width x height, stretched over the window
    int width = 0, height = 0;

    // How they are shown (the features: runtime/features.cpp): `split` one picture cut in two, its left half on the
    // left and its right half on the right, each against the game's picture (else one each side); `fill` each made as
    // large as fills its side, cut where it is larger (else all of it, as large as fits, over a blurred copy);
    // `picture` the made picture of that number for both sides (or split), or -1 the game's own order (the first on the
    // left, the second on the right; split: the first); with `follow` the stage's own picture (a moment named "Stage
    // N") for both sides while that stage is played (`stage`: the game's, 0 the first, -1 none played), the game's
    // order otherwise
    // (A stage with several pictures, "Stage N", "Stage N b", "Stage N c": the first on the left, the second on the
    // right; with more than two, the right one moves on to the next every 8 seconds (`seconds`: any steady clock). A
    // stage with one picture: that one on both sides.)
    // `cover`: 1 the game's cover on both sides, 2 its next on the right (0, or a game that has none: as without it)
    void Choose(bool split, bool fill, int picture, bool follow, int stage, double seconds = 0, int cover = 0) {
        int picked = picture; // (a made picture's place, or -1: the game's order)
        int pickedRight = -1; // (-1: the same as `picked`)
        if (follow) {
            picked = -1;
            if (stage >= 0) {
                std::vector<int> of; // (this stage's pictures, in game.cfg's order)
                for (size_t i = 0; i < m_stageOf.size(); i++) {
                    if (m_stageOf[i] == stage + 1 && i < m_made.size() && !m_made[i].pixels.empty()) {
                        of.push_back(static_cast<int>(i));
                    }
                }
                if (stage != m_followStage) {
                    m_followStage = stage;
                    m_followSince = seconds; // (the right side starts at the second picture)
                }
                if (!of.empty()) {
                    picked = of[0];
                    if (of.size() == 2) {
                        pickedRight = of[1];
                    } else if (of.size() > 2) {
                        const size_t turn = static_cast<size_t>(std::max(0.0, seconds - m_followSince) / 8.0);
                        pickedRight = of[1 + turn % (of.size() - 1)];
                    }
                }
            }
        } else {
            m_followStage = -1;
        }
        if (split != m_split || fill != m_fill || picked != m_picked || pickedRight != m_pickedRight || cover != m_cover) {
            m_split = split;
            m_fill = fill;
            m_picked = picked;
            m_pickedRight = pickedRight;
            m_cover = cover;
            m_shapeW = m_shapeH = -1;
        }
    }

    // The pictures in the folder: those made, in game.cfg's order, and the player's own (left.png, right.png,
    // split.png), and its covers (the first two); false: none
    bool Load(const std::string &folder) {
        m_made.clear();
        m_stageOf.clear();
        m_left = m_right = m_whole = Art{};
        m_covers.clear();
        for (const std::filesystem::path &file : recomp::covers::Given()) {
            Art a;
            if (m_covers.size() < 2 && Read(file, 1, a)) {
                m_covers.push_back(std::move(a));
            }
        }
        std::ifstream in(SideArtPath(folder) / "side-art.txt");
        std::string line;
        if (std::getline(in, line)) {
            while (std::getline(in, line)) {
                std::stringstream words(line);
                std::string file;
                double aspect = 1;
                if (words >> file >> aspect) {
                    // (kept in game.cfg's order even where one could not be read: the choices are by number)
                    Art a;
                    Read(SideArtPath(folder) / file, aspect, a);
                    m_made.push_back(std::move(a));
                    int stage = 0;
                    // ("stage-2.png", "stage-2-b.png": the stage's number, whatever follows it)
                    m_stageOf.push_back(sscanf(file.c_str(), "stage-%d", &stage) == 1 ? stage : 0);
                }
            }
        }
        Read(SideArtPath(folder) / "left.png", 1, m_left);
        Read(SideArtPath(folder) / "right.png", 1, m_right);
        Read(SideArtPath(folder) / "split.png", 1, m_whole);
        m_shapeW = m_shapeH = -1;
        return Any();
    }
    bool Any() const { return !m_made.empty() || !m_left.pixels.empty() || !m_right.pixels.empty() || !m_whole.pixels.empty() || HasCover(); }
    bool HasCover() const { return !m_covers.empty(); }
    void Clear() {
        m_made.clear();
        m_left = m_right = m_whole = Art{};
        m_covers.clear();
        Off();
    }
    // None drawn now: true if there were (the layer to be taken away)
    bool Off() {
        const bool was = !pixels.empty();
        pixels.clear();
        width = height = 0;
        m_shapeW = m_shapeH = -1;
        return was;
    }

    // The layer for a window of ow x oh pixels with the picture at `picture`: true if it is new (to be handed on);
    // nothing to show (no room, no pictures): pixels empty. `topLeft`, `topRight`: how far down the window (in its
    // pixels) the gadgets' panels reach on that side (port/gadgets.h; 0 none): each picture fits in the room below
    // them, its blurred copy still filling the side under the panels
    bool Frame(const SDL_FRect &picture, int ow, int oh, int topLeft = 0, int topRight = 0) {
        const int px0 = static_cast<int>(std::floor(picture.x)), px1 = static_cast<int>(std::ceil(picture.x + picture.w));
        if (ow == m_shapeW && oh == m_shapeH && px0 == m_px0 && px1 == m_px1 && topLeft == m_topLeft && topRight == m_topRight) {
            return false;
        }
        m_shapeW = ow;
        m_shapeH = oh;
        m_px0 = px0;
        m_px1 = px1;
        m_topLeft = topLeft;
        m_topRight = topRight;
        // (made at most about 1080 lines high, smoothed up to the window)
        const int s = std::max(1, (oh + 1079) / 1080);
        width = (ow + s - 1) / s;
        height = (oh + s - 1) / s;
        // (the room the gadgets leave, in the layer's pixels: a side with less than a third of its height left is
        // drawn whole as before, the panels over it)
        auto below = [&](int top) {
            const int t = (top + s - 1) / s;
            return t > 0 && height - t >= height / 3 ? t : 0;
        };
        const int tl = below(topLeft), tr = below(topRight);
        const int left = px0 / s, right = (px1 + s - 1) / s;
        const int least = std::max(8, height / 12); // (a side narrower than this: none there)
        const Art *picked = m_picked >= 0 && static_cast<size_t>(m_picked) < m_made.size() && !m_made[m_picked].pixels.empty()
                                ? &m_made[m_picked]
                                : nullptr;
        const Art *l = nullptr, *r = nullptr;
        // (the covers: chosen, or in place of the game's pictures where none is made)
        const Art *cover = m_covers.empty() ? nullptr : &m_covers.front(), *other = m_cover == 2 && cover ? &m_covers.back() : cover;
        const bool covers = cover && (m_cover || (!Made(0) && m_left.pixels.empty() && m_right.pixels.empty()));
        if (m_split) {
            l = r = !m_whole.pixels.empty() ? &m_whole : covers ? cover : picked ? picked : Made(0);
        } else {
            l = !m_left.pixels.empty() ? &m_left : covers ? cover : picked ? picked : Made(0);
            const Art *pr = m_pickedRight >= 0 ? Made(static_cast<size_t>(m_pickedRight)) : nullptr;
            r = !m_right.pixels.empty() ? &m_right : covers ? other : pr ? pr : picked ? picked : Made(1) ? Made(1) : l;
        }
        const bool drawLeft = l && left >= least, drawRight = r && width - right >= least;
        if (!drawLeft && !drawRight) {
            const bool was = !pixels.empty();
            pixels.clear();
            return was;
        }
        pixels.assign(static_cast<size_t>(width) * height, 0);
        if (m_split) {
            // (one picture across both sides, its halves against the game's picture: as large as both sides allow,
            // the narrower side's room deciding, so that the halves are the same size)
            // (and below the lower of the two sides' gadgets)
            const int room = std::min(drawLeft ? left : width - right, drawRight ? width - right : left);
            const int top = std::max(tl, tr);
            if (drawLeft) {
                Panel(*l, 0, left, 0.0, 0.5, +1, room, top);
            }
            if (drawRight) {
                Panel(*r, right, width, 0.5, 1.0, -1, room, top);
            }
        } else {
            if (drawLeft) {
                Panel(*l, 0, left, 0.0, 1.0, 0, left, tl);
            }
            if (drawRight) {
                Panel(*r, right, width, 0.0, 1.0, 0, width - right, tr);
            }
        }
        return true;
    }

    // The layer with another laid over it (the gadgets' panels: port/gadgets.h, `over` gw x gh, each of its pixels a
    // block of the window's, red in the low byte, alpha in the high), mixed by its alpha; none (empty): the layer as
    // it is. Made again only when the gadgets' picture or the art's has changed (Frame's true, or `changed`)
    const uint32_t *With(const std::vector<uint32_t> &over, int gw, int gh, bool changed) {
        if (over.empty() || gw <= 0 || gh <= 0 || pixels.empty()) {
            return pixels.data();
        }
        if (!changed && m_mixed.size() == pixels.size()) {
            return m_mixed.data();
        }
        m_mixed = pixels;
        // (each of the gadgets' pixels over the block of the layer's it covers: the same window pixels)
        std::vector<int> xs(static_cast<size_t>(gw) + 1), ys(static_cast<size_t>(gh) + 1);
        for (int x = 0; x <= gw; x++) {
            xs[x] = std::min(width, static_cast<int>(static_cast<long long>(x) * width / gw));
        }
        for (int y = 0; y <= gh; y++) {
            ys[y] = std::min(height, static_cast<int>(static_cast<long long>(y) * height / gh));
        }
        for (int gy = 0; gy < gh; gy++) {
            for (int gx = 0; gx < gw; gx++) {
                const uint32_t g = over[static_cast<size_t>(gy) * gw + gx];
                const uint32_t a = g >> 24;
                if (!a) {
                    continue;
                }
                for (int y = ys[gy]; y < ys[gy + 1]; y++) {
                    uint32_t *row = m_mixed.data() + static_cast<size_t>(y) * width;
                    for (int x = xs[gx]; x < xs[gx + 1]; x++) {
                        const uint32_t b = row[x], ba = b >> 24;
                        uint32_t out = 0;
                        for (int sh = 0; sh < 24; sh += 8) {
                            const uint32_t c = (((g >> sh) & 0xFF) * a + ((b >> sh) & 0xFF) * (255 - a)) / 255;
                            out |= c << sh;
                        }
                        // (where the art has nothing, the panel's own alpha; else solid)
                        row[x] = out | (std::max(a, ba) << 24);
                    }
                }
            }
        }
        return m_mixed.data();
    }

private:
    std::vector<uint32_t> m_mixed; // (With's)
    struct Art {
        std::vector<uint32_t> pixels;
        int w = 0, h = 0;
        double aspect = 1; // (a pixel's width over its height)
    };
    std::vector<Art> m_made;
    const Art *Made(size_t i) const { return i < m_made.size() && !m_made[i].pixels.empty() ? &m_made[i] : nullptr; }
    std::vector<int> m_stageOf; // (each made picture's stage, from its name "Stage N"; 0: none)
    Art m_left, m_right, m_whole; // (the player's own)
    int m_cover = 0; // (Choose's)
    std::vector<Art> m_covers;    // (the game's covers: the Library's, then the next, where there are two)
    bool m_split = false, m_fill = false;
    int m_picked = -1, m_pickedRight = -1, m_followStage = -1;
    double m_followSince = 0;
    int m_shapeW = -1, m_shapeH = -1, m_px0 = 0, m_px1 = 0, m_topLeft = 0, m_topRight = 0;

    static bool Read(const std::filesystem::path &path, double aspect, Art &art) {
        std::error_code e;
        if (!std::filesystem::is_regular_file(path, e)) {
            return false;
        }
        SDL_Surface *loaded = SDL_LoadPNG(path.string().c_str());
        if (!loaded) {
            return false;
        }
        SDL_Surface *rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ABGR8888); // (red in the low byte)
        SDL_DestroySurface(loaded);
        if (!rgba) {
            return false;
        }
        art.w = rgba->w;
        art.h = rgba->h;
        art.aspect = aspect > 0.1 && aspect < 10 ? aspect : 1;
        art.pixels.resize(static_cast<size_t>(art.w) * art.h);
        for (int y = 0; y < art.h; y++) {
            const auto *row = reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(rgba->pixels) + static_cast<size_t>(y) * rgba->pitch);
            std::copy(row, row + art.w, art.pixels.begin() + static_cast<std::ptrdiff_t>(y) * art.w);
        }
        SDL_DestroySurface(rgba);
        return art.w > 0 && art.h > 0;
    }

    // (a picture's colour at a place in it, 0 to 1 across and down, smoothed between its four nearest pixels)
    static uint32_t Sample(const Art &a, double u, double v) {
        const double fx = std::clamp(u * a.w - 0.5, 0.0, a.w - 1.0), fy = std::clamp(v * a.h - 0.5, 0.0, a.h - 1.0);
        const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
        const int x1 = std::min(x0 + 1, a.w - 1), y1 = std::min(y0 + 1, a.h - 1);
        const double tx = fx - x0, ty = fy - y0;
        const uint32_t c00 = a.pixels[static_cast<size_t>(y0) * a.w + x0], c10 = a.pixels[static_cast<size_t>(y0) * a.w + x1];
        const uint32_t c01 = a.pixels[static_cast<size_t>(y1) * a.w + x0], c11 = a.pixels[static_cast<size_t>(y1) * a.w + x1];
        uint32_t out = 0xFF000000u;
        for (int sh = 0; sh < 24; sh += 8) {
            const double top = ((c00 >> sh) & 0xFF) * (1 - tx) + ((c10 >> sh) & 0xFF) * tx;
            const double bottom = ((c01 >> sh) & 0xFF) * (1 - tx) + ((c11 >> sh) & 0xFF) * tx;
            out |= static_cast<uint32_t>(std::lround(top * (1 - ty) + bottom * ty)) << sh;
        }
        return out;
    }

    // One side, columns x0 to x1 of the layer, given the part u0 to u1 of the picture across (all of it, or a half
    // for split). Fit: first the part made small and large again (blurred), darkened, filling the side; then the part
    // whole, as large as fits (with a margin, none for split), centred, or against the game's picture (`toward`: +1 the
    // side's right edge, -1 its left). Fill: the part as large as fills the side, cut at the far edges. Its pixels
    // kept square-edged when it is made 2x or more and that is near the size wanted. `room`: the width the scale is
    // worked out for (split: the narrower side's, so that both halves are the same size). `top`: the rows at the top
    // the part keeps clear of (the gadgets' panels there); the blurred fill still covers them
    void Panel(const Art &art, int x0, int x1, double u0, double u1, int toward, int room, int top = 0) {
        const int pw = x1 - x0, ph = height, roomH = height - top;
        const double partW = art.w * art.aspect * (u1 - u0), partH = art.h; // (the part's shape as the screen shows it)
        // (the scale: fill the side, or fit in it)
        const int margin = m_fill || toward != 0 ? 0 : std::max(2, room / 16);
        const double want = m_fill ? std::max(room / partW, roomH / partH) : std::min((room - 2.0 * margin) / partW, (roomH - 2.0 * margin) / partH);
        if (want <= 0) {
            return;
        }
        // (one shown at half its size or less, a cover: made half as large first, as often as that takes, to be smooth)
        Art less;
        for (double s = want; s <= 0.5 && (less.pixels.empty() ? art.w > 1 && art.h > 1 : less.w > 1 && less.h > 1); s *= 2) {
            if (less.pixels.empty()) {
                less = art;
            }
            recomp::covers::Halve(less.pixels, less.w, less.h);
        }
        const Art &a = less.pixels.empty() ? art : less;
        const double whole = std::floor(want);
        const bool sharp = whole >= 2 && (m_fill ? want / (whole + 1) >= 0.8 : whole / want >= 0.8);
        const double scale = !sharp ? want : m_fill ? whole + 1 : whole;
        const int dw = static_cast<int>(std::lround(partW * scale)), dh = static_cast<int>(std::lround(partH * scale));
        const int dx = toward > 0 ? x1 - dw : toward < 0 ? x0 : x0 + (pw - dw) / 2, dy = top + (roomH - dh) / 2;
        if (dw < pw || dh < ph || top > 0) {
            // (the fill behind where the part does not cover the side: the part cut to the side's shape, 1/12 of its
            // size, smoothed up and darkened to 30%)
            Art small;
            const double cover = std::max(pw / partW, ph / partH);
            small.w = std::max(2, pw / 12);
            small.h = std::max(2, ph / 12);
            small.pixels.resize(static_cast<size_t>(small.w) * small.h);
            for (int y = 0; y < small.h; y++) {
                for (int x = 0; x < small.w; x++) {
                    const double sx = ((x + 0.5) / small.w * pw - pw / 2.0) / (partW * cover) + 0.5;
                    const double sy = ((y + 0.5) / small.h * ph - ph / 2.0) / (partH * cover) + 0.5;
                    uint32_t r = 0, g = 0, b = 0;
                    for (int k = 0; k < 9; k++) {
                        const double u = u0 + std::clamp(sx + ((k % 3) - 1) * 0.02, 0.0, 1.0) * (u1 - u0);
                        const uint32_t c = Sample(a, u, sy + ((k / 3) - 1) * 0.02);
                        r += c & 0xFF;
                        g += (c >> 8) & 0xFF;
                        b += (c >> 16) & 0xFF;
                    }
                    small.pixels[static_cast<size_t>(y) * small.w + x] = 0xFF000000u | (b / 9 * 3 / 10) << 16 | (g / 9 * 3 / 10) << 8 | (r / 9 * 3 / 10);
                }
            }
            for (int y = 0; y < ph; y++) {
                for (int x = 0; x < pw; x++) {
                    pixels[static_cast<size_t>(y) * width + x0 + x] = Sample(small, (x + 0.5) / pw, (y + 0.5) / ph);
                }
            }
        }
        // (the part, only where it is in the side)
        for (int y = std::max(top, dy); y < std::min(ph, dy + dh); y++) {
            for (int x = std::max(x0, dx); x < std::min(x1, dx + dw); x++) {
                const double u = u0 + (x - dx + 0.5) / dw * (u1 - u0), v = (y - dy + 0.5) / dh;
                uint32_t c;
                if (sharp) {
                    const int ax = std::min(a.w - 1, static_cast<int>(u * a.w)), ay = std::min(a.h - 1, static_cast<int>(v * a.h));
                    c = a.pixels[static_cast<size_t>(ay) * a.w + ax] | 0xFF000000u;
                } else {
                    c = Sample(a, u, v);
                }
                pixels[static_cast<size_t>(y) * width + x] = c;
            }
        }
    }
};

} // namespace port

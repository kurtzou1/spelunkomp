// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Arcade Laoban, Tommy McLeroy. Part of spelunkomp.
// The ghost chosen on the Replays page, over the game being played: which of its frames belongs to the player's is
// runtime/ghost.h's (GhostSync); here it is read from its file, told each frame, and drawn on the tools' picture
// (port/hud.h). It only reads the game. What it looks like is the Switch port's (nx/game_main.cpp's DrawGhost).
#pragma once

#include "ghost_files.h"
#include "ghost_keeper.h"
#include "hud.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace port {

class GhostShown {
public:
    enum Shows { ShipOnly, ShipAndPath, Everything };

    GhostShown() {
        int l = 18, r = 18, u = 18, d = 18;
        sscanf(spelunk::GameConfigValue("ship_size").c_str(), "%d %d %d %d", &l, &r, &u, &d);
        m_left = static_cast<float>(l), m_right = static_cast<float>(r), m_up = static_cast<float>(u), m_down = static_cast<float>(d);
    }
    bool On() const { return !m_ghost.frames.empty(); }
    void None() {
        m_sync.End();
        m_ghost.Clear();
        m_told = m_whyFor = 0;
        m_extras = {};
    }
    // The file's ghost; false: none there, or not this game's
    bool Choose(const std::string &path, const std::string &id) {
        None();
        std::vector<uint8_t> file;
        FILE *f = spelunk::OpenFile(path, "rb");
        if (!f) {
            return false;
        }
        uint8_t part[16384];
        for (size_t n; file.size() < (64u << 20) && (n = fread(part, 1, sizeof part, f)) > 0;) {
            file.insert(file.end(), part, part + n);
        }
        fclose(f);
        m_extras = ghost_files::TakeExtras(file);
        if (!UnpackGhost(id, file, m_ghost) || m_ghost.frames.empty()) {
            None();
            return false;
        }
        m_sync.Begin(m_ghost, spelunk::ThisGame().stageFollowed || spelunk::ThisGame().stagePicture);
        return true;
    }
    // A frame of the game's own, after GhostKeeper::Ran. What to tell the player of it, or ""
    const char *Ran(const GhostKeeper::Seen &seen, const GhostKeeper &keeper) {
        if (!On() || !seen.looked) {
            return "";
        }
        const bool flown = seen.ship.there != 0;
        if (flown && m_gone > 100 && seen.stage >= 0) {
            m_sync.Held();
        }
        m_gone = flown ? 0 : m_gone + 1;
        m_sync.Played(static_cast<int64_t>(seen.frame), seen.stage, seen.bodies, seen.mode, keeper.Since(), keeper.Entry(), m_gone, seen.place,
                      seen.timed ? seen.time : nullptr);
        m_frame = seen.frame;
        // (no ship of the player's for long: a continue asked for, or its ship being chosen. The ghost does not fly on alone)
        m_out = m_gone > 240 || (m_gone > 30 && seen.place != spelunk::GhostSync::kNoPlace) || (m_gone > 100 && seen.ship.ships == 0);
        return Tell(seen, keeper);
    }
    uint64_t Frame() const { return m_frame; }
    // Who played it, where its file says so, and the replay inside it (empty: none)
    const std::string &Player() const { return m_extras.player; }
    const std::vector<uint8_t> &Replay() const { return m_extras.replay; }
    size_t Frames() const { return m_ghost.frames.size(); }
    // The stages its run plays, in order: the `n`th's number (-1: none), and how many of its frames are run before the player
    // begins there, the ship flown in (a recording begun in the middle of a stage: 0, its beginning)
    int StageOf(int n) const {
        const int i = Start(n);
        return i < 0 ? -1 : m_ghost.starts[static_cast<size_t>(i)].stage & 255;
    }
    int64_t From(int n) const {
        const int i = Start(n);
        return i < 0 ? -1 : spelunk::GhostTrack::Midway(m_ghost.starts[static_cast<size_t>(i)]) ? 0 : static_cast<int64_t>(m_sync.From(static_cast<size_t>(i))) + 1;
    }
    bool Known() const { return m_sync.Known(); }
    int64_t At(int lead) const { return m_sync.At(lead); }

    // On the tools' picture. `lead`: the frame shown is so many after the last told; `put`: where a place of the board's picture is on
    // it; `scale`: its pixels to one of the board's; `rotate`: how the board's picture (`wide` x `high`)
    // is turned to stand upright; `boxes`: the
    // frame's (the player's ship: what is under it stays open)
    template <class Put>
    void Draw(Hud &hud, int lead, Shows shows, int rotate, int wide, int high, const std::vector<spelunk::HitBox> &boxes, uint64_t clock, Put put) const {
        if (!On() || !m_sync.Known() || m_out) {
            return;
        }
        const int64_t at = m_sync.At(lead);
        const spelunk::GhostTrack::Frame *f = m_sync.Now(lead);
        bool ship = f != nullptr;
        // (deep blue in a dark rim, to stand out from bright and dark scenes alike; a light in it swells and fades)
        const float beat = 0.5f - 0.5f * std::cos(static_cast<float>(clock % 72) / 72.0f * kTurn);
        const uint32_t rim = Color(6, 16, 48, 255), body = Color(24, 104, 220, 255), core = Color(255, 255, 255, 255);
        const uint32_t light = Color(Between(24, 150, beat), Between(104, 235, beat), Between(220, 255, beat), 255);
        const auto shape = [&](float x, float y, std::initializer_list<Hud::Point> from, uint32_t c) { // (threes)
            for (const Hud::Point *q = from.begin(); q + 2 < from.end(); q += 3) {
                hud.Triangle(put(x + q[0].x, y + q[0].y), put(x + q[1].x, y + q[1].y), put(x + q[2].x, y + q[2].y), c);
            }
        };
        const auto box = [&](float x0, float y0, float x1, float y1, uint32_t c) { shape(0, 0, {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y0}, {x1, y1}, {x0, y1}}, c); };
        const auto dot = [&](float x, float y, float d, uint32_t c) { shape(x, y, {{0, -d}, {d, 0}, {-d, 0}, {0, d}, {d, 0}, {-d, 0}}, c); };
        const spelunk::GhostTrack::Event *lost = nullptr;
        if (at >= 0 && at < static_cast<int64_t>(m_ghost.frames.size()) && shows != ShipOnly) {
            if (shows == Everything) { // (its shots, seen through: a dark edge, a blue heart)
                for (const auto &[more, c] : {std::pair{1.5f, Color(6, 16, 48, 80)}, {0.0f, Color(70, 160, 255, 70)}}) {
                    m_ghost.EachShot(static_cast<size_t>(at), [&, more = more, c = c](const spelunk::GhostBody &b) {
                        box(b.x0 - more, b.y0 - more, b.x1 + more, b.y1 + more, c);
                    });
                }
            }
            if (const auto *bomb = spelunk::GhostTrack::Last(m_ghost.bombed, at, 49)) { // (a bomb: a ring going out)
                const float t = static_cast<float>(at - bomb->at), reach = 12 + t * 2;
                const int left = static_cast<int>(255 - t * 5);
                Ring(shape, bomb->x, bomb->y, reach + 1.5f, 7, Color(6, 16, 48, left));
                Ring(shape, bomb->x, bomb->y, reach, 4, Color(70, 160, 255, left));
            }
            lost = spelunk::GhostTrack::Last(m_ghost.lost, at, 360);
            // (its way from here: the dots grow towards where it is going)
            for (const auto &[more, c] : {std::pair{1.3f, rim}, {0.0f, body}}) {
                for (int i = 3; i <= kPath; i += 3) {
                    if (const auto *g = m_sync.Now(lead + i)) {
                        dot(g->x, g->y, 1.2f + 1.6f * static_cast<float>(i) / kPath + more, c);
                    }
                }
            }
        }
        if (lost) { // (the next one blinks in for a second)
            int64_t in = at;
            while (in > static_cast<int64_t>(lost->at) && at - in < 60 && m_ghost.frames[static_cast<size_t>(in)].there) {
                in--;
            }
            ship = ship && !(in > static_cast<int64_t>(lost->at) && at - in < 60 && (at / 6) % 2);
        }
        if (ship) {
            // (pointing where the game's ships do: up, or to the right in a game wider than high, to the left as it is turned there)
            const bool tall = rotate % 180 ? wide > high : high > wide;
            const int way = ((rotate + (tall ? 90 : 0)) % 360 + 360) % 360; // (0: +x of the board's, 90: -y, 180: -x, 270: +y)
            const float turn = f->faces < 0 ? -1.0f : 1.0f;
            const float ax = (way == 0 ? 1.0f : way == 180 ? -1.0f : 0.0f) * turn, ay = (way == 90 ? -1.0f : way == 270 ? 1.0f : 0.0f) * turn;
            const auto one = [&](float dx, float dy, float s, uint32_t c) {
                const auto p = [&](float ahead, float side) { return Hud::Point{(ax * ahead - ay * side) * s, (ay * ahead + ax * side) * s}; };
                shape(f->x + dx, f->y + dy, {p(15, 0), p(-11, 13), p(-5, 0), p(15, 0), p(-11, -13), p(-5, 0)}, c);
            };
            for (int i = 0; i < 8; i++) {
                one(1.8f * std::cos(static_cast<float>(i) * kTurn / 8), 1.8f * std::sin(static_cast<float>(i) * kTurn / 8), 1, rim);
            }
            one(0, 0, 1, body);
            one(0, 0, 0.45f + 0.2f * beat, light);
            dot(f->x, f->y, 4, rim);
            dot(f->x, f->y, 3, core);
        }
        if (lost && at - lost->at < 90) { // (a ship lost: pieces flying off, then a cross for a moment)
            const float t = static_cast<float>(at - lost->at), x = lost->x, y = lost->y;
            for (int i = 0; i < 8 && t < 26; i++) {
                const float qx = x + std::cos(static_cast<float>(i) * kTurn / 8) * (4 + t * 1.3f), qy = y + std::sin(static_cast<float>(i) * kTurn / 8) * (4 + t * 1.3f);
                dot(qx, qy, 5.5f - t * 0.15f, rim);
                dot(qx, qy, 4 - t * 0.12f, light);
            }
            for (const auto &[e, k, c] : {std::tuple{7.5f, 3.0f, rim}, {7.0f, 1.7f, Color(255, 90, 90, 255)}}) {
                shape(x, y, {{-e - k, -e + k}, {-e + k, -e - k}, {e + k, e - k}, {-e - k, -e + k}, {e + k, e - k}, {e - k, e + k}}, c);
                shape(x, y, {{e - k, -e - k}, {e + k, -e + k}, {-e + k, e + k}, {e - k, -e - k}, {-e + k, e + k}, {-e - k, e - k}}, c);
            }
        }
        // (all of it is under the player's own ship: opened there, as large as the ship is drawn: between an oval and a box)
        for (const spelunk::HitBox &b : boxes) {
            if (b.kind != spelunk::HitBox::Ship) {
                continue;
            }
            const float x = (b.x0 + b.x1) / 2, y = (b.y0 + b.y1) / 2;
            const auto edge = [&](int k) {
                const float c = std::cos(static_cast<float>(k) * kTurn / 32), s = std::sin(static_cast<float>(k) * kTurn / 32);
                const float dx = std::copysign(std::pow(std::fabs(c), 0.6f), c), dy = std::copysign(std::pow(std::fabs(s), 0.6f), s);
                return Hud::Point{dx * (dx < 0 ? m_left : m_right), dy * (dy < 0 ? m_up : m_down)};
            };
            for (int i = 0; i < 32; i++) {
                shape(x, y, {{0, 0}, edge(i), edge(i + 1)}, 0);
            }
            break;
        }
        hud.ShapesDone();
    }

private:
    int Start(int n) const {
        int last = -1;
        for (size_t i = 0; i < m_ghost.starts.size(); i++) {
            if (m_ghost.Plays(i) && (last < 0 || m_ghost.starts[static_cast<size_t>(last)].stage != m_ghost.starts[i].stage)) {
                last = static_cast<int>(i);
                if (n-- == 0) {
                    return last;
                }
            }
        }
        return -1;
    }
    static constexpr float kTurn = 6.2831853f;
    static constexpr int kPath = 60; // (a second of its way ahead)
    static uint32_t Color(int r, int g, int b, int a) {
        return static_cast<uint32_t>(r) | static_cast<uint32_t>(g) << 8 | static_cast<uint32_t>(b) << 16 | static_cast<uint32_t>(a) << 24;
    }
    static int Between(int a, int b, float t) { return static_cast<int>(static_cast<float>(a) + static_cast<float>(b - a) * t); }
    template <class Shape>
    static void Ring(const Shape &shape, float x, float y, float r, float thick, uint32_t c) {
        const float in = std::max(r - thick, 0.0f);
        for (int i = 0; i < 24; i++) {
            const float a = static_cast<float>(i) * kTurn / 24, b = a + kTurn / 24;
            const Hud::Point q0{std::cos(a) * r, std::sin(a) * r}, q1{std::cos(b) * r, std::sin(b) * r}, q2{std::cos(b) * in, std::sin(b) * in}, q3{std::cos(a) * in, std::sin(a) * in};
            shape(x, y, {q0, q1, q2, q0, q2, q3}, c);
        }
    }
    // Once for each stage: why no ghost is there, or that it is back
    const char *Tell(const GhostKeeper::Seen &seen, const GhostKeeper &keeper) {
        using Why = spelunk::GhostSync::Why;
        if (seen.stage < 0) {
            m_whyFor = 0;
            return "";
        }
        const Why why = m_sync.Missing(seen.stage, seen.mode);
        m_whyFor = why == m_why ? m_whyFor + 1 : 1;
        m_why = why;
        if (m_whyFor < 90 || why == Why::NotFound) {
            return "";
        }
        if (why != Why::Shown && why != Why::Over && keeper.Entry() < 0 && keeper.Since() < spelunk::StageClock::kMostWait) {
            return ""; // (its mode and ship may be being chosen)
        }
        const int now = why == Why::Shown ? 0 : static_cast<int>(why) | seen.stage << 4;
        if (now == m_told) {
            return "";
        }
        m_told = now;
        return why == Why::Over ? "THE GHOST'S RUN ENDS HERE" : why == Why::NotThisStage ? "THE GHOST DID NOT PLAY THIS STAGE"
               : why == Why::OtherMode ? "THE GHOST PLAYED ANOTHER MODE" : "THE GHOST IS BACK";
    }

    spelunk::GhostTrack m_ghost;
    spelunk::GhostSync m_sync;
    ghost_files::Extras m_extras;
    uint64_t m_frame = 0;
    int m_gone = 0;
    bool m_out = false;
    spelunk::GhostSync::Why m_why = spelunk::GhostSync::Why::NotFound;
    int m_whyFor = 0, m_told = 0;
    float m_left, m_right, m_up, m_down; // (how far the player's ship reaches from the middle of its hit box: game.cfg's ship_size)
};

} // namespace port

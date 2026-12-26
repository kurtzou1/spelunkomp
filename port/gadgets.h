// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The feature "Gadgets": framed panels in the space the picture leaves at its sides in a wide window: the game's
// hidden counters as numbers, meters and a graph over time (the rank graph), the score each stage made, the controls
// held. Drawn on a picture of its own a whole fraction of the window's size (about 360 lines, so a dot is a few of the
// window's pixels and sharp, as the board's own picture is), laid over the whole window by whichever draws it, in the
// place of the touch controls' layer (port/touch.h: those and the gadgets want the same sides; the touch controls,
// while shown, come first). Only read from the board (runtime/game.h's Gadget), never written to it. Each gadget is a
// feature of its own (runtime/game.h's GadgetFeatures), on or off by itself.
#pragma once

#include "../recomp-common/frame_time.h"
#include "../recomp-common/text.h"
#include "hud.h"
#include "stage_bests.h"
#include "stage_scores.h"
#include "../runtime/game.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace port {

class Gadgets {
public:
    std::vector<uint32_t> pixels; // red in the low byte, alpha in the high; width x height, each dot `scale` window pixels
    int width = 0, height = 0, scale = 1;
    int bottom[2] = {0, 0}; // (how far down the window the panels reach on the left and the right, in its pixels; 0: none)

    // A frame presented, `ms` after the last one (0: not a frame to count, the pause, the menu, fast forward or a
    // stall of a second or more: the next starts afresh), `targetMs` the time the board gives a frame. The FPS
    // gadget's: the worst frame of each few shown is the graph's point, and a frame later than half again its time a
    // drop. (A frame Early frame started before its turn counts as shown at its turn, or the one after it, on the
    // board's clock, would look late: port/main.cpp.) It is the host's, wall-clock between presents: the game's own slowdown (the Speed gadget's) paces the
    // same and shows nothing here.
    // `workMs`: this machine's work on the frame, without its waits (port/host_time.h): the Frame time gadget's
    // (recomp-common/frame_time.h)
    void HostFrame(double ms, double targetMs, double fps, double workMs) {
        m_hostFps = fps;
        m_frameTime.Frame(workMs, targetMs, ms);
        if (ms <= 0 || ms >= 1000 || targetMs <= 0) {
            m_hostCount = 0;
            m_hostWorst = 0;
            return;
        }
        m_hostWorst = std::max(m_hostWorst, ms);
        if (++m_hostCount < kGraphEvery) {
            return;
        }
        m_fpsHistory.push_back(static_cast<float>(std::min(1.0, targetMs / m_hostWorst)));
        m_fpsDrops.push_back(m_hostWorst > targetMs * 1.5 ? 1 : 0);
        if (m_fpsHistory.size() > kGraphSamples) {
            m_fpsHistory.erase(m_fpsHistory.begin());
            m_fpsDrops.erase(m_fpsDrops.begin());
        }
        m_hostCount = 0;
        m_hostWorst = 0;
    }

    // This frame's panels, for a window of ow x oh pixels with the picture at `picture` (its pixels too). (Whether a
    // game is played is each gadget's own: its words empty, its level false, the score -1 otherwise.) `inputs`:
    // player 1's controls held (machine/cv1000.h's kIn bits). `speed`: the game's speed over the last second, as the
    // Speed readout has it (the share of the last 60 refreshes the board gave a new picture in, 0 to 100). `features`:
    // every feature's value (AllFeatures' order), for which gadgets are on; `opacity`: the Overlay opacity's; `helped`:
    // the game is not the player's alone just now (rewound, slowed, a replay's, a match's: port/main.cpp), so it does not
    // count towards the bests. `turn` is the menu orientation in clockwise degrees. True if the picture differs
    // from the last (to be handed on again); none to show: pixels empty. `scored`: the score and stage after the game's
    // own frame, where `board` is run-ahead's (null: read from `board`)
    bool Frame(const spelunk::Game &game, const spelunk::Board &board, uint32_t inputs, int speed, const SDL_FRect &picture, int ow,
               int oh, const std::vector<int> &features, const OverlayOpacity &opacity, int turn, bool helped = false, const StageScores::Reading *scored = nullptr) {
        m_words.clear();
        // (each gadget's feature: the game's own in their order, then the toolkit's by name)
        if (m_featureAt.empty()) {
            for (const spelunk::GadgetFeature &g : spelunk::GadgetFeatures()) {
                m_featureAt.push_back(spelunk::FeatureIndex(g.name));
            }
        }
        auto on = [&](const char *name) {
            const size_t at = spelunk::FeatureIndex(std::string(name));
            return at < features.size() && features[at] != 0;
        };
        auto ownOn = [&](size_t i) { return i < m_featureAt.size() && m_featureAt[i] < features.size() && features[m_featureAt[i]] != 0; };
        m_frame++;
        // (the layer's size: a whole fraction of the window, about 360 lines)
        // A wide picture filling the screen leaves less than a panel's width at that size (Deathsmiles on a 16:9 screen):
        // smaller dots then, as many as make a panel fit, on the sides' own room
        int s = std::max(1, (oh + 180) / 360);
        const float side = std::max(picture.x, ow - picture.x - picture.w); // (the window's pixels beside the picture)
        if (side / s - 2 * kMargin < kLeastWidth) {
            int smaller = s;
            while (smaller > 1 && side / smaller - 2 * kMargin < kGoodWidth) {
                smaller--;
            }
            s = side / smaller - 2 * kMargin >= kLeastWidth ? smaller : s;
        }
        const int lw = (ow + s - 1) / s, lh = (oh + s - 1) / s;
        const int px0 = static_cast<int>(std::floor(picture.x / s)), px1 = static_cast<int>(std::ceil((picture.x + picture.w) / s));
        const int leftRoom = px0 - 2 * kMargin, rightRoom = lw - px1 - 2 * kMargin;
        const int leftW = std::min(kMostWidth, leftRoom), rightW = std::min(kMostWidth, rightRoom);
        // On a monitor on its side the two strips run across the top and bottom. Divide each into columns
        // wide enough for a score, stacking short panels within each column when there is room.
        const bool quarter = turn == 90 || turn == 270;
        const int columns = std::max(1, (lh - 2 * kMargin + kGap) / (kGoodWidth + kGap));
        const int columnW = std::min(kMostWidth, (lh - 2 * kMargin + kGap) / columns - kGap);
        const bool left = quarter ? columnW >= kLeastWidth && leftRoom > 0 : leftW >= kLeastWidth;
        const bool right = quarter ? columnW >= kLeastWidth && rightRoom > 0 : rightW >= kLeastWidth;

        // (what each gadget shows now: kept, for the graphs and the score by stage, whether or not there is room)
        m_items.clear();
        TakeScores(game, scored ? *scored : ReadScores(game, board), helped);
        m_history.resize(game.gadgets.size());
        for (size_t i = 0; i < game.gadgets.size(); i++) {
            const spelunk::Gadget &g = game.gadgets[i];
            Item item;
            item.title = g.title;
            item.kind = g.kind;
            item.colour = g.colour;
            item.right = g.right;
            item.history = &m_history[i];
            if (g.words) {
                item.words = g.words(board);
            }
            if (g.kind == spelunk::Gadget::Kind::Words) {
                if (item.words.empty()) {
                    continue;
                }
            } else {
                int value = 0, most = 0;
                if (!g.level || !g.level(board, value, most) || most <= 0) {
                    m_history[i].clear();
                    continue;
                }
                item.value = std::clamp(value, 0, most);
                item.most = most;
                if (g.kind == spelunk::Gadget::Kind::Graph && m_frame % kGraphEvery == 0) {
                    std::vector<float> &h = m_history[i];
                    h.push_back(static_cast<float>(item.value) / most);
                    if (h.size() > kGraphSamples) {
                        h.erase(h.begin(), h.begin() + static_cast<long>(h.size() - kGraphSamples));
                    }
                }
                if (item.words.empty()) {
                    item.words = std::to_string(item.value) + " / " + std::to_string(most);
                }
            }
            // (off: not shown, its graph kept going for when it is on again)
            if (ownOn(i)) {
                m_items.push_back(std::move(item));
            }
        }
        // (the game's scoring readouts, the feature "readouts"'s counters, as one panel: for a game with no gadgets of
        // its own, whose gadgets show the same)
        if (game.gadgets.empty() && on("gadget_counters")) {
            std::string lines;
            for (const spelunk::Readout &r : game.readouts) {
                if (const std::string value = r.value(board); !value.empty()) {
                    lines += (lines.empty() ? "" : "\n") + std::string(r.name) + " " + value;
                }
            }
            if (!lines.empty()) {
                Item item;
                item.title = "COUNTERS";
                item.words = lines;
                m_items.push_back(std::move(item));
            }
        }
        if (!m_scoreRows.empty() && on("gadget_score_by_stage")) {
            Item item;
            item.title = "SCORE BY STAGE";
            item.kind = kScoreRows;
            for (const Row &row : m_scoreRows) {
                item.words += row.left + "\t" + row.right + "\t" + std::to_string(row.colour) + "\n";
            }
            item.right = true;
            m_items.push_back(std::move(item));
        }
        {
            // (the game's speed, as a graph: where it slows down)
            Item item;
            item.title = "SPEED";
            item.kind = spelunk::Gadget::Kind::Graph;
            item.value = std::clamp(speed, 0, 100);
            item.most = 100;
            item.words = std::to_string(item.value) + "%";
            item.colour = 0xFF40FF80u;
            item.right = true;
            if (m_frame % kGraphEvery == 0) {
                m_speedHistory.push_back(item.value / 100.0f);
                if (m_speedHistory.size() > kGraphSamples) {
                    m_speedHistory.erase(m_speedHistory.begin(), m_speedHistory.begin() + static_cast<long>(m_speedHistory.size() - kGraphSamples));
                }
            }
            item.history = &m_speedHistory;
            if (on("gadget_speed")) {
                m_items.push_back(std::move(item));
            }
        }
        {
            // (the host's frame rate, as a graph: where this machine drops frames, a red bar for each)
            Item item;
            item.title = "FPS";
            item.kind = spelunk::Gadget::Kind::Graph;
            item.value = static_cast<int>(std::lround(std::clamp(m_hostFps, 0.0, 999.0)));
            item.most = std::max(item.value, 1);
            item.words = std::to_string(item.value) + " FPS";
            item.colour = 0xFFFFB040u;
            item.right = true;
            item.history = &m_fpsHistory;
            item.drops = &m_fpsDrops;
            if (on("gadget_fps")) {
                m_items.push_back(std::move(item));
            }
        }
        if (on("gadget_frame_time")) {
            // (the time this machine takes on each frame, against the board's: how near it is to dropping frames)
            Item item;
            item.title = "FRAME TIME";
            item.kind = kFrameTime;
            item.words = std::to_string(m_frameTime.Made()); // (another bar: drawn again)
            item.right = true;
            m_items.push_back(std::move(item));
        }
        if (on("gadget_controls")) {
            Item item;
            item.title = "CONTROLS";
            item.kind = kControls;
            item.value = static_cast<int>(inputs & 0xFF);
            item.right = true;
            m_items.push_back(std::move(item));
        }

        // (the signature of what is drawn: the same as the last frame's, nothing drawn again)
        m_words = std::to_string(turn) + ":" + std::to_string(s) + ":" + std::to_string(lw) + "x" + std::to_string(lh) + "@" +
                  std::to_string(px0) + "," + std::to_string(px1) + (left ? "L" : "") + (right ? "R" : "") + "/" +
                  std::to_string(opacity.panel) + "," + std::to_string(opacity.ink) + "\n";
        if (left || right) {
            for (const Item &item : m_items) {
                m_words += item.title + "|" + std::to_string(static_cast<int>(item.kind)) + "|" + item.words + "|" + std::to_string(item.value) +
                           "/" + std::to_string(item.most) + "|" + std::to_string(item.history ? item.history->size() : 0) + "|" +
                           std::to_string(item.history && !item.history->empty() ? item.history->back() : 0.0f) +
                           (item.drops && !item.drops->empty() ? (*item.drops)[item.drops->size() - 1] ? "!" : "." : "") + "\n";
            }
        }
        if (m_words == m_wordsBefore) {
            return false;
        }
        m_wordsBefore = m_words;
        if ((!left && !right) || m_items.empty()) {
            const bool had = !pixels.empty();
            pixels.clear();
            width = height = 0;
            bottom[0] = bottom[1] = 0;
            return had;
        }
        recomp::turn::TurnedSize(turn, lw, lh, width, height);
        scale = s;
        pixels.assign(static_cast<size_t>(lw) * lh, 0u);
        // (a side too narrow: its gadgets go to the other)
        int y[2] = {kMargin, kMargin};
        int column[2] = {};
        bottom[0] = bottom[1] = 0;
        for (const Item &item : m_items) {
            const int side = (item.right && right) || !left ? 1 : 0;
            // (no room left on its side: the other side's, if it has some)
            for (const int at : {side, 1 - side}) {
                if (!(at ? right : left)) {
                    continue;
                }
                // Draw upright, keeping track of the occupied part of each physical strip for side art.
                const int room = at ? rightRoom : leftRoom;
                const int w = quarter ? columnW : (at ? rightW : leftW);
                // A right strip becomes the top at 90 degrees, a left strip at 270.
                const int top = quarter && (turn == 90 ? at == 0 : at == 1) ? height - room - 2 * kMargin : 0;
                const int limit = quarter ? top + room + kMargin : lh;
                auto draw = [&](int col, int offset) {
                    int x = at ? px1 + kMargin : px0 - kMargin - w;
                    if (quarter) {
                        x = kMargin + col * (w + kGap);
                    }
                    // Pack from the window's top edge even when it is the player's right or bottom edge.
                    if (turn == 180 || turn == 270) {
                        x = width - x - w;
                    }
                    return Draw(item, x, top + offset, w, limit, turn == 180);
                };
                int h = draw(column[at], y[at]);
                if (!h && quarter && y[at] > kMargin && column[at] + 1 < columns) {
                    h = draw(column[at] + 1, kMargin);
                    if (h) {
                        column[at]++;
                        y[at] = kMargin;
                    }
                }
                if (h) {
                    y[at] += h + kGap;
                    const int end = quarter ? kMargin + column[at] * (w + kGap) + w + kMargin : y[at] - kGap + kMargin;
                    bottom[at] = end * s;
                    break;
                }
            }
        }
        if (turn) {
            m_turned.resize(pixels.size());
            recomp::turn::TurnPixels(pixels.data(), width, height, turn, m_turned.data());
            pixels.swap(m_turned);
            width = lw;
            height = lh;
        }
        // (the panels as solid as the Overlay opacity has them: Soft as they were drawn)
        FadePixels(pixels, opacity, true);
        return true;
    }
    // The score and the stage as the board is now, for Frame's `scored`
    static StageScores::Reading ReadScores(const spelunk::Game &game, const spelunk::Board &board, bool corrected = false) {
        StageScores::Reading r;
        r.frame = board.frame;
        r.corrected = corrected;
        if (game.score && game.stage) {
            r.score = game.score(board);
            r.stage = game.stage(board);
            r.held = game.stagePaying && game.stagePaying(board);
            r.mode = game.mode ? std::max(game.mode(board), 0) : 0;
        }
        return r;
    }
    // The score by stage, kept with a moment of the game's that can be gone back to (the practice point, a save state
    // made in this run) and put back with it; ScoresLost: the board put to a moment of another run's
    // (`helped`: gone back to by the player, so the game does not count towards the bests from here)
    StageScores Scores() const {
        return m_scores;
    }
    void PutScores(const StageScores &scores, bool helped = false) {
        Over();
        m_scores = scores;
        if (helped) {
            m_scores.Spoil();
        }
    }
    void ScoresLost() {
        Over();
        m_scores.Lost();
    }
    // The game being played is over or left (a reset, the program ended): what it made is taken for the bests
    void Over() {
        m_bestsChanged |= m_bests.End(m_scores, m_mode);
    }
    // The player's bests (port/stage_bests.h): read as the program begins, kept by it when they change
    StageBests &Bests() {
        return m_bests;
    }
    bool BestsChanged() {
        return std::exchange(m_bestsChanged, false);
    }
    void ClearBests() {
        m_bests.Clear();
        m_against.Clear();
        m_scores.Spoil(); // (the game being played would put its stages back at once)
        m_bestsChanged = true;
    }
    // The feature off: nothing shown (true if something was)
    bool Off() {
        m_wordsBefore.clear();
        m_history.clear();
        m_speedHistory.clear();
        m_fpsHistory.clear();
        m_fpsDrops.clear();
        m_frameTime.Clear();
        m_hostCount = 0;
        m_hostWorst = 0;
        Over();
        m_scores.Clear();
        m_scoreRows.clear();
        m_runFrame = 0;
        const bool had = !pixels.empty();
        pixels.clear();
        width = height = 0;
        bottom[0] = bottom[1] = 0;
        return had;
    }

private:
    std::vector<uint32_t> m_turned;
    static constexpr int kMargin = 6, kGap = 5, kMostWidth = 156, kLeastWidth = 84;
    static constexpr int kGoodWidth = 94; // (what smaller dots are to give: a stage's name and nine digits on a line)
    static constexpr int kHeader = 11, kPad = 4;
    static constexpr size_t kGraphSamples = 240; // (one every kGraphEvery frames shown: the last 32 seconds)
    static constexpr uint64_t kGraphEvery = 8;
    static constexpr auto kControls = static_cast<spelunk::Gadget::Kind>(100), kScoreRows = static_cast<spelunk::Gadget::Kind>(101),
                          kFrameTime = static_cast<spelunk::Gadget::Kind>(102);

    struct Item {
        std::string title, words;
        spelunk::Gadget::Kind kind = spelunk::Gadget::Kind::Words;
        int value = 0, most = 0;
        uint32_t colour = 0xFFFFC040u;
        bool right = false;
        const std::vector<float> *history = nullptr;
        const std::vector<uint8_t> *drops = nullptr; // (a graph's: a 1 for each sample that was a drop, marked in red)
    };
    std::vector<Item> m_items;
    std::vector<size_t> m_featureAt; // (the game's own gadgets' features: runtime/game.h's GadgetFeatures)
    std::vector<std::vector<float>> m_history;
    std::vector<float> m_speedHistory, m_fpsHistory;
    std::vector<uint8_t> m_fpsDrops;
    recomp::FrameTimeGraph m_frameTime;
    double m_hostFps = 0, m_hostWorst = 0;
    uint64_t m_hostCount = 0;
    std::string m_words, m_wordsBefore;
    uint64_t m_frame = 0;

    // The score by stage (port/stage_scores.h), and the lines made of it
    StageScores m_scores;
    struct Row {
        std::string left, right; // (the right one against the panel's right edge; both empty: a thin line across)
        uint32_t colour;
    };
    std::vector<Row> m_scoreRows;
    // The bests, those as the game now began (what its stages are shown against), that game's first frame, its mode,
    // and how many frames ago it was last played
    StageBests m_bests, m_against;
    bool m_bestsChanged = false;
    uint64_t m_runFrame = 0;
    int m_mode = 0, m_away = 0;
    uint64_t m_lastFrame = 0;
    static constexpr int kAwayFrames = 300; // (a game may show no score for a moment: a boss coming)
    long long m_loggedScore = -1;
    int m_loggedStage = -1;
    bool m_loggedHeld = false;

    static std::string Grouped(long long n) {
        std::string digits = std::to_string(n < 0 ? 0 : n), out;
        for (size_t i = 0; i < digits.size(); i++) {
            if (i && (digits.size() - i) % 3 == 0) {
                out += ',';
            }
            out += digits[i];
        }
        return out;
    }
    void TakeScores(const spelunk::Game &game, const StageScores::Reading &now, bool helped) {
        if (!game.score || !game.stage) {
            return;
        }
        const auto &[frame, score, stage, held, mode, corrected] = now;
        // (a game over, a new one beginning, or help beginning: what was made until then counts, port/stage_bests.h)
        m_away = score < 0 ? m_away + 1 : 0;
        if (m_away == kAwayFrames || helped || (score >= 0 && m_scores.Begins(score, corrected) && frame > m_lastFrame)) {
            Over();
        }
        m_lastFrame = frame;
        m_scores.Take(frame, score, stage, held, corrected);
        if (helped) {
            m_scores.Spoil();
        }
        if (score >= 0) {
            m_mode = mode;
        }
        if (const auto lines = m_scores.Lines(); !lines.empty() && lines.front().frame != m_runFrame) {
            m_runFrame = lines.front().frame;
            m_against = m_bests;
        }
        m_bestsChanged |= m_bests.Follow(m_scores, frame, m_mode);
        // (SPELUNK_SCORE_LOG: each change, to see what a stage's end does: docs/TRAINING.md)
        static const bool log = getenv("SPELUNK_SCORE_LOG") != nullptr;
        if (log && (score != m_loggedScore || stage != m_loggedStage || held != m_loggedHeld)) {
            fprintf(stderr, "score: frame %llu score %lld stage %d%s\n", static_cast<unsigned long long>(frame), score, stage, held ? " paying" : "");
            m_loggedScore = score;
            m_loggedStage = stage;
            m_loggedHeld = held;
        }
        if (m_scores.Lines().empty()) {
            m_scoreRows.clear();
            return;
        }
        MakeScoreRows(game);
    }
    // The gadget's rows: the stage now and the score, the best total ever, then the loop's stages: what each made and
    // under a finished one how that stands against the best before this game
    void MakeScoreRows(const spelunk::Game &game) {
        static constexpr uint32_t kWhite = 0xFFFFFFFFu, kNow = 0xFF60E8FFu, kBest = 0xFF30A0FFu, kLess = 0xFF6060FFu, kGrey = 0xFF909090u;
        const std::vector<StageScores::Entry> lines = m_scores.Lines();
        const std::vector<int> places = StageBests::Places(lines);
        const int now = places.back();
        // (a place's name: the game's own, "Stage 3" shown as 3, with the loop before it where the game counts from 1 again)
        auto name = [&](int place) {
            const int stage = place % StageBests::kLoop, loop = place / StageBests::kLoop;
            std::string s = stage < static_cast<int>(game.stageNames.size()) ? game.stageNames[static_cast<size_t>(stage)] : std::to_string(stage + 1);
            if (s.rfind("Stage ", 0) == 0) {
                s = s.substr(6);
            }
            // ("1 (Valley)": the number alone, the panel being narrow)
            if (const size_t named = s.find(" ("); named != std::string::npos) {
                s.resize(named);
            }
            return loop ? std::to_string(loop + 1) + "-" + s : s;
        };
        auto loopOf = [&](int place) {
            const std::string s = name(place);
            const size_t dash = s.find('-');
            return dash == std::string::npos ? std::string() : s.substr(0, dash);
        };
        m_scoreRows.clear();
        m_scoreRows.push_back({name(now), Grouped(m_scores.Score()), kWhite});
        const long long best = m_bests.Total(m_mode);
        m_scoreRows.push_back({"PB", best < 0 ? "-" : Grouped(best), kBest});
        m_scoreRows.push_back({"", "", 0xFF6A5A48u});
        // (this loop's: those played, and those to come where the game's stages are known)
        const int base = now / StageBests::kLoop * StageBests::kLoop;
        const int to = std::max(now, base + static_cast<int>(game.stageNames.size()) - 1);
        for (int place = base; place <= to; place++) {
            if (loopOf(place) != loopOf(now)) {
                continue;
            }
            size_t at = lines.size();
            for (size_t i = 0; i < lines.size(); i++) {
                at = places[i] == place ? i : at;
            }
            if (at == lines.size()) {
                m_scoreRows.push_back({name(place), "-", kGrey});
                continue;
            }
            const bool last = at + 1 == lines.size();
            const long long made = std::max((last ? m_scores.Score() : lines[at + 1].score) - lines[at].score, 0LL);
            m_scoreRows.push_back({name(place), Grouped(made), last ? kNow : kWhite});
            // (the last one's only when the game is over; none for a stage never made before)
            const long long before = m_against.Stage(m_mode, place);
            if (before >= 0 && (!last || m_away >= kAwayFrames)) {
                m_scoreRows.push_back({"", (made < before ? "-" : "+") + Grouped(std::abs(made - before)), made < before ? kLess : kNow});
            }
        }
    }

    // A box of colour (red in the low byte) put in, not blended
    void Box(int x, int y, int w, int h, uint32_t colour) {
        for (int py = std::max(y, 0); py < std::min(y + h, height); py++) {
            for (int px = std::max(x, 0); px < std::min(x + w, width); px++) {
                pixels[static_cast<size_t>(py) * width + px] = colour;
            }
        }
    }
    void Words(int x, int y, const std::string &words, uint32_t colour) {
        const recomp::text::Canvas canvas{pixels.data(), width, height};
        const recomp::text::Color c{static_cast<uint8_t>(colour), static_cast<uint8_t>(colour >> 8), static_cast<uint8_t>(colour >> 16), 255};
        canvas.Chars(static_cast<float>(x), static_cast<float>(y), 1, words.c_str(), words.size(), c);
    }
    // Lines broken at '\n', and those longer than `fits` characters at their last space before it (or cut), the rest
    // of one indented a character
    static std::vector<std::string> Wrapped(const std::string &s, size_t fits) {
        std::vector<std::string> out;
        fits = std::max<size_t>(fits, 4);
        size_t at = 0;
        while (at <= s.size()) {
            const size_t end = std::min(s.find('\n', at), s.size());
            std::string line = s.substr(at, end - at);
            while (line.size() > fits) {
                size_t cut = line.rfind(' ', fits);
                if (cut == std::string::npos || cut < 2) {
                    cut = fits;
                }
                out.push_back(line.substr(0, cut));
                line = " " + line.substr(line[cut] == ' ' ? cut + 1 : cut);
            }
            out.push_back(line);
            at = end + 1;
        }
        return out;
    }
    // One gadget at x, y, w wide; its height
    int Draw(const Item &item, int x, int y, int w, int most, bool fromBottom) {
        using Kind = spelunk::Gadget::Kind;
        int body = 0;
        const int bx = x + kPad, bw = w - 2 * kPad;
        // (a meter's or a graph's one line, cut to the panel)
        auto fit = [&](std::string s) {
            s.resize(std::min(s.size(), static_cast<size_t>(bw / recomp::text::kCharWidth)));
            return s;
        };
        const std::vector<std::string> lines = item.kind == Kind::Words ? Wrapped(item.words, static_cast<size_t>(bw / recomp::text::kCharWidth))
                                                                        : std::vector<std::string>();
        switch (item.kind) {
        case Kind::Words: body = static_cast<int>(lines.size()) * recomp::text::kLineHeight; break;
        case kScoreRows: body = (static_cast<int>(m_scoreRows.size()) - 1) * recomp::text::kLineHeight + kRule; break;
        case Kind::Meter: body = recomp::text::kLineHeight + 9; break;
        case Kind::Graph:
        case kFrameTime: body = kGraphHeight + 2 + recomp::text::kLineHeight; break;
        default: body = 3 * 8 + 2; break; // (the controls)
        }
        const int h = kHeader + 2 * kPad + body;
        if (y + h > most) {
            return 0; // (no room left on this side)
        }
        if (fromBottom) {
            y = most - y - h;
        }
        const int by = y + kHeader + kPad;
        // (the frame: a dark panel, its title on a band)
        Box(x - 1, y - 1, w + 2, h + 2, 0xFF6A5A48u);
        Box(x, y, w, h, 0xD8180F0Au);
        Box(x, y, w, kHeader, 0xF0583C24u);
        Words(x + 3, y + 2, item.title, 0xFFE8E0D8u);
        switch (item.kind) {
        case Kind::Words: {
            for (size_t line = 0; line < lines.size(); line++) {
                // (">" marks the line now: the stage being played)
                const bool now = !lines[line].empty() && lines[line][0] == '>';
                Words(bx, by + static_cast<int>(line) * recomp::text::kLineHeight, lines[line], now ? 0xFF60E8FFu : 0xFFFFFFFFu);
            }
            break;
        }
        case kScoreRows: {
            int ry = by;
            for (const Row &row : m_scoreRows) {
                if (row.left.empty() && row.right.empty()) {
                    Box(bx, ry + 1, bw, 1, row.colour);
                    ry += kRule;
                    continue;
                }
                // (a long score beside its name in a narrow panel: without its commas)
                std::string right = row.right;
                if (static_cast<int>(row.left.size() + 1 + right.size()) * recomp::text::kCharWidth > bw) {
                    right.erase(std::remove(right.begin(), right.end(), ','), right.end());
                }
                Words(bx, ry, row.left, row.colour);
                Words(bx + bw - static_cast<int>(right.size()) * recomp::text::kCharWidth, ry, right, row.colour);
                ry += recomp::text::kLineHeight;
            }
            break;
        }
        case Kind::Meter: {
            Words(bx, by, fit(item.words), 0xFFFFFFFFu);
            const int my = by + recomp::text::kLineHeight + 1;
            Box(bx, my, bw, 7, 0xFF402820u);
            Box(bx + 1, my + 1, (bw - 2) * item.value / item.most, 5, item.colour);
            break;
        }
        case Kind::Graph: {
            // (the line over the last half minute, filled under, newest at the right; a grid at the quarters)
            Box(bx, by, bw, kGraphHeight, 0xFF301E14u);
            for (int q = 1; q < 4; q++) {
                Box(bx, by + kGraphHeight * q / 4, bw, 1, 0xFF4A3426u);
            }
            const std::vector<float> &hist = *item.history;
            const uint32_t under = (item.colour & 0x00FFFFFFu) | 0x70000000u;
            const int n = static_cast<int>(hist.size());
            for (int col = 0; col < bw; col++) {
                const int i = n - bw + col;
                if (i < 0) {
                    continue;
                }
                const int top = by + kGraphHeight - 1 - static_cast<int>(std::lround(hist[i] * (kGraphHeight - 1)));
                Box(bx + col, top + 1, 1, by + kGraphHeight - top - 1, under);
                Box(bx + col, top, 1, 1, item.colour);
                if (item.drops && static_cast<size_t>(i) < item.drops->size() && (*item.drops)[i]) {
                    Box(bx + col, by, 1, kGraphHeight, 0xFF2020F0u); // (a drop: the whole column red)
                }
            }
            char pct[16];
            snprintf(pct, sizeof pct, "  %d%%", item.value * 100 / item.most);
            if (item.drops) {
                pct[0] = 0; // (the FPS graph's words are its number)
            }
            // (the share of its most, unless the words give one)
            Words(bx, by + kGraphHeight + 2, fit(item.words.find('%') == std::string::npos ? item.words + pct : item.words), 0xFFFFFFFFu);
            break;
        }
        case kFrameTime: {
            m_frameTime.Draw(pixels.data(), width, height, bx, by, bw, kGraphHeight);
            Words(bx, by + kGraphHeight + 2, m_frameTime.Words(bw / recomp::text::kCharWidth, bw), 0xFFFFFFFFu);
            break;
        }
        default: {
            // (the stick as a 3 x 3 grid with the way it leans lit, then the four buttons)
            const int cell = 7, gap = 1;
            const int bits = item.value;
            const int sx = (bits & 0x08 ? 1 : 0) - (bits & 0x04 ? 1 : 0), sy = (bits & 0x02 ? 1 : 0) - (bits & 0x01 ? 1 : 0);
            for (int gy = -1; gy <= 1; gy++) {
                for (int gx = -1; gx <= 1; gx++) {
                    Box(bx + (gx + 1) * (cell + gap), by + (gy + 1) * (cell + gap), cell, cell, gx == sx && gy == sy ? 0xFF40E0FFu : 0xFF403020u);
                }
            }
            for (int b = 0; b < 4; b++) {
                const bool held = bits & (0x10 << b);
                const int x0 = bx + 3 * (cell + gap) + 8 + b * 14, y0 = by + 6;
                Box(x0, y0, 11, 11, held ? 0xFF60FF60u : 0xFF403020u);
                const char digit[2] = {static_cast<char>('1' + b), 0};
                Words(x0 + 3, y0 + 2, digit, held ? 0xFF000000u : 0xFFB0B0B0u);
            }
            break;
        }
        }
        return h;
    }
    static constexpr int kGraphHeight = 36, kRule = 4; // (kRule: the thin line between the score by stage's rows)
};

} // namespace port

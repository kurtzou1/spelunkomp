// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The score each stage made (the gadget Score by stage: port/gadgets.h), from the score and the stage read after each
// frame shown. A stage's line begins with the score as the stage was entered. The game's time can go back (rewind, the
// practice point, a save state) and online play corrects frames: the lines begun after the frame gone back to are taken
// away, those before it stay, so they are always those of the game as it is.
#pragma once

#include <cstdint>
#include <vector>

namespace port {

class StageScores {
public:
    // What a game's score and stage were after a frame of its own (port/main.cpp: read before run-ahead's frames, whose
    // score may yet not be made: a hit foreseen, and the controls then changed). `corrected`: the frame may itself be
    // put right later (online play's guesses)
    struct Reading {
        uint64_t frame = 0;
        long long score = -1;
        int stage = -1;
        bool held = false;
        int mode = 0;
        bool corrected = false;
    };
    struct Entry {
        uint64_t frame;  // (the board's frame it began at)
        int stage;
        long long score; // (as it was entered: 0 for a game's first)
        bool first;      // (a game's first)
        bool paid = false; // (begun as the stage before is paid: its score goes up with the bonus until that is over)
        bool counts = true; // (a game's first: the game counts towards the player's bests, port/stage_bests.h)
    };
    // After a frame: the score and the stage, below 0 while no game is played (the lines stay the last game's until the
    // next begins). `held`: the stage before is still being paid (its bonus), though the game's stage has moved on: what
    // the score gains is that stage's, and the new one's line begins with the score as it is.
    // `corrected`: the score may go down a little with the game going on, a guess put right (online play)
    void Take(uint64_t frame, long long score, int stage, bool held = false, bool corrected = false) {
        while (!m_entries.empty() && m_entries.back().frame > frame) {
            m_entries.pop_back();
        }
        const bool wentBack = frame < m_frame;
        m_frame = frame;
        if (score < 0 || stage < 0) {
            return;
        }
        // (the score gone down with the game going on: a new game)
        const bool begins = m_entries.empty() || (!wentBack && Begins(score, corrected));
        m_score = score;
        if (begins) {
            // (lines lost with a state from elsewhere: what was made before it is not this stage's)
            m_entries.push_back({frame, stage, m_unknown ? score : 0, true, false, !m_unknown});
            m_unknown = false;
        } else if (m_entries.back().stage != stage) {
            m_entries.push_back({frame, stage, score, false, held});
        } else if (Entry &now = m_entries.back(); held) {
            // (a game may say so a few frames after its stage has moved on, or before: then it is still the old one's line)
            now.paid = now.paid || (!m_held && !now.first && frame - now.frame <= 30);
            now.score = now.paid ? score : now.score;
        } else {
            now.paid = false;
        }
        m_held = held;
        if (m_entries.size() > 256) {
            m_entries.erase(m_entries.begin(), m_entries.begin() + 128);
        }
    }
    // The board put to a moment not on the way here (another run's save state, a replay's): the lines are not known
    void Lost() {
        m_entries.clear();
        m_unknown = true;
        m_score = -1;
        m_frame = 0;
    }
    // The game now was helped (rewound, slowed, out of harm...): it does not count towards the bests
    void Spoil() {
        for (size_t i = m_entries.size(); i-- > 0;) {
            if (m_entries[i].first) {
                m_entries[i].counts = false;
                return;
            }
        }
    }
    void Clear() {
        *this = StageScores();
    }
    // The game now or the last one played: its lines, in order
    std::vector<Entry> Lines() const {
        size_t from = m_entries.size();
        while (from > 0 && !m_entries[--from].first) {
        }
        return {m_entries.begin() + static_cast<long>(from), m_entries.end()};
    }
    long long Score() const {
        return m_score;
    }
    // Whether this score after the last is a new game's (its first is 0, or near it), not a guess put right
    bool Begins(long long score, bool corrected = false) const {
        return score < (corrected ? m_score / 2 : m_score);
    }

private:
    std::vector<Entry> m_entries;
    uint64_t m_frame = 0;
    long long m_score = -1;
    bool m_unknown = false, m_held = false;
};

} // namespace port

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// port/stage_scores.h: a stage's end, a rewind over it, a new game, a state from elsewhere.
#include "../port/stage_scores.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <utility>

namespace {
using port::StageScores;
int g_checks = 0;
// The lines as (stage, what it made)
void Is(const char *what, const StageScores &s, std::initializer_list<std::pair<int, long long>> want) {
    g_checks++;
    const auto lines = s.Lines();
    bool same = lines.size() == want.size();
    size_t i = 0;
    for (const auto &w : want) {
        if (same) {
            const long long made = (i + 1 < lines.size() ? lines[i + 1].score : s.Score()) - lines[i].score;
            same = lines[i].stage == w.first && made == w.second;
        }
        i++;
    }
    if (!same) {
        fprintf(stderr, "FAILED: %s\n", what);
        for (size_t n = 0; n < lines.size(); n++) {
            fprintf(stderr, "  stage %d from %lld\n", lines[n].stage, lines[n].score);
        }
        exit(1);
    }
}
} // namespace

int main() {
    StageScores s;
    Is("nothing yet", s, {});
    s.Take(1, -1, -1);
    s.Take(2, 0, 0);
    s.Take(100, 500, 0);
    // (the stage moved on, its bonus still being paid)
    s.Take(101, 500, 1);
    s.Take(102, 700, 1, true);
    s.Take(102, 900, 1, true);
    Is("the bonus is the stage's it is paid for", s, {{0, 900}, {1, 0}});
    s.Take(103, 900, 1);
    s.Take(150, 1000, 1);
    Is("the next stage", s, {{0, 900}, {1, 100}});
    const StageScores point = s;
    s.Take(120, 950, 1);
    Is("rewound within the stage", s, {{0, 900}, {1, 50}});
    s.Take(90, 400, 0);
    Is("rewound over the stage's beginning", s, {{0, 400}});
    s.Take(91, 410, 0);
    s.Take(104, 800, 1);
    s.Take(105, 810, 1);
    Is("and played on again", s, {{0, 800}, {1, 10}});
    s = point;
    s.Take(151, 1010, 1);
    Is("back at a point ahead of it", s, {{0, 900}, {1, 110}});
    s.Take(300, -1, -1);
    Is("the game over: its lines stay", s, {{0, 900}, {1, 110}});
    s.Take(400, 0, 0);
    s.Take(401, 20, 0);
    Is("a new game", s, {{0, 20}});
    s.Take(200, 1050, 1);
    Is("rewound into the game before", s, {{0, 900}, {1, 150}});
    {
        // (said a frame before the stage moves on, from the second stage: Mushihimesama)
        StageScores t;
        t.Take(1, 0, 0);
        t.Take(1000, 500, 1);
        t.Take(2000, 800, 1);
        t.Take(2001, 800, 1, true);
        t.Take(2002, 800, 2, true);
        t.Take(2003, 950, 2, true);
        t.Take(2100, 950, 2);
        t.Take(2200, 990, 2);
        Is("the bonus said before the stage moves on", t, {{0, 500}, {1, 450}, {2, 40}});
        t.Take(2003, 900, 2, true);
        t.Take(2050, 950, 2, true);
        t.Take(2101, 960, 2);
        Is("rewound into the bonus and on", t, {{0, 500}, {1, 450}, {2, 10}});
    }
    {
        // (online play: a guess put right takes a little off the score; a new game still begins)
        StageScores t;
        t.Take(1, 0, 0, false, true);
        t.Take(1000, 500, 1, false, true);
        t.Take(1001, 480, 1, false, true);
        t.Take(1100, 600, 1, false, true);
        Is("a guess put right is no new game", t, {{0, 500}, {1, 100}});
        t.Take(1200, 0, 0, false, true);
        t.Take(1201, 10, 0, false, true);
        Is("a new game online", t, {{0, 10}});
    }
    s.Lost();
    s.Take(5000, 7000, 3);
    s.Take(5001, 7100, 3);
    Is("a state from elsewhere: only what is made from there", s, {{3, 100}});
    s.Take(5002, 0, 0);
    s.Take(5003, 30, 0);
    Is("and a new game after it is whole", s, {{0, 30}});
    printf("stage scores: %d checks passed\n", g_checks);
}

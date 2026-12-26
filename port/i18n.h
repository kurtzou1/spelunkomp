// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp; after cps2recomp's.
//
// The port's words in the player's language (recomp-common/i18n.h), beside recomp-common's own tables (the shared
// menu's and launcher's): for now the Display page's shader rows, the Alternative modes row's words and Reset all
// options' note; in Korean, every feature's, the boards' options' and the launcher's too. A text neither has stays in
// English. The games' own words (on the board's screen) are never changed.
#pragma once

#include "../recomp-common/i18n.h"
#include "i18n_es.h"
#include "i18n_ko.h"
#include "i18n_pt_br.h"

#include <initializer_list>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>

namespace port {

// A text put together from a pattern ({}, as recomp::i18n::Format) and its parts, in English; and, so that it is found
// when it is looked up whole (a feature's description, which goes from the game's program to the launcher in English),
// the same put together in Korean, of the pattern and the parts there is Korean for.
inline std::string Compose(const std::string &pattern, std::initializer_list<std::string> parts) {
    static const std::unordered_map<std::string, std::string> table = [] {
        std::unordered_map<std::string, std::string> all;
        for (const recomp::i18n::Entry &one : kKorean) {
            all.emplace(one.english, one.translated);
        }
        return all;
    }();
    static std::map<std::string, std::string> composed; // (kept as long as the program runs: Add keeps no copy)
    static std::mutex lock;
    std::string english = recomp::i18n::Format(pattern, parts);
    std::lock_guard<std::mutex> hold(lock);
    if (composed.count(english)) {
        return english;
    }
    bool any = false;
    auto korean = [&any](const std::string &text) {
        const auto whole = table.find(text);
        const auto put = composed.find(text);
        any = any || whole != table.end() || put != composed.end();
        return whole != table.end() ? whole->second : put != composed.end() ? put->second : text;
    };
    // (Format takes a list written out: the most parts a pattern has is five)
    std::string part[5];
    size_t n = 0;
    for (const std::string &one : parts) {
        if (n < 5) {
            part[n++] = korean(one);
        }
    }
    const std::string text = recomp::i18n::Format(korean(pattern), {part[0], part[1], part[2], part[3], part[4]});
    if (any) {
        const auto kept = composed.emplace(english, text).first;
        const recomp::i18n::Entry entry{kept->first.c_str(), kept->second.c_str()};
        recomp::i18n::Add("ko", &entry, 1);
    }
    return english;
}

namespace detail {
    // The features' texts that are put together in runtime/ (board_settings.cpp, features.cpp, shmup.cpp), which knows
    // nothing of languages: the same patterns and parts, here
    inline void ComposeFeatures() {
        const std::string asSet = "As the board is set: the board's own, as its test menu (F2) sets it. A choice here is put in "
                                  "as the board starts (and at Reset), in place of the test menu's, and the board keeps its own. "
                                  "Online, the host's.";
        static std::map<std::string, std::string> options; // (kept, as Compose's)
        for (const recomp::i18n::Entry &one : kKoreanBoardOptions) {
            const auto kept = options.emplace(one.english + (" " + asSet), one.translated + (" " + [&asSet] {
                for (const recomp::i18n::Entry &each : kKorean) {
                    if (asSet == each.english) {
                        return std::string(each.translated);
                    }
                }
                return asSet;
            }())).first;
            const recomp::i18n::Entry entry{kept->first.c_str(), kept->second.c_str()};
            recomp::i18n::Add("ko", &entry, 1);
        }
        // (the buttons: every game.cfg's)
        for (const char *button : {"Shot", "Bomb", "Full auto", "Rapid", "Hyper", "Special", "Formation", "Charge", "Option", "Phantom",
                                   "Dragon", "Beam", "Laser", "Sword", "Capture", "Choose magic", "Special attack", "Kakusei",
                                   "Guard barrier", "Lard attack", "Shot left", "Shot right", "Rapid shot", "Weapon", "Button B", "Button C",
                                   "Rose Cracker",
                                   "Button 3"}) {
            Compose("Autofire: {}", {button});
            Compose("While {1} is held, it is pressed and let go again and again, this many times a second (on the board's frames: "
                    "30 is every other frame), as a cabinet's autofire board did. Off: as held. The same in a replay, rewind and "
                    "run-ahead; online, each player's own, sent as pressed.",
                    {button});
        }
        const std::string rapid = "{} is pressed for this many of the board's frames, then let go for Rapid shot: let go, again and "
                                  "again: the PC ports' Trigger time, which shows a frame less (their 3 is 4 here). Held with full "
                                  "auto, for Mushihimesama's super shot (full auto held and the shot tapped quickly); players find "
                                  "about 6 a second best for S-Power (5 and 5), and other rates for other ships. Online, each "
                                  "player's own.";
        const std::string either = Compose("{} or {}", {"Shot left", "Shot right"});
        Compose("While the Rapid shot control is held (the launcher's Controllers page; none until one is chosen), " + rapid, {"Shot"});
        Compose("While a Rapid shot control is held (the launcher's Controllers page; S / D on the keyboard, no gamepad button until "
                "chosen), " + rapid, {either});
        for (const std::string &target : {std::string("Shot"), either}) {
            Compose("The frames {} is let go between Rapid shot's presses: the PC ports' Interval, which shows a frame less (their 2 "
                    "is 3 here).", {target});
        }
        // (the gadgets)
        const std::string about = " A panel beside the picture, in the space a wide window leaves at its sides; none when the picture "
                                  "fills the window's width. Only read, never written: the game runs as it does without it.";
        for (const char *what : {"What the game keeps and does not show, read from its memory as it plays.",
                                 "The game's scoring readouts, the counters it keeps and does not show, in one panel.",
                                 "The score each stage of the game being played made, and the total.",
                                 "The game's own speed over the last half minute: where it slows down (the board's slowdown, part of "
                                 "these games' scoring and survival).",
                                 "This machine's frame rate over the last half minute: the longest time between two frames shown in "
                                 "each eight, against the board's frame, red where a frame came late, and the rate as a number. The "
                                 "game's own slowdown is the Speed graph's, not this one's.",
                                 "How long this machine works on each frame, in milliseconds, as bars against the time the board's "
                                 "screen gives one (the line): green with time to spare, yellow, then red where frames begin to drop. "
                                 "The FPS graph shows a frame once it is late; this shows how near it is. It is the processor's time: "
                                 "where the graphics chip is what falls behind, the late frame is marked red over the line.",
                                 "Player 1's stick and buttons held."}) {
            Compose("{}{}", {what, about});
        }
        Compose("{}{}", {"What fills the space beside the picture in a wide window: the game's own pictures (its title, a stage's "
                         "picture while it is played), or a blur of the game.",
                         " This game's pictures are not made yet: make them on the launcher, Tools > Make side art (every game's at "
                         "once). Blurred game needs none."});
        // (the scoring readouts' and the hidden content's, a game's own words in each: games/<id>/src/game.cpp)
        for (const char *what : {"the most hits in a chain this game; the hyper gauge as a number (or, while a hyper is on, its level "
                                 "and the time it has left) and the hyper items held; the ranks (the bullets' speed, the game rank "
                                 "and the hyper rank); the bees taken in this stage; and the second loop's terms (ships lost, bombs "
                                 "used, stages with all ten bees) as the game tests them",
                                 "the lard meter as a number (104 full)"}) {
            Compose("The counters the game keeps and does not show, read from its memory as it plays. Shown down the left or the right "
                    "of the picture, clear of the game's own counters on the other: {}.", {what});
        }
        // (CRT output's, recomp-common/arcade_sdl.h: each board's lines and rate, as port/hw_*.h have them; a board not
        // here has it in English)
        for (const char *lines : {"224", "240"}) {
            for (const char *rate : {"60.018", "57.445", "59.186", "59.923", "60.000", "53.990", "59.597", "60.187", "59.411"}) {
                Compose("For a 15 kHz CRT (CRT Emudriver on Windows, or a 15 kHz desktop): full screen at the board's {} lines and {} "
                        "Hz, the mode made as the game starts on Windows. TV or Arcade monitor: which ranges to use.",
                        {lines, rate});
            }
        }
        for (const char *what : {"the four hidden ships (Gain, Chitta, Miyamoto and Bornnam) on the select screen", "Strong Style",
                                 "the Type-B ship and Strong Style", "follett, Rosa and the canyon's extra stage", "Ultra mode",
                                 "Spiritual Larsa after God mode's Dragon Emperion, even with a ship lost",
                                 "Manpuku mode (hold up as Start is pressed) and Harahara mode (hold down)"}) {
            Compose("Unlocked without the board's secret code: {}. Off: as the board, where the code unlocks it.", {what});
        }
    }
} // namespace detail

inline void AddTranslations() {
    static const bool added = [] {
        recomp::i18n::Add("pt-BR", kPortuguese);
        recomp::i18n::Add("es", kSpanish);
        recomp::i18n::Add("ko", kKoreanShared);
        recomp::i18n::Add("ko", kKorean);
        detail::ComposeFeatures();
        return true;
    }();
    (void)added;
}

} // namespace port

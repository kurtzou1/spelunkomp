// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Arcade Laoban, Tommy McLeroy. Part of spelunkomp.
// A ghost (runtime/ghost.h) made of a replay as it is recorded or played, and its file beside the replay's (replay1.bin,
// replay1.ghost). What is kept of each frame is what the Switch port keeps, in its file's format, so that a ghost made by one
// shows in the other: a line "spkswitch ghost 1 ID FRAMES", the track's size (8 bytes), the track compressed.
// It only reads the game.
#pragma once

#include "../machine/board.h"
#include "../machine/read_file.h"
#include "../runtime/game.h"
#include "../runtime/ghost.h"
#include "../runtime/level_clock.h"
#include "../runtime/romset.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace port {

// The file's bytes (`track`: GhostTrack::Write's), and back; none or false: not this game's, or broken
inline std::vector<uint8_t> PackGhost(const std::string &id, size_t frames, const std::vector<uint8_t> &track) {
    const std::string head = "spkswitch ghost 1 " + id + " " + std::to_string(frames) + "\n";
    const uint64_t size = track.size();
    uLongf packed = compressBound(static_cast<uLong>(track.size()));
    std::vector<uint8_t> out(head.size() + 8 + packed);
    std::memcpy(out.data(), head.data(), head.size());
    std::memcpy(out.data() + head.size(), &size, 8);
    if (compress2(out.data() + head.size() + 8, &packed, track.data(), static_cast<uLong>(track.size()), 6) != Z_OK) {
        return {};
    }
    out.resize(head.size() + 8 + packed);
    return out;
}
inline bool UnpackGhost(const std::string &id, const std::vector<uint8_t> &file, spelunk::GhostTrack &ghost) {
    const std::string head = "spkswitch ghost 1 " + id + " ";
    const auto line = std::find(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(std::min<size_t>(file.size(), 200)), '\n');
    if (file.size() < head.size() || std::memcmp(file.data(), head.data(), head.size()) != 0 || line == file.end() || *line != '\n') {
        return false;
    }
    const size_t at = static_cast<size_t>(line - file.begin()) + 1;
    uint64_t size = 0;
    if (file.size() - at < 8) {
        return false;
    }
    std::memcpy(&size, &file[at], 8);
    // (an hour's track is some 100 MB at the very most; zlib packs no more than about 1,032 to one)
    if (size > (256u << 20) || size / 1100 > file.size()) {
        return false;
    }
    std::vector<uint8_t> track(static_cast<size_t>(size));
    uLongf got = static_cast<uLongf>(size);
    return uncompress(track.data(), &got, file.data() + at + 8, static_cast<uLong>(file.size() - at - 8)) == Z_OK && got == size && ghost.Read(track);
}

class GhostKeeper {
public:
    GhostKeeper() : m_timed(m_clock.Parse(spelunk::GameConfigValue("level_clock"))) {}

    // A game that says where its ships and enemies are, and its stage
    static bool Can() { return spelunk::ThisGame().hitBoxes && spelunk::ThisGame().stage; }
    static std::string PathOf(const std::string &replay) {
        const size_t dot = replay.rfind('.'), slash = replay.find_last_of("/\\");
        return (dot == std::string::npos || (slash != std::string::npos && dot < slash) ? replay : replay.substr(0, dot)) + ".ghost";
    }

    // A frame as it was just run: read while the board is at it (with run-ahead's frames kept, the board is further on by
    // the time the frame is the game's own)
    struct Seen {
        uint64_t frame = 0;
        int stage = -1;
        bool looked = false; // (the rest read too: only where something asks for it)
        spelunk::GhostTrack::Frame ship;
        std::vector<spelunk::GhostBody> bodies, shots;
        int mode = -1;
        int64_t place = spelunk::GhostSync::kNoPlace;
        bool timed = false;
        int32_t time[2] = {}; // (GhostTrack::level, steps)
    };
    Seen Look(const spelunk::Board &board) {
        Seen seen;
        seen.frame = board.frame;
        if (!Can()) {
            return seen;
        }
        seen.stage = Stage(board);
        // (until a stage's first enemy, no longer, but for a recording)
        if (watched || m_whole || m_stageClock.WantsLook() || (seen.stage >= 0 && seen.stage != m_stage)) {
            See(board, seen);
        }
        return seen;
    }
    // After each frame of the game's own: the stage's time goes on, whatever is recorded (a recording may begin in the middle
    // of a stage)
    void Ran(const Seen &seen) {
        if (!Can()) {
            return;
        }
        m_stage = seen.stage;
        m_stageClock.Ran(static_cast<int64_t>(seen.frame), seen.stage);
        if (seen.looked && m_stageClock.WantsLook()) {
            uint64_t enemies = 0;
            for (const spelunk::GhostBody &b : seen.bodies) {
                enemies = spelunk::GhostMix(enemies, b);
            }
            m_stageClock.Look(seen.ship.there != 0, seen.ship.x, seen.ship.y, enemies);
        }
    }
    bool watched = false; // (a ghost is shown: every frame is looked at)
    int64_t Since() const { return m_stageClock.Since(); }
    int64_t Entry() const { return m_stageClock.Entry(); }
    // A replay's recording or playing begins
    void Begin() {
        m_made.Clear();
        m_whole = Can();
    }
    // It ended
    void End() {
        m_made.Clear();
        m_whole = false;
    }
    // Its frame `at` (from 0) was just run: what was kept after it, before the game was taken back, is gone. Frames missed (a
    // replay taken over that had none kept): no ghost
    // (`again`: played, every frame is as it was the first time, so one gone back to is left as it is)
    void Keep(const Seen &seen, uint64_t at, bool again = false) {
        if (again && at < m_made.frames.size()) {
            return;
        }
        if (!m_whole || !seen.looked) {
            m_whole = false;
            return;
        }
        if (at < m_made.frames.size()) {
            m_made.Cut(static_cast<size_t>(at));
        }
        if (at != m_made.frames.size()) {
            m_whole = false;
            m_made.Clear();
            return;
        }
        m_made.Add(seen.stage, seen.ship, seen.bodies, seen.mode, m_stageClock.Since(), m_stageClock.Entry(), seen.shots,
                   seen.timed ? seen.time : nullptr);
    }
    // The ghost of a replay of `frames` frames written beside it. None kept for all of them: the one there, an older
    // replay's, is taken away (`missing`: only where there is none, a replay played to its end)
    bool Write(const std::string &replay, const std::string &id, size_t frames, bool missing = false) {
        const std::string path = PathOf(replay);
        if (missing) {
            if (FILE *f = spelunk::OpenFile(path, "rb")) {
                fclose(f);
                return false;
            }
        }
        const bool whole = m_whole && frames && m_made.frames.size() >= frames;
        if (whole) {
            m_made.Cut(frames);
            const std::vector<uint8_t> file = PackGhost(id, frames, m_made.Write());
            const std::string temp = path + ".new";
            if (FILE *f = file.empty() ? nullptr : spelunk::OpenFile(temp, "wb")) {
                const bool wrote = fwrite(file.data(), 1, file.size(), f) == file.size();
                if (fclose(f) == 0 && wrote && spelunk::ReplaceFileWith(temp, path)) {
                    return true;
                }
            }
        }
        if (!missing) {
            std::error_code error;
            std::filesystem::remove(std::filesystem::path(std::u8string(path.begin(), path.end())), error);
        }
        return false;
    }

private:
    // (the stage's number, with which one is there where the number does not say: Game::stagePicture)
    static int Stage(const spelunk::Board &board) {
        const spelunk::Game &game = spelunk::ThisGame();
        const int stage = game.stage(board);
        return stage < 0 || !game.stagePicture ? stage : stage | (std::clamp(game.stagePicture(board), -1, 126) + 1) << 8;
    }
    void See(const spelunk::Board &board, Seen &seen) {
        using spelunk::HitBox;
        const spelunk::Game &game = spelunk::ThisGame();
        spelunk::GhostTrack::Frame &f = seen.ship;
        seen.looked = true;
        m_boxes.clear();
        game.hitBoxes(board, m_boxes);
        for (const HitBox &b : m_boxes) {
            if (b.kind == HitBox::Ship && !f.there) {
                f.x = static_cast<int16_t>(std::lround((b.x0 + b.x1) / 2));
                f.y = static_cast<int16_t>(std::lround((b.y0 + b.y1) / 2));
                f.there = 1;
            } else if (b.kind == HitBox::Body || b.kind == HitBox::Shot) {
                (b.kind == HitBox::Body ? seen.bodies : seen.shots)
                    .push_back({static_cast<int16_t>(b.x0), static_cast<int16_t>(b.y0), static_cast<int16_t>(b.x1), static_cast<int16_t>(b.y1)});
            }
        }
        f.ships = static_cast<int8_t>(game.ships ? std::clamp(game.ships(board), 0, 127) : -1);
        f.bombs = static_cast<int8_t>(game.bombs ? std::clamp(game.bombs(board), 0, 127) : -1);
        f.buttons = static_cast<uint8_t>(board.inputs[0] >> 4);
        f.faces = static_cast<int8_t>(game.turned ? game.turned(board) : 0);
        f.level = static_cast<uint8_t>(game.stageLevel ? std::clamp(game.stageLevel(board), 0, 31) : 0);
        seen.place = game.place ? game.place(board) : spelunk::GhostSync::kNoPlace;
        seen.mode = game.mode ? game.mode(board) : -1;
        seen.timed = m_timed && (game.stageFollowed || game.stagePicture);
        if (seen.timed) {
            seen.time[0] = m_clock.Read(board.ram, m_clock.level);
            seen.time[1] = m_clock.steps.bytes ? m_clock.Read(board.ram, m_clock.steps) : static_cast<int32_t>(board.frame);
        }
    }

    spelunk::LevelClock m_clock;
    bool m_timed = false;
    spelunk::StageClock m_stageClock;
    int m_stage = -1;     // (the last frame's)
    spelunk::GhostTrack m_made;
    bool m_whole = false; // (a replay records or plays, and every frame since Begin is in it)
    std::vector<spelunk::HitBox> m_boxes;
};

} // namespace port

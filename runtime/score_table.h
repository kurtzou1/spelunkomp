// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The score table of a game that forgets it at power off (Cave's 68000 boards: the 93C46 holds the settings alone, the
// ranking is in work RAM; Cave's PGM games: the RAM has a battery, but they make the ranking anew at every power on; Seibu's V30 boards, which keep nothing):
// kept in the saves folder (scores.bin) and put back once the game has made its own. game.cfg says where it is, in the
// 68000's addresses (hex, each range up to its end, not with it):
//
//   score_table = FROM-TO [FROM-TO ...] CRC      the ranges, and the CRC-32 of them all as the game makes them
//   (a range with * after it is kept but not in the CRC: the game does not write it as it makes its table, so it holds
//   whatever a battery left there)
//   score_high = ADDRESS FIRST                   the high score shown in play (a long in BCD), and the table's that it is
//
// The table is put in at a frame's start when what is there is exactly the game's own (the CRC): so never over a score
// made, and again after a reset or a rewind to before the game made it. It is done before every frame the board runs,
// shown or not (run-ahead), from what does not change while the board runs, so a frame run twice is the same twice.
// Not in an online match: both sides have the game's own table there, and nothing of it is kept.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>
#include <zlib.h>

namespace spelunk {

class ScoreTable {
public:
    // `ram`: 64 KB or more from the 68000's address `base`. False: the declaration cannot be read
    bool Declare(const std::string &table, const std::string &high) {
        m_ranges.clear();
        m_size = 0;
        std::istringstream in(table);
        std::string one, crc;
        while (in >> one) {
            const size_t dash = one.find('-');
            if (dash == std::string::npos) {
                crc = one;
                continue;
            }
            const uint32_t from = Hex(one.substr(0, dash)), to = Hex(one.substr(dash + 1)); // (Hex stops at a *)
            if (to <= from || to - from > 0x1000) {
                m_ranges.clear();
                return false;
            }
            m_ranges.push_back({from, to, one.back() != '*'});
            m_size += to - from;
        }
        if (m_ranges.empty() || crc.empty()) {
            m_ranges.clear();
            return table.empty();
        }
        m_default = Hex(crc);
        std::istringstream h(high);
        std::string at, first;
        if (h >> at >> first) {
            m_high = Hex(at);
            m_first = Hex(first);
        }
        return true;
    }
    bool Any() const {
        return !m_ranges.empty();
    }
    // The saves folder's file: "SPSCORE1", the game's own table's CRC, the table, and the CRC of all before it
    bool Read(const std::vector<uint8_t> &file) {
        if (file.size() != 8 + 4 + m_size + 4 || std::memcmp(file.data(), "SPSCORE1", 8) != 0 || Get32(&file[8]) != m_default ||
            Get32(&file[file.size() - 4]) != Crc(file.data(), file.size() - 4)) {
            return false;
        }
        m_kept.assign(file.begin() + 12, file.end() - 4);
        return true;
    }
    std::vector<uint8_t> File() const {
        const char *mark = "SPSCORE1";
        std::vector<uint8_t> out(mark, mark + 8);
        Put32(out, m_default);
        out.insert(out.end(), m_kept.begin(), m_kept.end());
        Put32(out, Crc(out.data(), out.size()));
        return out;
    }
    // A board made anew: its RAM holds no table until the game has made one (what was kept last is put in then)
    void BoardMade() {
        m_made = false;
    }
    // Before a frame
    void BeforeFrame(uint8_t *ram, uint32_t base) {
        const std::vector<uint8_t> now = Table(ram, base);
        if (IsDefault(now)) {
            m_made = true;
            Put(ram, base);
        }
    }
    // What the game holds now taken as what is kept; true where it is new (the file is to be written)
    bool Look(const uint8_t *ram, uint32_t base) {
        if (!m_made) {
            return false;
        }
        std::vector<uint8_t> now = Table(ram, base);
        if (now == m_kept || Get32(now.data()) == 0 || IsDefault(now)) {
            return false;
        }
        m_kept = std::move(now);
        return true;
    }
    // The table kept (none: no score made yet), and another put in its place: a replay's, which has the table that was
    // kept as it was recorded, and the player's again after it
    const std::vector<uint8_t> &Kept() const {
        return m_kept;
    }
    // (whether a table read from a file is this game's size, or none)
    bool Fits(const std::vector<uint8_t> &table) const {
        return table.empty() || table.size() == m_size;
    }
    void Keep(std::vector<uint8_t> table) {
        m_kept = std::move(table);
    }
    // After a save state or an online match: the player's table is the one kept, not the state's or the match's (a board
    // still starting up has none yet, and is left alone)
    void PutOver(uint8_t *ram, uint32_t base) {
        if (Get32(Table(ram, base).data()) == 0) {
            m_made = false;
            return;
        }
        m_made = true;
        Put(ram, base);
    }

private:
    struct Range {
        uint32_t from, to;
        bool checked; // (in the CRC)
    };
    std::vector<Range> m_ranges;
    size_t m_size = 0;
    uint32_t m_default = 0, m_high = 0, m_first = 0;
    std::vector<uint8_t> m_kept; // (none: no score made yet)
    bool m_made = false;         // (the game has made its table since the board was made)

    static uint32_t Hex(const std::string &s) {
        return static_cast<uint32_t>(strtoul(s.c_str(), nullptr, 16));
    }
    static uint32_t Crc(const uint8_t *p, size_t size) {
        return static_cast<uint32_t>(crc32(0, p, static_cast<uInt>(size)));
    }
    static uint32_t Get32(const uint8_t *p) { // (big-endian, as the 68000's)
        return static_cast<uint32_t>(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3];
    }
    static void Put32(std::vector<uint8_t> &out, uint32_t v) {
        for (int i = 3; i >= 0; i--) {
            out.push_back(static_cast<uint8_t>(v >> (8 * i)));
        }
    }
    // Whether a table is the game's own, as it makes it at power on
    bool IsDefault(const std::vector<uint8_t> &table) const {
        uLong crc = 0;
        size_t at = 0;
        for (const Range &r : m_ranges) {
            if (r.checked) {
                crc = crc32(crc, &table[at], static_cast<uInt>(r.to - r.from));
            }
            at += r.to - r.from;
        }
        return static_cast<uint32_t>(crc) == m_default;
    }
    std::vector<uint8_t> Table(const uint8_t *ram, uint32_t base) const {
        std::vector<uint8_t> out;
        out.reserve(m_size);
        for (const Range &r : m_ranges) {
            out.insert(out.end(), ram + (r.from - base), ram + (r.to - base));
        }
        return out;
    }
    void Put(uint8_t *ram, uint32_t base) const {
        if (m_kept.empty()) {
            return;
        }
        size_t at = 0;
        for (const Range &r : m_ranges) {
            std::memcpy(ram + (r.from - base), &m_kept[at], r.to - r.from);
            at += r.to - r.from;
        }
        // (the high score shown, where the table's is higher)
        if (m_high && Get32(ram + (m_first - base)) > Get32(ram + (m_high - base))) {
            std::memcpy(ram + (m_high - base), ram + (m_first - base), 4);
        }
    }
};

} // namespace spelunk

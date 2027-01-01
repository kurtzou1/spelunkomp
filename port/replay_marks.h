// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Arcade Laoban, Tommy McLeroy. Part of spelunkomp.
// The places a replay being watched can go to at once: the whole board kept as each stage begins, compressed on a thread of its
// own. By Arcade Laoban, from the Switch port's replay viewer. Places are the board's frames.
#pragma once

#include <zlib.h>

#include <algorithm>
#include <cstdint>
#include <future>
#include <utility>
#include <vector>

namespace port {

class ReplayMarks {
public:
    struct Mark {
        uint64_t at = 0;
        int stage = -1;
        std::vector<uint8_t> ship; // (what the game kept of the ship put: Game::shipKept)
        size_t size = 0;
        std::shared_future<std::vector<uint8_t>> packed;
    };

    void Add(uint64_t at, int stage, std::vector<uint8_t> ship, std::vector<uint8_t> state) {
        const auto place = std::upper_bound(m_marks.begin(), m_marks.end(), at, [](uint64_t a, const Mark &m) { return a < m.at; });
        const size_t size = state.size();
        m_marks.insert(place, Mark{at, stage, std::move(ship), size, std::async(std::launch::async, [state = std::move(state)] {
                                       uLongf packed = compressBound(static_cast<uLong>(state.size()));
                                       std::vector<uint8_t> out(packed);
                                       const bool good = compress2(out.data(), &packed, state.data(), static_cast<uLong>(state.size()), 1) == Z_OK;
                                       out.resize(good ? packed : 0);
                                       out.shrink_to_fit();
                                       return out;
                                   }).share()});
    }
    // One is there already, a second away or less (a stage begun again after going back)
    bool Near(uint64_t at) const {
        return std::any_of(m_marks.begin(), m_marks.end(), [&](const Mark &m) { return (m.at > at ? m.at - at : at - m.at) < 60; });
    }
    // The last at `to` or before it, and the first after `from` (none: nullptr)
    const Mark *Before(uint64_t to) const {
        const Mark *found = nullptr;
        for (const Mark &m : m_marks) {
            found = m.at <= to ? &m : found;
        }
        return found;
    }
    const Mark *After(uint64_t from) const {
        const auto it = std::find_if(m_marks.begin(), m_marks.end(), [&](const Mark &m) { return m.at > from; });
        return it == m_marks.end() ? nullptr : &*it;
    }
    // The board as it was (empty: could not be kept)
    static std::vector<uint8_t> State(const Mark &m) {
        const std::vector<uint8_t> &packed = m.packed.get();
        std::vector<uint8_t> state(m.size);
        uLongf got = static_cast<uLongf>(m.size);
        if (packed.empty() || uncompress(state.data(), &got, packed.data(), static_cast<uLong>(packed.size())) != Z_OK || got != m.size) {
            state.clear();
        }
        return state;
    }
    const std::vector<Mark> &All() const { return m_marks; }
    void Clear() { m_marks.clear(); }

private:
    std::vector<Mark> m_marks; // (in order)
};

} // namespace port

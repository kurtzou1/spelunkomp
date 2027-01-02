// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The block dispatcher: translations where there are any (and the RAM still holds what they were made from), the
// interpreter a block at a time where not. runtime/blocks.h says how blocks are cut.
#include "blocks.h"

#include "../machine/sh3.h"
#include "../machine/sh3_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace spelunk {

namespace {
    BlockEnd g_ends[0x10000];
    bool g_ready = false;
    void BuildEnds() {
        using namespace ops;
        for (uint32 op = 0; op < 0x10000; op++) {
            const OpFn f = SH3::s_ops[op];
            BlockEnd e = BlockEnd::No;
            if (f == BRA || f == BSR || f == BRAF || f == BSRF || f == JMP || f == JSR || f == RTS || f == RTE || f == BT ||
                f == BF || f == BTS || f == BFS) {
                e = BlockEnd::Branch;
            } else if (f == TRAPA || f == ILLEGAL || f == SLEEP || f == LDC_SR || f == LDCL_SR) {
                e = BlockEnd::Barrier;
            }
            g_ends[op] = e;
        }
        g_ready = true;
    }
    bool Delayed(uint16 op) {
        using namespace ops;
        const OpFn f = SH3::s_ops[op];
        return f != BT && f != BF && f != TRAPA && f != ILLEGAL && f != SLEEP && f != LDC_SR && f != LDCL_SR;
    }
} // namespace

BlockEnd EndsBlock(uint16_t opcode) {
    if (!g_ready) [[unlikely]] {
        BuildEnds();
    }
    return g_ends[opcode];
}

bool SH3::RecordBlock(uint32 pc, bool found) {
    const uint32 phys = pc & (kRamSize - 1);
    std::vector<uint32> &versions = m_recordedAt[pc];
    if (!IsRam(pc) && !versions.empty()) {
        // (the flash: never another version)
        if (!found) {
            m_recorded[versions[0]].found = false;
        }
        return false;
    }
    // (the same bytes as a version already recorded: the same block, since where it ends is read from them)
    for (uint32 i : versions) {
        Recorded &r = m_recorded[i];
        if (phys + r.bytes.size() <= kRamSize && std::memcmp(ram + phys, r.bytes.data(), r.bytes.size()) == 0) {
            if (!found) {
                r.found = false; // (found by following, and now run)
            }
            return false;
        }
    }
    // (the block's bytes as they are now, by the shared rule)
    std::vector<uint8> bytes;
    uint32 a = pc;
    for (unsigned n = 0; n < kMaxBlockInstructions; n++) {
        const uint16 op = Fetch(a);
        bytes.push_back(static_cast<uint8>(op >> 8)); // (as RAM holds them: big-endian)
        bytes.push_back(static_cast<uint8>(op));
        const BlockEnd end = EndsBlock(op);
        if (end != BlockEnd::No) {
            if (end == BlockEnd::Branch && Delayed(op)) {
                const uint16 slotOp = Fetch(a + 2);
                bytes.push_back(static_cast<uint8>(slotOp >> 8));
                bytes.push_back(static_cast<uint8>(slotOp));
            }
            break;
        }
        a += 2;
    }
    versions.push_back(static_cast<uint32>(m_recorded.size()));
    m_recorded.push_back({pc, found, std::move(bytes)});
    return true;
}

void SH3::FollowBlock(uint32 start, unsigned steps) {
    using namespace ops;
    std::vector<std::pair<uint32, unsigned>> work{{start, steps}};
    while (!work.empty()) {
        const auto [pc, left] = work.back();
        work.pop_back();
        uint32 a = pc;
        uint16 op = 0;
        BlockEnd end = BlockEnd::No;
        for (unsigned n = 0; n < kMaxBlockInstructions; n++, a += 2) {
            op = Fetch(a);
            end = EndsBlock(op);
            if (end != BlockEnd::No) {
                break;
            }
        }
        // Where the CPU can go next from this block's end, as far as the code says (not through a register)
        uint32 next[2];
        int count = 0;
        const OpFn f = SH3::s_ops[op];
        const uint32 near = a + 4 + static_cast<uint32>(static_cast<sint32>(static_cast<sint8>(op & 0xFF)) * 2);
        const uint32 far = a + 4 + static_cast<uint32>((static_cast<sint32>((op & 0xFFF) << 20) >> 20) * 2);
        if (end == BlockEnd::No) {
            next[count++] = a; // (128 instructions: the next block goes on from there)
        } else if (f == BT || f == BF) {
            next[count++] = near;
            next[count++] = a + 2;
        } else if (f == BTS || f == BFS) {
            next[count++] = near;
            next[count++] = a + 4;
        } else if (f == BRA) {
            next[count++] = far;
        } else if (f == BSR) {
            next[count++] = far;
            next[count++] = a + 4; // (where the call returns to)
        } else if (f == BSRF || f == JSR) {
            next[count++] = a + 4;
        } else if (f == TRAPA || f == SLEEP || f == LDC_SR || f == LDCL_SR) {
            next[count++] = a + 2;
        }
        for (int i = 0; i < count; i++) {
            if ((IsRam(next[i]) || IsFlash(next[i])) && !(next[i] & 1) && RecordBlock(next[i], true) && left > 1) {
                work.push_back({next[i], left - 1});
            }
        }
    }
}

void SH3::InterpretBlock() {
    if (recording && (IsRam(PC) || IsFlash(PC))) [[unlikely]] {
        if (RecordBlock(PC, false) && recordStatic) {
            FollowBlock(PC, recordStatic);
        }
    }
    for (unsigned n = 0; n < kMaxBlockInstructions; n++) {
        const uint32 pc = PC;
        const uint16 op = Fetch(pc);
        branched = false;
        at = pc;
        s_ops[op](*this, op);
        cycles += s_cycles[op];
        if (!branched) {
            PC += 2;
        } else if (timing) [[unlikely]] {
            TimeBranch(pc, PC);
        }
        if (EndsBlock(op) != BlockEnd::No) {
            return;
        }
    }
}

SH3::Translation *SH3::Lookup(uint32 pc) {
    if (!IsRam(pc)) [[unlikely]] {
        if (m_flash.empty()) {
            return nullptr;
        }
        const auto it = m_flash.find(pc);
        if (it == m_flash.end()) {
            return nullptr;
        }
        Translation *t = it->second;
        if (t->epoch == UINT32_MAX) {
            // (looked at once: the flash is the game's own, as the translation was made from it)
            t->epoch = 0;
            t->valid = true;
            for (uint32 i = 0; i < t->block->length; i += 2) {
                const uint16 op = Fetch(pc + i);
                t->valid = t->valid && t->block->bytes[i] == static_cast<uint8>(op >> 8) && t->block->bytes[i + 1] == static_cast<uint8>(op);
            }
        }
        return t->valid ? t : nullptr;
    }
    const uint32 phys = pc & (kRamSize - 1), page = phys >> 12;
    std::vector<Translation *> &slots = m_pages[page];
    if (slots.empty()) {
        return nullptr;
    }
    // (an address can have more than one translation: code loaded over other code, each version recorded)
    for (Translation *t = slots[(phys & 0xFFF) >> 1]; t; t = t->next) {
        if (t->block->address != pc) {
            continue;
        }
        const uint32 last = (phys + t->block->length - 1) >> 12;
        const uint32 lastEpoch = last < kPages ? pageEpoch[last] : 0;
        if (t->epoch != pageEpoch[page] || t->epoch2 != lastEpoch) [[unlikely]] {
            t->epoch = pageEpoch[page];
            t->epoch2 = lastEpoch;
            t->valid = phys + t->block->length <= kRamSize && std::memcmp(ram + phys, t->block->bytes, t->block->length) == 0;
        }
        if (t->valid) [[likely]] {
            return t;
        }
    }
    return nullptr;
}

#ifdef SPELUNK_SH2
// The SH-2 games' waits (docs/SLOWDOWN.md, "The SH-2 games' waits"), by Arcade Laoban, from the Switch port. A loop is told by
// its code: loads, one counter in RAM counted up, a test of what was loaded, and a branch back; anything else in it and it
// is no wait. ReadWaitLoop reads it, WaitLoopAhead works its turns out with the timing model off, LoopTurn with it on
bool SH3::ReadWaitLoop(uint32 head, WaitLoop &w) {
    using K = WaitLoop::Kind;
    uint32 pc = head, written = 0, kept = 0, tested = 0;
    int counter = -1, counterAt = -1; // (the register counted in, the one with its address)
    bool counted = false, stored = false, left = false, done = false, test = false;
    auto add = [&](K k, unsigned n, unsigned m, uint32 v) {
        w.ops[w.count++] = {k, static_cast<uint8>(n), static_cast<uint8>(m), v};
    };
    while (!done) {
        if (w.count >= 11) {
            return false;
        }
        const uint16 op = Fetch(pc);
        const unsigned n = (op >> 8) & 15, m = (op >> 4) & 15;
        const uint32 near = pc + 4 + static_cast<uint32>(static_cast<sint32>(static_cast<sint8>(op & 0xFF)) * 2);
        if (left && (op & 0xF000) != 0xA000) {
            return false; // (after the branch out: only BRA back)
        }
        w.cost += s_cycles[op];
        if ((op & 0xF000) == 0xD000 || ((op & 0xF00F) == 0x6002) || ((op & 0xF00F) == 0x6001) || ((op & 0xF00F) == 0x6000)) {
            if (static_cast<int>(n) == counter) {
                return false; // (the counter's register used for something else too)
            }
            if ((op & 0xF000) == 0xD000) {
                add(K::Literal, n, 0, (pc & ~3u) + 4 + (op & 0xFF) * 4);
            } else {
                if (!(written >> m & 1)) {
                    kept |= 1u << m; // (an address the loop must not change)
                }
                add((op & 15) == 2 ? K::Load32 : (op & 15) == 1 ? K::Load16 : K::Load8, n, m, 0);
            }
            written |= 1u << n;
        } else if ((op & 0xF0FF) == 0x7001) {
            // (add #1,Rn: of a long word just loaded)
            if (counter >= 0 || w.count == 0) {
                return false;
            }
            int from = -1;
            for (unsigned i = 0; i < w.count; i++) {
                if (w.ops[i].rn == n && w.ops[i].kind <= K::Load8) {
                    if (from >= 0 || w.ops[i].kind != K::Load32 || w.ops[i].rm == n) {
                        return false;
                    }
                    from = static_cast<int>(i);
                }
                if (w.ops[i].kind != K::Literal && w.ops[i].kind <= K::Load8 && w.ops[i].rm == n) {
                    return false; // (an address too)
                }
            }
            if (from < 0) {
                return false;
            }
            counter = static_cast<int>(n);
            counterAt = w.ops[from].rm;
            counted = true;
            add(K::Count, n, static_cast<unsigned>(from), 0);
        } else if ((op & 0xF00F) == 0x2002) {
            if (!counted || stored || static_cast<int>(m) != counter || static_cast<int>(n) != counterAt) {
                return false;
            }
            stored = true;
            kept |= 1u << n;
            add(K::Store, n, m, 0);
        } else if ((op & 0xF00F) == 0x2008 && n == m) {
            add(K::Test, n, 0, 0);
            tested |= 1u << n;
            test = true;
        } else if ((op & 0xFF00) == 0x8800) {
            add(K::Equal, 0, 0, static_cast<uint32>(static_cast<sint32>(static_cast<sint8>(op & 0xFF))));
            tested |= 1u;
            test = true;
        } else if ((op & 0xF0FF) == 0x4015) {
            add(K::Above, n, 0, 0);
            tested |= 1u << n;
            test = true;
        } else if ((op & 0xFD00) == 0x8900 && test) { // (BT, BF)
            const uint32 onT = (op & 0x0200) ? 0 : 1; // (the T it branches on)
            if (near == head) {
                w.cost += 2; // (taken)
                add(K::Back, 0, 0, onT);
                done = true;
            } else {
                add(K::Leave, 0, 0, onT ^ 1);
                left = true;
            }
        } else if ((op & 0xF000) == 0xA000 && left) {
            const uint32 far = pc + 4 + static_cast<uint32>((static_cast<sint32>(static_cast<uint32>(op & 0xFFF) << 20) >> 20) * 2);
            if (far != head || Fetch(pc + 2) != 0x0009) {
                return false;
            }
            w.cost += s_cycles[0x0009];
            done = true;
        } else {
            return false;
        }
        pc += 2;
    }
    if (counted != stored || (kept & written) != 0 || (counter >= 0 && ((kept | tested) >> counter & 1))) {
        return false;
    }
    // (what is tested comes from memory: the same every turn from the first on)
    return (tested & ~written) == 0;
}

void SH3::WaitLoopAhead(const WaitLoop &w) {
    const uint64 turns = (blockStop - cycles + w.cost - 1) / w.cost; // (those begun under the stop)
    if (turns < 2 || !WaitLoopTurns(w, turns - 1)) {
        return;
    }
    cycles += (turns - 1) * w.cost;
    waitSkips++;
    waitTurnsSkipped += turns - 1;
}

bool SH3::WaitLoopTurns(const WaitLoop &w, uint64 turns) {
    using K = WaitLoop::Kind;
    // One turn, on a copy: does it turn back, and is all it reads plain RAM the counter is not in?
    uint32 r[16];
    std::copy(&R[0], &R[0] + 16, r);
    uint32 words[12], counterWord = 0;
    unsigned read = 0;
    bool t = false, counts = false;
    for (unsigned i = 0; i < w.count; i++) {
        const WaitLoop::Op &o = w.ops[i];
        switch (o.kind) {
        case K::Literal:
            if (IsRam(o.value)) {
                r[o.rn] = Load32(o.value);
                words[read++] = o.value & (kRamSize - 4);
            } else {
                r[o.rn] = static_cast<uint32>(Fetch(o.value)) << 16 | Fetch(o.value + 2); // (the program's ROM)
            }
            break;
        case K::Load32:
        case K::Load16:
        case K::Load8: {
            const uint32 a = r[o.rm];
            if (!IsRam(a) || (o.kind == K::Load32 && (a & 3)) || (o.kind == K::Load16 && (a & 1))) {
                return false;
            }
            if (o.kind == K::Load32) {
                r[o.rn] = Load32(a);
            } else if (o.kind == K::Load16) {
                r[o.rn] = static_cast<uint32>(static_cast<sint32>(static_cast<sint16>(Load16(a))));
            } else {
                r[o.rn] = static_cast<uint32>(static_cast<sint32>(static_cast<sint8>(ram[a & (kRamSize - 1)])));
            }
            words[read++] = a & (kRamSize - 4);
            break;
        }
        case K::Count: break;
        case K::Store:
            counterWord = r[o.rn] & (kRamSize - 4);
            counts = true;
            break;
        case K::Test: t = r[o.rn] == 0; break;
        case K::Equal: t = r[0] == o.value; break;
        case K::Above: t = static_cast<sint32>(r[o.rn]) > 0; break;
        case K::Leave:
        case K::Back:
            if (t != (o.value != 0)) {
                return false; // (the wait is over)
            }
            break;
        }
    }
    if (counts) {
        unsigned same = 0;
        for (unsigned i = 0; i < read; i++) {
            same += words[i] == counterWord;
        }
        if (same != 1 || codeMark[counterWord >> 12]) { // (its own load; a page with translated code: turn by turn)
            return false;
        }
        uint32 v;
        std::memcpy(&v, ram + counterWord, 4);
        v = __builtin_bswap32(__builtin_bswap32(v) + static_cast<uint32>(turns));
        std::memcpy(ram + counterWord, &v, 4); // (the last turn's store notes the page written)
    }
    return true;
}

// A short branch back to `head` was taken, the turn's cycles counted (`cycles`: the next turn's start)
void SH3::LoopTurn(uint32 head) {
    Turning &l = m_turning;
    // (code in RAM: read again once its page has been written)
    const uint32 epoch = IsRam(head) ? pageEpoch[(head & (kRamSize - 1)) >> 12] : 0;
    if (l.head != head || l.epoch != epoch) {
        l.head = head;
        l.epoch = epoch;
        l.loop = WaitLoop{};
        l.wait = mode == Mode::Native && pollSkip && ReadWaitLoop(head, l.loop);
        l.alike = 0;
        l.end = cycles;
        l.cost = 0;
        l.fills = Sh2Timing::fills;
        l.began = Sh2Timing::began;
        return;
    }
    if (!l.wait) {
        return;
    }
    const Sh2Timing &m = sh2Timing;
    const uint64 now = cycles, cost = now - l.end;
    const int64_t times[3] = {m.cacheFree, m.busFree, m.ma};
    const uint32 flags = static_cast<uint32>(static_cast<uint8>(m.loaded)) | static_cast<uint32>(m.memoryBefore) << 8 |
                         static_cast<uint32>(m.readWaited) << 16 | static_cast<uint32>(static_cast<uint8>(m.readArea)) << 24;
    const unsigned began = Sh2Timing::began - l.began;
    // (each time moved with the turn, or was past long before it began and says nothing any more)
    bool alike = cost == l.cost && flags == l.flags && Sh2Timing::fills == l.fills && began <= 8, moves[3] = {};
    for (int i = 0; i < 3; i++) {
        moves[i] = times[i] == l.times[i] + static_cast<int64_t>(cost);
        alike = alike && (moves[i] || (times[i] == l.times[i] && times[i] + 16 <= static_cast<int64_t>(l.end)));
    }
    const int64_t interval = m.RefreshInterval(), length = m.RefreshLength();
    int64_t at[8];
    for (unsigned i = 0; i < began && alike; i++) {
        const unsigned slot = (l.began + i) & 7;
        alike = !Sh2Timing::beganMet[slot];
        at[i] = Sh2Timing::beganAt[slot] + static_cast<int64_t>(cost); // (the next turn's)
    }
    l.alike = alike ? l.alike + 1 : 0;
    uint64 skip = 0;
    if (l.alike >= 2 && !interruptReady && now < blockStop) {
        // (the turns that end under the stop: the block then runs another, as it would have)
        const uint64 most = (blockStop - 1 - now) / cost;
        skip = most;
        if (interval) {
            for (skip = 0; skip < most;) {
                uint64 step = most - skip; // (from here on, before the refresh meets one of the accesses)
                for (unsigned i = 0; i < began; i++) {
                    const int64_t into = (at[i] + static_cast<int64_t>(skip * cost)) % interval;
                    step = into < length ? 0 : std::min<uint64>(step, static_cast<uint64>((interval - 1 - into) / static_cast<int64_t>(cost)) + 1);
                }
                if (!step) {
                    break;
                }
                skip += step;
            }
        }
        if (skip && !WaitLoopTurns(l.loop, skip)) {
            skip = 0;
        }
    }
    if (skip) {
        const uint64 more = skip * cost;
        cycles += more;
        Sh2Timing &t = sh2Timing;
        t.next += static_cast<int64_t>(more);
        t.cacheFree += moves[0] ? static_cast<int64_t>(more) : 0;
        t.busFree += moves[1] ? static_cast<int64_t>(more) : 0;
        t.ma += moves[2] ? static_cast<int64_t>(more) : 0;
        waitSkips++;
        waitTurnsSkipped += skip;
    }
    l.end = cycles;
    l.cost = cost;
    l.times[0] = m.cacheFree;
    l.times[1] = m.busFree;
    l.times[2] = m.ma;
    l.flags = flags;
    l.fills = Sh2Timing::fills;
    l.began = Sh2Timing::began;
}
#endif

// The frame's wait with the timing model off: `sub Rm0,Rn0; cmp/hi Rm1,Rn1; bt/s back; mov.l @Rm3,Rn0` reading a word of
// main RAM (PollTurn's first shape), its translation entered at its first instruction. Without the timing model a
// turn costs its four instructions' cycles (s_cycles, as the translation and the interpreter count them) and nothing
// else, and nothing writes the word while the loop turns (the CPU writes nothing in it; an interrupt, or the board's
// event, is a stop the block's test sees after a turn). So once Rn0 holds the word, as each turn leaves it, every turn
// is alike: the block would turn until its stop, and the turns before its last are worked out here (the cycles; Rn0
// and T stay as they are), the block running the last itself. Native mode only, as the translations are.
// The blitter's wait (PollTurn's second shape) is BlitterWaitAhead's
void SH3::WaitAhead(Translation &t) {
    const uint32 head = t.block->address;
    if (t.wait < 0) {
        const uint16 op0 = Fetch(head), op1 = Fetch(head + 2), op2 = Fetch(head + 4), op3 = Fetch(head + 6);
        t.wait = 0;
        if ((op0 & 0xF00F) == 0x3008 && (op1 & 0xF00F) == 0x3006 && op2 == 0x8DFC && (op3 & 0xF00F) == 0x6002 &&
            t.block->length >= 8) {
            t.n0 = (op0 >> 8) & 15;
            t.m0 = (op0 >> 4) & 15;
            t.n1 = (op1 >> 8) & 15;
            t.m1 = (op1 >> 4) & 15;
            t.m3 = (op3 >> 4) & 15;
            const uint8 n3 = (op3 >> 8) & 15;
            if (n3 == t.n0 && t.m3 != t.n0) {
                t.wait = 1;
                t.waitCost = s_cycles[op0] + s_cycles[op1] + s_cycles[op2] + s_cycles[op3];
            }
        } else if ((op0 & 0xFF0F) == 0x6002 && (op1 & 0xFF00) == 0xC800 && op2 == 0x8DFC && op3 == 0x0009 && t.block->length >= 8) {
            t.m3 = (op0 >> 4) & 15;
            t.mask = op1 & 0xFF;
            if (t.m3 != 0) {
                t.wait = 2;
                t.waitCost = s_cycles[op0] + s_cycles[op1] + s_cycles[op2] + s_cycles[op3];
            }
        }
#ifdef SPELUNK_SH2
        // (waitCost here: the loop's place in m_waitLoops, and one)
        if (WaitLoop w; !t.wait && ReadWaitLoop(head, w)) {
            m_waitLoops.push_back(w);
            t.wait = 3;
            t.waitCost = static_cast<uint32>(m_waitLoops.size());
        }
#endif
        if (!t.wait || !t.waitCost) {
            t.wait = 0;
            return;
        }
    }
    if (!pollSkip || cycles >= blockStop || interruptReady) {
        return;
    }
#ifdef SPELUNK_SH2
    if (t.wait == 3) {
        WaitLoopAhead(m_waitLoops[t.waitCost - 1]);
        return;
    }
#endif
    if (t.wait == 2) {
        BlitterWaitAhead(t);
        return;
    }
    const uint32 address = R[t.m3];
    if (!IsRam(address) || (address & 3) != 0) {
        return;
    }
    uint32 value;
    std::memcpy(&value, ram + (address & (kRamSize - 4)), 4);
    value = __builtin_bswap32(value);
    if (R[t.n0] != value) {
        return; // (not yet as a turn leaves it)
    }
    const uint32 r0 = value - R[t.m0];
    const uint32 rn = t.n1 == t.n0 ? r0 : R[t.n1], rm = t.m1 == t.n0 ? r0 : R[t.m1];
    if (!(rn > rm)) {
        return; // (the loop ends at its first turn: the block runs it)
    }
    // (the turns the block would run: each begun under the stop; all but the last)
    const uint64 turns = (blockStop - cycles + t.waitCost - 1) / t.waitCost;
    if (turns < 2) {
        return;
    }
    cycles += (turns - 1) * t.waitCost;
    T = 1;
    waitSkips++;
    waitTurnsSkipped += turns - 1;
}

// The blitter's wait with the timing model off: `mov.l @Rm,R0; tst #mask,R0; bt/s back; nop`, reading the blitter's
// status at each turn's first cycle until it says the list is done. A turn changes R0 and T alone, and the next turn
// sets both again, so a turn whose read says busy leaves nothing but its cycles. The turns under the block's stop
// whose reads are still busy (Bus::ReadSteady: true up to a cycle and at every one before it) are counted here, always
// but the last, which the block runs itself and so leaves R0, T and the status as it would have
void SH3::BlitterWaitAhead(const Translation &t) {
    const uint32 address = R[t.m3];
    if ((address & 3) != 0 || address >= 0xE0000000u || IsRam(address) || (address & 0x1C000000u) == 0x04000000u) {
        return;
    }
    const uint32 board = address & 0x1FFFFFFFu;
    const uint64 turns = (blockStop - cycles + t.waitCost - 1) / t.waitCost; // (begun under the stop)
    if (turns < 2) {
        return;
    }
    // (the read the block's first turn makes, at the same cycle: made twice it gives and leaves the same)
    if (!bus->ReadSteady(board, cycles) || (bus->Read(board, 4) & t.mask) != 0) {
        return; // (not the blitter's status, or its list is done: the block runs the turn)
    }
    auto busy = [&](uint64 turn) { return bus->ReadSteady(board, cycles + (turn - 1) * t.waitCost); };
    uint64 skip = turns - 1;
    if (!busy(skip)) {
        uint64 over = skip; // (the last turn that reads busy, by halving: turn 1 does, `over` does not)
        skip = 1;
        while (over - skip > 1) {
            const uint64 mid = skip + (over - skip) / 2;
            (busy(mid) ? skip : over) = mid;
        }
    }
    cycles += skip * t.waitCost;
    waitSkips++;
    waitTurnsSkipped += skip;
    waitStatusTurns += skip;
}

bool SH3::KeepQuick(Quick &quick, const Translation &t) {
    const uint32 pc = t.block->address;
    if (!IsRam(pc)) {
        return false;
    }
    const uint32 first = (pc & (kRamSize - 1)) >> 12, last = ((pc & (kRamSize - 1)) + t.block->length - 1) >> 12;
    if (last >= kPages || (!m_nativePages.empty() && m_nativePages[first])) {
        return false;
    }
    quick = {pc, t.epoch, t.epoch2, static_cast<uint16>(first), static_cast<uint16>(last), t.block->run};
    return true;
}

void SH3::RunBlocks(uint64 stop) {
    blockStop = stop;
    if (mode == Mode::Native) {
        while (cycles < blockStop && !interruptReady && !sleeping) {
            if (stopPc != 0xFFFFFFFFu) [[unlikely]] {
                if ((PC & 0x1FFFFFFFu) == (stopPc & 0x1FFFFFFFu)) {
                    stopPc = 0xFFFFFFFFu;
                    if (onStopPc) {
                        onStopPc();
                    }
                }
            }
            // (the block run from here last, its pages not written since: its translation again, with no C++ at its page)
            const uint32 pc = PC;
            const uint32 qi = pc >> 1 & (kQuick - 1);
            Quick &quick = m_quick[qi];
            if (quick.pc == pc && quick.epoch == pageEpoch[quick.page] && quick.epoch2 == pageEpoch[quick.page2] && timing) [[likely]] {
                quick.run(*this);
                nativeBlocks++;
                continue;
            }
            if (!timing && quick.pc == pc && quick.epoch == pageEpoch[quick.page] && quick.epoch2 == pageEpoch[quick.page2]) [[unlikely]] {
                // (with the timing model off too: the translation's wait turns are worked out before the block runs)
                if (Translation *t = m_quickTranslation[qi]) {
                    if (t->wait != 0) [[unlikely]] {
                        WaitAhead(*t);
                    }
                    quick.run(*this);
                    nativeBlocks++;
                    continue;
                }
            }
            if (RunNativeCall()) [[unlikely]] {
                continue;
            }
            if (Translation *t = Lookup(PC)) [[likely]] {
                if (KeepQuick(quick, *t)) {
                    m_quickTranslation[qi] = t;
                }
                if (!timing && t->wait != 0) [[unlikely]] {
                    WaitAhead(*t);
                }
                t->block->run(*this);
                nativeBlocks++;
            } else {
                if (countInterpreted) [[unlikely]] {
                    m_interpretedAt[PC]++;
                }
                InterpretBlock();
                interpretedBlocks++;
            }
        }
        return;
    }
    while (cycles < blockStop && !interruptReady && !sleeping) {
        if (stopPc != 0xFFFFFFFFu && (PC & 0x1FFFFFFFu) == (stopPc & 0x1FFFFFFFu)) [[unlikely]] {
            stopPc = 0xFFFFFFFFu;
            if (onStopPc) {
                onStopPc();
            }
        }
        if (RunNativeCall()) [[unlikely]] {
            continue;
        }
        InterpretBlock();
        interpretedBlocks++;
    }
}

void SH3::RunOneBlock(bool native) {
    if (native && RunNativeCall()) {
        return;
    }
    if (mode == Mode::Native) {
        if (Translation *t = Lookup(PC)) {
            t->block->run(*this);
            nativeBlocks++;
            return;
        }
    }
    InterpretBlock();
    interpretedBlocks++;
}

#ifndef SPELUNK_SH2
// The timing events of the translated blocks made ready (machine/bus_timing.h, TimingSite): once, as the translations
// are the program's. Each reads its code from its block's own bytes; one that would read outside them is left to the
// paths' memo
static bool ReadySites(const NativeBlock *blocks, size_t count) {
    for (size_t i = 0; i < count; i++) {
        const NativeBlock &b = blocks[i];
        for (uint32 k = 0; k < b.siteCount; k++) {
            TimingSite &site = b.sites[k];
            bool outside = false;
            Sh3Timing::Ready(site, b.address, [&](uint32 p) -> uint16 {
                const uint32 d = p - b.address;
                if (d >= b.length) {
                    outside = true;
                    return 0;
                }
                return static_cast<uint16>(b.bytes[d] << 8 | b.bytes[d + 1]);
            });
            if (outside) {
                site.from = TimingSite::kNever;
            }
        }
    }
    return true;
}
#endif

void SH3::InstallTranslations() {
    size_t count = 0;
    const NativeBlock *blocks = NativeBlocks(count);
#ifndef SPELUNK_SH2
    static const bool ready = ReadySites(blocks, count);
    (void)ready;
#endif
    m_quick.assign(kQuick, Quick{});
    m_quickTranslation.assign(kQuick, nullptr);
    m_translations.assign(count, Translation{});
    m_flash.clear();
    for (size_t i = 0; i < count; i++) {
        Translation &t = m_translations[i];
        t.block = &blocks[i];
        if (!IsRam(blocks[i].address)) {
            m_flash[blocks[i].address] = &t;
            continue;
        }
        const uint32 phys = blocks[i].address & (kRamSize - 1);
        const uint32 first = phys >> 12, last = (phys + blocks[i].length - 1) >> 12;
        for (uint32 p = first; p <= last && p < kPages; p++) {
            codeMark[p] = 1;
        }
        std::vector<Translation *> &slots = m_pages[first];
        if (slots.empty()) {
            slots.assign(2048, nullptr);
        }
        Translation *&head = slots[(phys & 0xFFF) >> 1];
        t.next = head;
        head = &t;
    }
}

void SH3::NoteRamWrite(uint32 a, uint32 length) {
    if (!length) {
        return;
    }
    const uint32 first = (a & (kRamSize - 1)) >> 12, last = ((a & (kRamSize - 1)) + length - 1) >> 12;
    for (uint32 p = first; p <= last && p < kPages; p++) {
        if (codeMark[p]) {
            ++pageEpoch[p];
        }
    }
}

void SH3::SaveRecording(const char *path) const {
    FILE *out = fopen(path, "w");
    if (!out) {
        return;
    }
    for (const Recorded &r : m_recorded) {
        fprintf(out, "%08X ", r.pc);
        for (uint8 b : r.bytes) {
            fprintf(out, "%02X", b);
        }
        fputs(r.found ? " found\n" : "\n", out);
    }
    fclose(out);
}

void SH3::SaveInterpreted(const char *path) {
    FILE *out = fopen(path, "w");
    if (!out) {
        return;
    }
    std::vector<std::pair<uint64, uint32>> order;
    for (const auto &[pc, n] : m_interpretedAt) {
        order.push_back({n, pc});
    }
    std::sort(order.begin(), order.end(), [](const auto &x, const auto &y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
    for (const auto &[n, pc] : order) {
        // (stale: a translation of another version of the code there; none: never recorded)
        bool translated = false;
        if (IsRam(pc)) {
            const uint32 phys = pc & (kRamSize - 1);
            const std::vector<Translation *> &slots = m_pages[phys >> 12];
            for (Translation *t = slots.empty() ? nullptr : slots[(phys & 0xFFF) >> 1]; t; t = t->next) {
                translated |= t->block->address == pc;
            }
        }
        fprintf(out, "%08X %llu %s\n", pc, static_cast<unsigned long long>(n), translated ? "stale" : "none");
    }
    fclose(out);
}

} // namespace spelunk

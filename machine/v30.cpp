// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
//
// The NEC V30 (machine/v30.h). What the instructions do is machine/v25.cpp's (checked against recordings of a V20), put in
// the order the V30 makes its bus cycles; the time they take is machine/v30_times.h's, through the queue and the bus here.
//
// How the bus and the queue work (from the same recordings, and nuV30's written measurements, docs/facts/biu_model.md):
// a bus cycle is four clocks; a fetch is a word at an even address (a byte at an odd one), begun when the bus is free and
// the queue has room for a word, and never cut short; its bytes can be taken five clocks after it began; a read or a write
// waits for the cycle under way, and keeps a fetch from beginning just before it; a jump empties the queue.
#include "v30.h"

#include <algorithm>
#include <cstring>

#include "../runtime/state.h"

namespace spelunk {

namespace {
    constexpr unsigned kVecDivide = 0, kVecTrap = 1, kVecBrkv = 4, kVecBound = 5;

    // The bus's clocks (tools/v30test fits them: see there)
#ifndef V30_TUNE
#define V30_TUNE constexpr
#endif
    V30_TUNE int kReady = 5; // a fetch's beginning to its bytes' being ready
    V30_TUNE int kRoom = 2;  // room for a word to the fetch's beginning
    V30_TUNE int kReserve = 2; // no fetch begins later than this before a read or a write
    V30_TUNE int kIdle = 2; // a cycle's end to the next one's beginning, if that one did not follow at once
    constexpr unsigned kIrqLead = 3; // an interrupt is taken after an instruction if it was asked for this long before its end
    constexpr unsigned kPrefix = 2, kModRm = 1, kSecond = 2;

    struct Times {
        uint16_t opcode;
        uint8_t group, mode, jumped, count;
        uint8_t gaps[14], bus[14];
    };
    const Times kTimes[] = {
#include "v30_times.h"
    };
    constexpr unsigned kForms = 0x200 * 8 * 5 * 2;
    struct Lookup {
        uint16_t row[kForms];
        void Copy(unsigned from, unsigned to) {
            std::copy_n(row + from * 8 * 5 * 2, 8 * 5 * 2, row + to * 8 * 5 * 2);
        }
        Lookup() {
            memset(row, 0, sizeof(row));
            for (unsigned i = 0; i < sizeof(kTimes) / sizeof(kTimes[0]); i++) {
                const Times &t = kTimes[i];
                for (unsigned g = t.group == 8 ? 0 : t.group; g <= (t.group == 8 ? 7u : t.group); g++) {
                    row[((t.opcode * 8u + g) * 5 + t.mode) * 2 + t.jumped] = static_cast<uint16_t>(i + 1);
                }
            }
            // The recordings have one register of the eight in each of these (INC, DEC, PUSH, POP, MOV of a byte and of a word),
            // and 80 for 82, which is the same: the others take the same clocks
            for (const unsigned first : {0x40u, 0x48u, 0x50u, 0x58u, 0xB0u, 0xB8u}) {
                for (unsigned r = 1; r < 8; r++) {
                    Copy(first, first + r);
                }
            }
            Copy(0x80, 0x82);
        }
    };
    const Lookup &Forms() {
        static const Lookup lookup;
        return lookup;
    }

    bool Parity8(uint32_t v) {
        v &= 0xFF;
        v ^= v >> 4;
        v ^= v >> 2;
        v ^= v >> 1;
        return !(v & 1);
    }
} // namespace

bool V30::Timed(unsigned opcode) {
    const uint16_t *row = Forms().row + opcode * 8 * 5 * 2;
    return std::any_of(row, row + 8 * 5 * 2, [](uint16_t r) { return r != 0; });
}

V30::V30(V30Bus &bus)
    : m_bus(bus) {
    memset(&m_s, 0, sizeof(m_s));
    memset(&m_t, 0, sizeof(m_t));
    Forms();
    Reset();
}

void V30::Reset() {
    const uint8_t irq = m_s.irq;
    const uint64_t at = m_s.irqAt;
    memset(&m_s, 0, sizeof(m_s));
    m_s.irq = irq;
    m_s.irqAt = at;
    m_s.seg[PS] = 0xFFFF;
    memset(&m_t, 0, sizeof(m_t));
    m_t.at = m_t.busFree = m_t.space = cycles;
}

uint16_t V30::Psw() const {
    return static_cast<uint16_t>(m_s.cf | 2 | (m_s.pf << 2) | (m_s.af << 4) | (m_s.zf << 6) | (m_s.sf << 7) | (m_s.tf << 8) |
                                 (m_s.ie << 9) | (m_s.df << 10) | (m_s.of << 11) | 0xF000);
}

void V30::SetPsw(uint16_t f) {
    m_s.cf = f & 1;
    m_s.pf = (f >> 2) & 1;
    m_s.af = (f >> 4) & 1;
    m_s.zf = (f >> 6) & 1;
    m_s.sf = (f >> 7) & 1;
    m_s.tf = (f >> 8) & 1;
    m_s.ie = (f >> 9) & 1;
    m_s.df = (f >> 10) & 1;
    m_s.of = (f >> 11) & 1;
}

// ---- the bus and the queue ----------------------------------------------------------------------------------------

// When a cycle asked for at `ask` begins: at once after one that ends there or later, or two clocks after its end or more
uint64_t V30::BusAt(uint64_t ask) const {
    return ask <= m_t.busFree ? m_t.busFree : std::max(ask, m_t.busFree + kIdle);
}

uint64_t V30::NextFetch() const {
    return BusAt(m_t.space + kRoom);
}

// Every fetch that begins by `to`
void V30::FillQueue(uint64_t to) {
    while (m_t.count <= 4) {
        const uint64_t t = NextFetch();
        if (t > to) {
            return;
        }
        StartFetchAt(t);
    }
}

void V30::StartFetchAt(uint64_t t) {
    const unsigned n = m_t.fetch & 1 ? 1 : 2;
    for (unsigned i = 0; i < n; i++) {
        m_t.ready[(m_t.head + m_t.count++) & 7] = t + kReady;
    }
    m_t.fetch = (m_t.fetch + n) & 0xFFFF;
    m_t.busFree = t + 4;
}

// (`poll`: a wait for a byte is in steps of two clocks)
void V30::TakeByte(uint64_t soonest, bool poll) {
    FillQueue(soonest);
    if (!m_t.count) {
        StartFetchAt(NextFetch());
    }
    const uint64_t ready = m_t.ready[m_t.head];
    m_t.at = std::max(soonest, ready);
    if (poll && ready > soonest && ((ready - soonest) & 1)) {
        m_t.at++;
    }
    FillQueue(m_t.at);
    m_t.head = (m_t.head + 1) & 7;
    if (m_t.count-- == 5) {
        m_t.space = m_t.at;
    }
}

// When the instruction's next bus cycle begins: it waits for a fetch under way, and keeps one from beginning just before it
uint64_t V30::BusFrom() {
    const unsigned last = m_gap < m_gapCount ? m_busGaps[m_gap] : kReserve;
    const uint64_t ask = m_t.at + Gap();
    if (last != 15) {
        FillQueue(ask - std::min<uint64_t>(ask, last));
    }
    return BusAt(ask);
}

// A read's or a write's bus cycle (two, for a word at an odd address)
void V30::Bus(uint32_t address, bool word) {
    m_t.at = BusFrom();
    m_oddWord = word && (address & 1);
    if (m_oddWord) {
        m_t.at += 4;
    }
    m_t.busFree = m_t.at + 4;
}

void V30::Form(unsigned opcode, unsigned group, unsigned mode) {
    m_form = ((opcode * 8 + group) * 5 + mode) * 2;
    const uint16_t *row = &Forms().row[m_form];
    const unsigned i = row[0] ? row[0] : row[1];
    m_gaps = i ? kTimes[i - 1].gaps : nullptr;
    m_busGaps = i ? kTimes[i - 1].bus : nullptr;
    m_gapCount = i ? kTimes[i - 1].count : 0;
}

// The clocks to the next event, with what the operands added
unsigned V30::Gap() {
    unsigned n = 4;
    if (m_gap < m_gapCount) {
        n = m_gaps[m_gap++];
    }
    n += m_more;
    m_more = 0;
    return n;
}

void V30::SetGaps(std::initializer_list<uint8_t> gaps) {
    m_gapCount = 0;
    for (const uint8_t g : gaps) {
        m_ownBus[m_gapCount] = kReserve;
        m_own[m_gapCount++] = g;
    }
    m_gaps = m_own;
    m_busGaps = m_ownBus;
    m_gap = 0;
}

// The instruction jumps (or takes an interrupt): the rest of its clocks are those of the form that does
void V30::TakeJump() {
    m_jumped = true;
    const unsigned i = Forms().row[m_form | 1];
    if (i && m_gaps != m_own) {
        m_gaps = kTimes[i - 1].gaps;
        m_busGaps = kTimes[i - 1].bus;
        m_gapCount = kTimes[i - 1].count;
    }
}

void V30::Flush() {
    const unsigned last = m_gap < m_gapCount ? m_busGaps[m_gap] : 15;
    const uint64_t ask = m_t.at + Gap();
    if (last != 15) {
        FillQueue(ask - std::min<uint64_t>(ask, last)); // (fetches of the old place, for nothing)
    }
    const uint64_t t = std::max(ask, m_t.busFree);
    m_t.head = m_t.count = 0;
    m_t.fetch = m_s.ip;
    m_t.space = t - std::min<uint64_t>(t, kRoom);
    StartFetchAt(t);
    cycles = t + kReady;
}

bool V30::Asked(uint64_t at) const {
    return m_s.irq && at >= m_s.irqAt + kIrqLead;
}

void V30::Idle(uint64_t until) {
    cycles = until;
}

void V30::SetQueue(unsigned bytes, uint64_t busFree) {
    m_t.head = 0;
    m_t.count = static_cast<uint8_t>(bytes);
    for (uint64_t &r : m_t.ready) {
        r = 0;
    }
    m_t.fetch = (m_s.ip + bytes) & 0xFFFF;
    m_t.at = cycles;
    m_t.space = busFree - std::min<uint64_t>(busFree, kRoom);
    m_t.busFree = busFree;
}

uint64_t V30::NextOpcode() {
    const Timing keep = m_t;
    TakeByte(cycles);
    const uint64_t t = m_t.at;
    m_t = keep;
    return t;
}

uint8_t V30::Rd8(uint32_t a) {
    Bus(a, false);
    return m_bus.Read8(a);
}
void V30::Wr8(uint32_t a, uint8_t v) {
    Bus(a, false);
    m_bus.Write8(a, v);
}
// (a word's second byte wraps in its segment)
uint16_t V30::Rd16S(uint32_t base, uint16_t off) {
    const uint32_t a = (base + off) & 0xFFFFF;
    Bus(a, true);
    if (!(a & 1)) {
        return m_bus.Read16(a);
    }
    m_t.at -= 4;
    const uint8_t low = m_bus.Read8(a);
    m_t.at += 4;
    return static_cast<uint16_t>(low | (m_bus.Read8((base + static_cast<uint16_t>(off + 1)) & 0xFFFFF) << 8));
}
void V30::Wr16S(uint32_t base, uint16_t off, uint16_t v) {
    const uint32_t a = (base + off) & 0xFFFFF;
    Bus(a, true);
    if (!(a & 1)) {
        m_bus.Write16(a, v);
        return;
    }
    m_t.at -= 4;
    m_bus.Write8(a, static_cast<uint8_t>(v));
    m_t.at += 4;
    m_bus.Write8((base + static_cast<uint16_t>(off + 1)) & 0xFFFFF, static_cast<uint8_t>(v >> 8));
}
uint8_t V30::In8(uint16_t port) {
    Bus(port, false);
    return m_bus.In8(port);
}
uint16_t V30::In16(uint16_t port) {
    Bus(port, true);
    const unsigned back = port & 1 ? 4 : 0;
    m_t.at -= back;
    const uint8_t low = m_bus.In8(port);
    m_t.at += back;
    return static_cast<uint16_t>(low | (m_bus.In8(static_cast<uint16_t>(port + 1)) << 8));
}
void V30::Out8(uint16_t port, uint8_t v) {
    Bus(port, false);
    m_bus.Out8(port, v);
}
void V30::Out16(uint16_t port, uint16_t v) {
    Bus(port, true);
    const unsigned back = port & 1 ? 4 : 0;
    m_t.at -= back;
    m_bus.Out8(port, static_cast<uint8_t>(v));
    m_t.at += back;
    m_bus.Out8(static_cast<uint16_t>(port + 1), static_cast<uint8_t>(v >> 8));
}

uint32_t V30::Lin(int seg, uint16_t off) const {
    if (m_segOverride >= 0 && seg != DS1) {
        seg = m_segOverride;
    }
    return ((static_cast<uint32_t>(m_s.seg[seg]) << 4) + off) & 0xFFFFF;
}

uint8_t V30::Byte() {
    const uint8_t v = m_bus.Fetch8(((static_cast<uint32_t>(m_s.seg[PS]) << 4) + m_s.ip) & 0xFFFFF);
    m_s.ip++;
    return v;
}
uint8_t V30::Fetch8() {
    const bool each = m_gap < m_gapCount && m_busGaps[m_gap];
    const unsigned gap = Gap();
    TakeByte(m_t.at + gap, gap == 2 && !each);
    return Byte();
}
uint16_t V30::Fetch16() {
    const uint8_t low = Fetch8();
    return static_cast<uint16_t>(low | (Fetch8() << 8));
}

void V30::Push(uint16_t v) {
    SetW(SP, static_cast<uint16_t>(W(SP) - 2));
    Wr16S(static_cast<uint32_t>(Sg(SS)) << 4, W(SP), v);
}
uint16_t V30::Pop() {
    const uint16_t v = Rd16S(static_cast<uint32_t>(Sg(SS)) << 4, W(SP));
    SetW(SP, static_cast<uint16_t>(W(SP) + 2));
    return v;
}

// ---- operands -----------------------------------------------------------------------------------------------------

V30::Rm V30::DecodeRm(unsigned opcode, bool address) {
    Rm m{};
    TakeByte(m_t.at + kModRm);
    m.modrm = Byte();
    m.reg = (m.modrm >> 3) & 7;
    m.rm = m.modrm & 7;
    const unsigned mod = m.modrm >> 6;
    m.isReg = mod == 3;
    m_gap = opcode >= 0x100 ? 2 : 1;
    Form(opcode, m.reg, mod == 3 ? 4 : mod == 0 ? (m.rm == 6 ? 1 : 0) : mod + 1);
    if (m.isReg || !address) {
        return m;
    }
    uint16_t off = 0;
    int seg = DS0;
    switch (m.rm) {
    case 0: off = W(BW) + W(IX); break;
    case 1: off = W(BW) + W(IY); break;
    case 2: off = W(BP) + W(IX); seg = SS; break;
    case 3: off = W(BP) + W(IY); seg = SS; break;
    case 4: off = W(IX); break;
    case 5: off = W(IY); break;
    case 6: off = W(BP); seg = SS; break;
    default: off = W(BW); break;
    }
    if (mod == 0 && m.rm == 6) {
        off = Fetch16();
        seg = DS0;
    } else if (mod == 1) {
        off = static_cast<uint16_t>(off + static_cast<int8_t>(Fetch8()));
    } else if (mod == 2) {
        off = static_cast<uint16_t>(off + Fetch16());
    }
    m.off = off;
    m.base = Lin(seg, 0);
    m.addr = (m.base + off) & 0xFFFFF;
    return m;
}

uint8_t V30::GetRm8(const Rm &m) {
    return m.isReg ? B(m.rm) : Rd8(m.addr);
}

uint16_t V30::GetRm16(const Rm &m) {
    return m.isReg ? W(m.rm) : Rd16S(m.base, m.off);
}

void V30::PutRm8(const Rm &m, uint8_t v) {
    if (m.isReg) {
        SetB(m.rm, v);
    } else {
        Wr8(m.addr, v);
    }
}

void V30::PutRm16(const Rm &m, uint16_t v) {
    if (m.isReg) {
        SetW(m.rm, v);
    } else {
        Wr16S(m.base, m.off, v);
    }
}

uint16_t V30::GetRmNext16(const Rm &m) {
    return Rd16S(m.base, static_cast<uint16_t>(m.off + 2));
}

// ---- flags and the ALU --------------------------------------------------------------------------------------------

void V30::SetSzp8(uint32_t r) {
    m_s.sf = (r >> 7) & 1;
    m_s.zf = (r & 0xFF) == 0;
    m_s.pf = Parity8(r);
}

void V30::SetSzp16(uint32_t r) {
    m_s.sf = (r >> 15) & 1;
    m_s.zf = (r & 0xFFFF) == 0;
    m_s.pf = Parity8(r);
}

uint32_t V30::Alu8(int op, uint32_t d, uint32_t s) {
    uint32_t r = 0;
    switch (op) {
    case 0:
    case 2: {
        const uint32_t c = (op == 2) ? m_s.cf : 0;
        r = d + s + c;
        m_s.cf = (r >> 8) & 1;
        m_s.of = ((r ^ s) & (r ^ d) & 0x80) != 0;
        m_s.af = ((r ^ s ^ d) & 0x10) != 0;
        break;
    }
    case 3:
    case 5:
    case 7: {
        const uint32_t c = (op == 3) ? m_s.cf : 0;
        r = d - s - c;
        m_s.cf = (r >> 8) & 1;
        m_s.of = ((d ^ s) & (d ^ r) & 0x80) != 0;
        m_s.af = ((r ^ s ^ d) & 0x10) != 0;
        break;
    }
    case 1:
        r = d | s;
        m_s.cf = m_s.of = m_s.af = 0;
        break;
    case 4:
        r = d & s;
        m_s.cf = m_s.of = m_s.af = 0;
        break;
    default:
        r = d ^ s;
        m_s.cf = m_s.of = m_s.af = 0;
        break;
    }
    SetSzp8(r);
    return r & 0xFF;
}

uint32_t V30::Alu16(int op, uint32_t d, uint32_t s) {
    uint32_t r = 0;
    switch (op) {
    case 0:
    case 2: {
        const uint32_t c = (op == 2) ? m_s.cf : 0;
        r = d + s + c;
        m_s.cf = (r >> 16) & 1;
        m_s.of = ((r ^ s) & (r ^ d) & 0x8000) != 0;
        m_s.af = ((r ^ s ^ d) & 0x10) != 0;
        break;
    }
    case 3:
    case 5:
    case 7: {
        const uint32_t c = (op == 3) ? m_s.cf : 0;
        r = d - s - c;
        m_s.cf = (r >> 16) & 1;
        m_s.of = ((d ^ s) & (d ^ r) & 0x8000) != 0;
        m_s.af = ((r ^ s ^ d) & 0x10) != 0;
        break;
    }
    case 1:
        r = d | s;
        m_s.cf = m_s.of = m_s.af = 0;
        break;
    case 4:
        r = d & s;
        m_s.cf = m_s.of = m_s.af = 0;
        break;
    default:
        r = d ^ s;
        m_s.cf = m_s.of = m_s.af = 0;
        break;
    }
    SetSzp16(r);
    return r & 0xFFFF;
}

uint32_t V30::ShiftRotate(int op, uint32_t v, unsigned count, bool word) {
    const uint32_t sign = word ? 0x8000 : 0x80;
    const uint32_t mask = word ? 0xFFFF : 0xFF;
    for (unsigned i = 0; i < count; i++) {
        const uint32_t before = v;
        const uint32_t carry = m_s.cf;
        switch (op) {
        case 0:
            m_s.cf = (v & sign) != 0;
            v = (v << 1) | m_s.cf;
            break;
        case 1:
            m_s.cf = v & 1;
            v = (v >> 1) | (m_s.cf ? sign : 0);
            break;
        case 2:
            m_s.cf = (v & sign) != 0;
            v = (v << 1) | carry;
            break;
        case 3:
            m_s.cf = v & 1;
            v = (v >> 1) | (carry ? sign : 0);
            break;
        case 4:
        case 6:
            m_s.cf = (v & sign) != 0;
            v <<= 1;
            break;
        case 5:
            m_s.cf = v & 1;
            v >>= 1;
            break;
        default:
            m_s.cf = v & 1;
            v = (v >> 1) | (v & sign);
            break;
        }
        v &= mask;
        m_s.of = (op == 7) ? 0 : (((before ^ v) & sign) != 0);
    }
    if (count && op >= 4) {
        m_s.af = 0;
        if (word) {
            SetSzp16(v);
        } else {
            SetSzp8(v);
        }
    }
    return v;
}

bool V30::Condition(int cc) const {
    bool r = false;
    switch (cc >> 1) {
    case 0: r = m_s.of; break;
    case 1: r = m_s.cf; break;
    case 2: r = m_s.zf; break;
    case 3: r = m_s.cf || m_s.zf; break;
    case 4: r = m_s.sf; break;
    case 5: r = m_s.pf; break;
    case 6: r = m_s.sf != m_s.of; break;
    default: r = m_s.zf || (m_s.sf != m_s.of); break;
    }
    return (cc & 1) ? !r : r;
}

void V30::Div8(const Rm &m, bool isSigned) {
    const uint8_t d = GetRm8(m);
    const uint16_t aw = W(AW);
    if (isSigned) {
        uint32_t q, r;
        if (SignedDivide(static_cast<int16_t>(aw), static_cast<int8_t>(d), 8, q, r)) {
            SetB(0, static_cast<uint8_t>(q));
            SetB(4, static_cast<uint8_t>(r));
        }
        return;
    }
    // (the flags are those of the test for a quotient that does not fit)
    Alu8(5, aw >> 8, d);
    if (!m_s.cf) {
        DivideError();
        return;
    }
    SetB(0, static_cast<uint8_t>(aw / d));
    SetB(4, static_cast<uint8_t>(aw % d));
}

void V30::Div16(const Rm &m, bool isSigned) {
    const uint16_t d = GetRm16(m);
    const uint32_t a = (static_cast<uint32_t>(W(DW)) << 16) | W(AW);
    if (isSigned) {
        uint32_t q, r;
        if (SignedDivide(static_cast<int32_t>(a), static_cast<int16_t>(d), 16, q, r)) {
            SetW(AW, static_cast<uint16_t>(q));
            SetW(DW, static_cast<uint16_t>(r));
        }
        return;
    }
    Alu16(5, a >> 16, d);
    if (!m_s.cf) {
        DivideError();
        return;
    }
    SetW(AW, static_cast<uint16_t>(a / d));
    SetW(DW, static_cast<uint16_t>(a % d));
}

// DIV: on the magnitudes, the signs put on after. False: it trapped, at once for a divisor of 0 or a high half too big for it,
// or once the quotient is known not to fit (-128 and -32768 do not)
bool V30::SignedDivide(int64_t a, int64_t d, unsigned bits, uint32_t &q, uint32_t &r) {
    const uint32_t size = static_cast<uint32_t>(a < 0 ? -a : a), by = static_cast<uint32_t>(d < 0 ? -d : d);
    Clk(a < 0 ? 3 : 0);
    if (bits == 8) {
        Alu8(5, (size >> 8) & 0xFF, by);
    } else {
        Alu16(5, size >> 16, by);
    }
    if (!m_s.cf) {
        DivideError();
        return false;
    }
    q = size / by;
    r = size % by;
    m_s.cf = m_s.af = m_s.of = 0;
    if (bits == 8) {
        SetSzp8(q);
    } else {
        SetSzp16(q);
    }
    if (q >= 1u << (bits - 1)) {
        Clk(bits == 8 ? 15 : 23);
        DivideError();
        return false;
    }
    q = (a < 0) != (d < 0) ? 0 - q : q;
    r = a < 0 ? 0 - r : r;
    return true;
}

void V30::GroupFE() {
    const Rm m = DecodeRm(0xFE);
    const uint32_t v = GetRm8(m);
    if (m.reg == 0 || m.reg == 1) {
        const bool inc = m.reg == 0;
        const uint32_t r = inc ? v + 1 : v - 1;
        m_s.of = inc ? (v == 0x7F) : (v == 0x80);
        m_s.af = ((r ^ v ^ 1) & 0x10) != 0;
        SetSzp8(r);
        PutRm8(m, static_cast<uint8_t>(r));
    }
}

void V30::Group80(uint8_t opcode) {
    const Rm m = DecodeRm(opcode);
    const int op = m.reg;
    if (opcode & 1) {
        const uint32_t d = GetRm16(m); // (read before the immediate is taken)
        const uint32_t imm =
            opcode == 0x83 ? static_cast<uint16_t>(static_cast<int16_t>(static_cast<int8_t>(Fetch8()))) : Fetch16();
        const uint32_t r = Alu16(op, d, imm);
        if (op != 7) {
            PutRm16(m, static_cast<uint16_t>(r));
        }
    } else {
        const uint32_t d = GetRm8(m);
        const uint32_t r = Alu8(op, d, Fetch8());
        if (op != 7) {
            PutRm8(m, static_cast<uint8_t>(r));
        }
    }
}

void V30::GroupF6(bool word) {
    const Rm m = DecodeRm(word ? 0xF7 : 0xF6);
    switch (m.reg) {
    case 0:
    case 1: // TEST (1 is an alias)
        if (word) {
            const uint32_t a = GetRm16(m);
            const uint32_t r = a & Fetch16();
            m_s.cf = m_s.of = m_s.af = 0;
            SetSzp16(r);
        } else {
            const uint32_t a = GetRm8(m);
            const uint32_t r = a & Fetch8();
            m_s.cf = m_s.of = m_s.af = 0;
            SetSzp8(r);
        }
        break;
    case 2:
        if (word) {
            PutRm16(m, static_cast<uint16_t>(~GetRm16(m)));
        } else {
            PutRm8(m, static_cast<uint8_t>(~GetRm8(m)));
        }
        break;
    case 3:
        if (word) {
            PutRm16(m, static_cast<uint16_t>(Alu16(5, 0, GetRm16(m))));
        } else {
            PutRm8(m, static_cast<uint8_t>(Alu8(5, 0, GetRm8(m))));
        }
        break;
    case 4: // MULU
        if (word) {
            const uint32_t r = static_cast<uint32_t>(W(AW)) * GetRm16(m);
            SetW(AW, static_cast<uint16_t>(r));
            SetW(DW, static_cast<uint16_t>(r >> 16));
            m_s.cf = m_s.of = (r >> 16) != 0;
        } else {
            const uint32_t r = static_cast<uint32_t>(B(0)) * GetRm8(m);
            SetW(AW, static_cast<uint16_t>(r));
            m_s.cf = m_s.of = (r >> 8) != 0;
        }
        break;
    case 5: // MUL
        if (word) {
            const int32_t r = static_cast<int32_t>(static_cast<int16_t>(W(AW))) * SignedClocks(GetRm16(m), W(AW));
            SetW(AW, static_cast<uint16_t>(r));
            SetW(DW, static_cast<uint16_t>(static_cast<uint32_t>(r) >> 16));
            Alu16(0, static_cast<uint16_t>(r), static_cast<uint16_t>(r));
            m_s.cf = m_s.of = (r != static_cast<int16_t>(r));
        } else {
            const int32_t r = static_cast<int32_t>(static_cast<int8_t>(B(0))) * static_cast<int8_t>(SignedClocks(GetRm8(m) << 8, B(0) << 8) >> 8);
            SetW(AW, static_cast<uint16_t>(r));
            Alu8(0, B(0), B(0));
            m_s.cf = m_s.of = (r != static_cast<int8_t>(r));
        }
        break;
    case 6:
        if (word) {
            Div16(m, false);
        } else {
            Div8(m, false);
        }
        break;
    default:
        if (word) {
            Div16(m, true);
        } else {
            Div8(m, true);
        }
        break;
    }
}

void V30::GroupFF() {
    const Rm m = DecodeRm(0xFF);
    const uint32_t v = GetRm16(m);
    switch (m.reg) {
    case 0:
    case 1: {
        const bool inc = m.reg == 0;
        const uint32_t r = inc ? v + 1 : v - 1;
        m_s.of = inc ? (v == 0x7FFF) : (v == 0x8000);
        m_s.af = ((r ^ v ^ 1) & 0x10) != 0;
        SetSzp16(r);
        PutRm16(m, static_cast<uint16_t>(r));
        break;
    }
    case 2:
        Push(m_s.ip);
        Jump(static_cast<uint16_t>(v));
        break;
    case 3: {
        const uint16_t seg = m.isReg ? v : GetRmNext16(m);
        const uint16_t oldCs = Sg(PS);
        Push(oldCs);
        Push(m_s.ip);
        Jump(static_cast<uint16_t>(v));
        SetSg(PS, seg);
        break;
    }
    case 4:
        Jump(static_cast<uint16_t>(v));
        break;
    case 5:
        SetSg(PS, m.isReg ? v : GetRmNext16(m));
        Jump(static_cast<uint16_t>(v));
        break;
    default: // PUSH (7 is an alias). PUSH SP pushes SP as it is after the push.
        if (m.isReg && m.rm == SP) {
            SetW(SP, static_cast<uint16_t>(W(SP) - 2));
            Wr16S(static_cast<uint32_t>(Sg(SS)) << 4, W(SP), W(SP));
        } else {
            Push(static_cast<uint16_t>(v));
        }
        break;
    }
}

// A signed multiplication takes four clocks more for a negative product
int32_t V30::SignedClocks(uint16_t a, uint16_t b) {
    Clk((a ^ b) & 0x8000 ? 4 : 0);
    return static_cast<int16_t>(a);
}

// A vectored interrupt, from inside an instruction
void V30::Interrupt(unsigned vector) {
    TakeJump();
    Vector(vector);
}

// (the vector is read first, then PSW, PS and PC pushed)
void V30::Vector(unsigned vector) {
    const uint16_t off = Rd16S(0, static_cast<uint16_t>(vector * 4));
    const uint16_t seg = Rd16S(0, static_cast<uint16_t>(vector * 4 + 2));
    Push(Psw());
    m_s.tf = m_s.ie = 0;
    Push(Sg(PS));
    Push(m_s.ip);
    SetSg(PS, seg);
    m_s.ip = off;
    m_jumped = true;
}

void V30::DivideError() {
    Interrupt(kVecDivide);
}

void V30::Bcd4s(int kind) {
    const unsigned count = (B(1) + 1) / 2;
    if (kind == 2) {
        SetGaps({7, 7});
    } else {
        SetGaps({7, 7, 9});
    }
    uint16_t si = W(IX), di = W(IY);
    unsigned nonzero = 0;
    unsigned carry = 0;
    for (unsigned i = 0; i < count; i++) {
        const uint32_t src = Rd8(Lin(DS0, si));
        const uint32_t dst = Rd8(Lin(DS1, di));
        uint32_t r = kind == 0 ? dst + src + carry : dst - src - carry;
        const bool af = ((r ^ src ^ dst) & 0x10) != 0;
        const bool cf = (r & 0x100) != 0;
        const uint32_t al = r & 0xFF;
        const bool low = af || (al & 0xF) > 9;
        const bool high = cf || al > (af ? 0x9Fu : 0x99u);
        r = al;
        if (low) {
            r = kind == 0 ? r + 6 : r - 6;
        }
        if (high) {
            r = kind == 0 ? r + 0x60 : r - 0x60;
        }
        r &= 0xFF;
        carry = high;
        if (kind != 2) {
            Wr8(Lin(DS1, di), static_cast<uint8_t>(r));
        }
        nonzero |= r;
        if (kind == 2) {
            SetGaps({static_cast<uint8_t>(i + 1 < count ? 14 : 17), 7});
        } else {
            SetGaps({static_cast<uint8_t>(i + 1 < count ? 6 : 8), 7, 9});
        }
        si++;
        di++;
    }
    // (S and A follow the last carry, P is clear unless the whole result is zero and there was no carry, V is clear)
    m_s.cf = m_s.sf = m_s.af = carry;
    m_s.zf = nonzero == 0;
    m_s.pf = !(nonzero || carry);
    m_s.of = 0;
}

void V30::BitField(bool insert, bool immediate) {
    const Rm m = DecodeRm(0x131 + (insert ? 0 : 2) + (immediate ? 8 : 0), false);
    const unsigned start = B(m.rm) & 0x0F;
    if (immediate) {
        SetGaps({1});
    }
    const unsigned length = (immediate ? (Fetch8() & 0x0F) : (B(m.reg) & 0x0F)) + 1;
    const uint32_t fieldMask = (1u << length) - 1;
    if (insert) {
        // (the hardware updates the start register first, so that AW is read with it changed when AL or AH is it)
        SetB(m.rm, static_cast<uint8_t>((start + length) & 0x0F));
        uint16_t di = W(IY);
        const uint32_t base = Lin(DS1, 0);
        const uint8_t bits = static_cast<uint8_t>(3 * length), first = immediate ? 5 : 7;
        if (start + length > 16) {
            SetGaps({first, 41, 8, static_cast<uint8_t>(12 + 3 * (start + length - 16)), 4});
        } else if (start + length == 16) {
            SetGaps({static_cast<uint8_t>(start ? first : 40), 41, 4});
        } else if (start) {
            // (the word is read twice)
            SetGaps({first, static_cast<uint8_t>(21 + start), static_cast<uint8_t>(12 + 2 * start + bits), 4});
            Rd16S(base, di);
        } else {
            SetGaps({20, static_cast<uint8_t>(12 + bits), 4});
        }
        uint16_t word = Rd16S(base, di);
        word = static_cast<uint16_t>((word & ~(fieldMask << start)) | ((W(AW) & fieldMask) << start));
        Wr16S(base, di, word);
        if (start + length > 15) {
            di += 2;
            SetW(IY, di);
            const uint32_t hiMask = (1u << (length - (16 - start))) - 1;
            if (hiMask) {
                Wr16S(base, di, static_cast<uint16_t>((Rd16S(base, di) & ~hiMask) | ((W(AW) >> (16 - start)) & hiMask)));
            }
        }
    } else {
        uint16_t si = W(IX);
        if (start + length > 16) {
            SetGaps({static_cast<uint8_t>(immediate ? 5 : 7), 9, static_cast<uint8_t>(15 + start)});
        } else {
            SetGaps({static_cast<uint8_t>(immediate ? 5 : 7), static_cast<uint8_t>(33 + start)});
        }
        uint32_t v = Rd16S(Lin(DS0, 0), si) >> start;
        if (start + length > 15) {
            si += 2;
            SetW(IX, si);
            if (start + length > 16) {
                v |= static_cast<uint32_t>(Rd16S(Lin(DS0, 0), si)) << (16 - start);
            }
        }
        SetW(AW, static_cast<uint16_t>(v & fieldMask));
    }
    if (!insert) {
        SetB(m.rm, static_cast<uint8_t>((start + length) & 0x0F));
    }
    // the flags are those of the end position of the field (one less for EXT) as a signed byte, taken from the
    // bit counting: S, P as for that number, Z unless it is 15, C if it is 16 or more, A and V clear
    const unsigned end = start + length - (insert ? 0 : 1);
    SetSzp8(end < 16 ? end : end - 32);
    m_s.zf = end == 15;
    m_s.cf = end >= 16;
    m_s.af = m_s.of = 0;
}

void V30::StringStep(uint8_t op, bool repeated) {
    const int step = (op & 1) ? 2 : 1;
    const int dir = m_s.df ? -step : step;
    switch (op) {
    case 0x6C:
    case 0x6D: {
        const uint16_t port = W(DW);
        if (op == 0x6C) {
            Wr8(Lin(DS1, W(IY)), In8(port));
        } else {
            Wr16S(Lin(DS1, 0), W(IY), In16(port));
        }
        SetW(IY, static_cast<uint16_t>(W(IY) + dir));
        break;
    }
    case 0x6E:
    case 0x6F: {
        const uint16_t port = W(DW);
        if (op == 0x6E) {
            Out8(port, Rd8(Lin(DS0, W(IX))));
        } else {
            Out16(port, Rd16S(Lin(DS0, 0), W(IX)));
        }
        SetW(IX, static_cast<uint16_t>(W(IX) + dir));
        break;
    }
    case 0xA4:
    case 0xA5:
        if (op == 0xA4) {
            Wr8(Lin(DS1, W(IY)), Rd8(Lin(DS0, W(IX))));
        } else {
            Wr16S(Lin(DS1, 0), W(IY), Rd16S(Lin(DS0, 0), W(IX)));
        }
        SetW(IY, static_cast<uint16_t>(W(IY) + dir));
        SetW(IX, static_cast<uint16_t>(W(IX) + dir));
        break;
    case 0xA6:
    case 0xA7:
        // (repeated, the DS1 side is read first; once, the DS0 side)
        if (op == 0xA6) {
            const uint32_t first = repeated ? Rd8(Lin(DS1, W(IY))) : Rd8(Lin(DS0, W(IX)));
            const uint32_t second = repeated ? Rd8(Lin(DS0, W(IX))) : Rd8(Lin(DS1, W(IY)));
            Alu8(7, repeated ? second : first, repeated ? first : second);
        } else {
            const uint32_t first = repeated ? Rd16S(Lin(DS1, 0), W(IY)) : Rd16S(Lin(DS0, 0), W(IX));
            const uint32_t second = repeated ? Rd16S(Lin(DS0, 0), W(IX)) : Rd16S(Lin(DS1, 0), W(IY));
            Alu16(7, repeated ? second : first, repeated ? first : second);
        }
        SetW(IY, static_cast<uint16_t>(W(IY) + dir));
        SetW(IX, static_cast<uint16_t>(W(IX) + dir));
        break;
    case 0xAA:
    case 0xAB:
        if (op == 0xAA) {
            Wr8(Lin(DS1, W(IY)), B(0));
        } else {
            Wr16S(Lin(DS1, 0), W(IY), W(AW));
        }
        SetW(IY, static_cast<uint16_t>(W(IY) + dir));
        break;
    case 0xAC:
    case 0xAD:
        if (op == 0xAC) {
            SetB(0, Rd8(Lin(DS0, W(IX))));
        } else {
            SetW(AW, Rd16S(Lin(DS0, 0), W(IX)));
        }
        SetW(IX, static_cast<uint16_t>(W(IX) + dir));
        break;
    default: // AE, AF
        if (op == 0xAE) {
            Alu8(7, B(0), Rd8(Lin(DS1, W(IY))));
        } else {
            Alu16(7, W(AW), Rd16S(Lin(DS1, 0), W(IY)));
        }
        SetW(IY, static_cast<uint16_t>(W(IY) + dir));
        break;
    }
}

// repKind: 0 none, 2 REPNE, 3 REPE, 4 REPNC, 5 REPC
void V30::StringOp(uint8_t op, int repKind, bool resumed) {
    if (!repKind) {
        Form(op, 0, 0);
        StringStep(op, false);
        return;
    }
    uint16_t c = W(CW);
    const uint64_t began = m_t.at;
    if (!c) {
        SetGaps({12});
        return;
    }
    // (REPC and REPNC end a CMPS or SCAS repeat by the carry flag; on the other string instructions they are a
    // plain REP)
    const uint8_t kind = op & 0xFE;
    const bool compares = kind == 0xA6 || kind == 0xAE;
    const uint8_t next = kind == 0xAC ? 9 : compares ? 10 : 4;
    for (unsigned n = resumed ? 1 : 0;; n++) {
        if (n && m_t.at >= m_until) {
            m_s.repOp = op;
            m_s.repKind = static_cast<uint8_t>(repKind);
            m_s.repSeg = static_cast<uint8_t>(m_segOverride + 1);
            m_s.repIp = m_startIp;
            return;
        }
        SetGaps({static_cast<uint8_t>(n ? next : 7), 4});
        StringStep(op, true);
        SetW(CW, --c);
        const bool again = !compares || (repKind == 3 ? m_s.zf : repKind == 2 ? !m_s.zf : repKind == 5 ? m_s.cf : !m_s.cf);
        if (!c || !again) {
            // (a word at an odd address ends a clock nearer to its second byte)
            const uint64_t spent = m_t.at - began;
            const uint8_t whole = m_oddWord ? 4 : 5;
            const uint8_t end = kind == 0xAC              ? 12
                                : kind == 0xA6            ? 13
                                : kind == 0xAE            ? 15
                                : kind == 0xAA && n == 0 ? static_cast<uint8_t>(spent < 9 ? 13 - spent : 4)
                                                          : whole;
            SetGaps({end});
            return;
        }
        // an interrupt ends the repeat between iterations: it comes back to the instruction (and its prefixes)
        if (m_s.ie && Asked(m_t.at - 4)) {
            m_s.ip = m_startIp;
            m_irqStop = true;
            SetGaps({kind == 0xAC || compares ? next : uint8_t{5}});
            return;
        }
    }
}

void V30::ExecuteGroup0F() {
    TakeByte(m_t.at + kSecond);
    const uint8_t op = Byte();
    m_gap = 1;
    Form(0x100 | op, 0, 0);
    switch (op) {
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17:
    case 0x18: case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F: {
        // TEST1, CLR1, SET1, NOT1 (bit number from CL, or an immediate)
        const bool word = op & 1;
        const bool imm = op >= 0x18;
        const Rm m = DecodeRm(0x100 | op);
        uint32_t v = word ? GetRm16(m) : GetRm8(m);
        const unsigned bit = (imm ? Fetch8() : B(1)) & (word ? 0xF : 7);
        const int kind = (op >> 1) & 3;
        switch (kind) {
        case 0:
            // the flags are those of v AND the bit (a byte or a word)
            if (word) {
                SetSzp16(v & (1u << bit));
            } else {
                SetSzp8(v & (1u << bit));
            }
            m_s.cf = m_s.of = m_s.af = 0;
            return;
        case 1: v &= ~(1u << bit); break;
        case 2: v |= (1u << bit); break;
        default: v ^= (1u << bit); break;
        }
        if (word) {
            PutRm16(m, static_cast<uint16_t>(v));
        } else {
            PutRm8(m, static_cast<uint8_t>(v));
        }
        return;
    }
    case 0x20: Bcd4s(0); return;
    case 0x22: Bcd4s(1); return;
    case 0x26: Bcd4s(2); return;
    case 0x28: { // ROL4
        const Rm m = DecodeRm(0x100 | op);
        // (the hardware also moves AL's low nibble to its high one)
        const uint32_t v = (static_cast<uint32_t>(GetRm8(m)) << 4) | (B(0) & 0x0F);
        const uint8_t al = static_cast<uint8_t>((B(0) << 4) | ((v >> 8) & 0x0F));
        PutRm8(m, static_cast<uint8_t>(v));
        SetB(0, al);
        return;
    }
    case 0x2A: { // ROR4
        const Rm m = DecodeRm(0x100 | op);
        const uint32_t v = GetRm8(m);
        const uint32_t out = ((B(0) & 0x0F) << 4) | (v >> 4);
        PutRm8(m, static_cast<uint8_t>(out));
        SetB(0, static_cast<uint8_t>(v)); // (AL takes the whole of the old byte)
        return;
    }
    case 0x31: BitField(true, false); return;
    case 0x33: BitField(false, false); return;
    case 0x39: BitField(true, true); return;
    case 0x3B: BitField(false, true); return;
    default: // (BRKEM, the 8080 mode, is not done; the others do nothing)
        if (op == 0xFF) {
            Fetch8();
        }
        return;
    }
}

void V30::Execute() {
    m_startIp = m_s.ip;
    m_segOverride = -1;
    int repKind = 0;
    uint8_t op;
    for (;;) {
        TakeByte(cycles);
        cycles = m_t.at + kPrefix;
        op = Byte();
        switch (op) {
        case 0x26: m_segOverride = DS1; continue;
        case 0x2E: m_segOverride = PS; continue;
        case 0x36: m_segOverride = SS; continue;
        case 0x3E: m_segOverride = DS0; continue;
        case 0xF0: m_s.shadow = 1; continue;
        case 0xF2: repKind = 2; continue;
        case 0xF3: repKind = 3; continue;
        case 0x64: repKind = 4; continue;
        case 0x65: repKind = 5; continue;
        default: break;
        }
        break;
    }
    m_gap = 0;
    Form(op, 0, 0);

    // 00-3F: the eight ALU operations in six forms, and what is left in the gaps
    if (op < 0x40 && (op & 7) < 6) {
        const int alu = (op >> 3) & 7;
        switch (op & 7) {
        case 0: {
            const Rm m = DecodeRm(op);
            const uint32_t r = Alu8(alu, GetRm8(m), B(m.reg));
            if (alu != 7) {
                PutRm8(m, static_cast<uint8_t>(r));
            }
            return;
        }
        case 1: {
            const Rm m = DecodeRm(op);
            const uint32_t r = Alu16(alu, GetRm16(m), W(m.reg));
            if (alu != 7) {
                PutRm16(m, static_cast<uint16_t>(r));
            }
            return;
        }
        case 2: {
            const Rm m = DecodeRm(op);
            const uint32_t r = Alu8(alu, B(m.reg), GetRm8(m));
            if (alu != 7) {
                SetB(m.reg, static_cast<uint8_t>(r));
            }
            return;
        }
        case 3: {
            const Rm m = DecodeRm(op);
            const uint32_t r = Alu16(alu, W(m.reg), GetRm16(m));
            if (alu != 7) {
                SetW(m.reg, static_cast<uint16_t>(r));
            }
            return;
        }
        case 4: {
            const uint32_t r = Alu8(alu, B(0), Fetch8());
            if (alu != 7) {
                SetB(0, static_cast<uint8_t>(r));
            }
            return;
        }
        default: {
            const uint32_t imm = Fetch16();
            const uint32_t r = Alu16(alu, W(AW), imm);
            if (alu != 7) {
                SetW(AW, static_cast<uint16_t>(r));
            }
            return;
        }
        }
    }

    switch (op) {
    case 0x06: Push(Sg(DS1)); return;
    case 0x0E: Push(Sg(PS)); return;
    case 0x16: Push(Sg(SS)); return;
    case 0x1E: Push(Sg(DS0)); return;
    case 0x07: SetSg(DS1, Pop()); m_s.shadow = 1; return;
    case 0x17: SetSg(SS, Pop()); m_s.shadow = 1; return;
    case 0x1F: SetSg(DS0, Pop()); m_s.shadow = 1; return;
    case 0x0F: ExecuteGroup0F(); return;

    case 0x27: // DAA
    case 0x2F: { // DAS
        // (as the hardware does it: both decisions are made on the AL, AF and CF the instruction began with)
        const bool sub = op == 0x2F;
        uint32_t al = B(0);
        const bool low = m_s.af || (al & 0xF) > 9;
        const bool high = m_s.cf || al > (m_s.af ? 0x9Fu : 0x99u);
        // (the flags are those of the two steps, an add or subtract of 6 and then of 60h, with O kept from the first)
        uint32_t r = Alu8(sub ? 5 : 0, al, low ? 6 : 0);
        if (high) {
            const uint8_t overflow = m_s.of;
            r = Alu8(sub ? 5 : 0, r, 0x60);
            m_s.of |= overflow;
        }
        m_s.af = low;
        m_s.cf = high;
        SetB(0, static_cast<uint8_t>(r));
        return;
    }
    case 0x37: // AAA
    case 0x3F: { // AAS
        const bool sub = op == 0x3F;
        const bool adjust = m_s.af || (B(0) & 0xF) > 9;
        if (adjust) {
            SetB(4, static_cast<uint8_t>(B(4) + (sub ? -1 : 1)));
        }
        // (the flags are those of the add or subtract of 6, S, Z and P of the whole byte before it is masked)
        const uint32_t r = Alu8(sub ? 5 : 0, B(0), adjust ? 6 : 0);
        m_s.af = m_s.cf = adjust;
        SetB(0, static_cast<uint8_t>(r & 0x0F));
        return;
    }

    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
    case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F: {
        const int r = op & 7;
        const bool inc = op < 0x48;
        const uint32_t v = W(r);
        const uint32_t res = inc ? v + 1 : v - 1;
        m_s.of = inc ? (v == 0x7FFF) : (v == 0x8000);
        m_s.af = ((res ^ v ^ 1) & 0x10) != 0;
        SetSzp16(res);
        SetW(r, static_cast<uint16_t>(res));
        return;
    }
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
        // (PUSH SP pushes the value it has after the push, as on the 8086)
        if ((op & 7) == SP) {
            SetW(SP, static_cast<uint16_t>(W(SP) - 2));
            Wr16S(static_cast<uint32_t>(Sg(SS)) << 4, W(SP), W(SP));
        } else {
            Push(W(op & 7));
        }
        return;
    case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
        SetW(op & 7, Pop());
        return;

    case 0x60: { // PUSHA
        const uint16_t sp = W(SP);
        Push(W(AW));
        Push(W(CW));
        Push(W(DW));
        Push(W(BW));
        Push(sp);
        Push(W(BP));
        Push(W(IX));
        Push(W(IY));
        return;
    }
    case 0x61: // POPA
        SetW(IY, Pop());
        SetW(IX, Pop());
        SetW(BP, Pop());
        SetW(SP, static_cast<uint16_t>(W(SP) + 2)); // (SP's own word is not read)
        SetW(BW, Pop());
        SetW(DW, Pop());
        SetW(CW, Pop());
        SetW(AW, Pop());
        return;
    case 0x62: { // BOUND
        const Rm m = DecodeRm(op);
        const int16_t low = static_cast<int16_t>(GetRm16(m));
        const int16_t high = static_cast<int16_t>(m.isReg ? low : GetRmNext16(m));
        const int16_t v = static_cast<int16_t>(W(m.reg));
        if (v < low || v > high) {
            Clk(v < low ? 0 : 3);
            Interrupt(kVecBound);
        }
        return;
    }
    case 0x68: Push(Fetch16()); return;
    case 0x69:
    case 0x6B: {
        const Rm m = DecodeRm(op);
        const uint16_t a = GetRm16(m);
        const int16_t b = (op == 0x69) ? static_cast<int16_t>(Fetch16()) : static_cast<int8_t>(Fetch8());
        const int32_t r = SignedClocks(a, static_cast<uint16_t>(b)) * b;
        SetW(m.reg, static_cast<uint16_t>(r));
        Alu16(0, static_cast<uint16_t>(r), static_cast<uint16_t>(r)); // (S, Z, A and P are those of the low half doubled)
        m_s.cf = m_s.of = (r != static_cast<int16_t>(r));
        return;
    }
    case 0x6A: Push(static_cast<uint16_t>(static_cast<int16_t>(static_cast<int8_t>(Fetch8())))); return;
    case 0x6C: case 0x6D: case 0x6E: case 0x6F:
    case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF:
        StringOp(op, repKind);
        return;

    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
    case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F: {
        const int8_t d = static_cast<int8_t>(Fetch8());
        if (Condition(op & 0xF)) {
            TakeJump();
            Jump(static_cast<uint16_t>(m_s.ip + d));
        }
        return;
    }

    case 0x80: case 0x81: case 0x82: case 0x83: Group80(op); return;
    case 0x84: {
        const Rm m = DecodeRm(op);
        Alu8(4, GetRm8(m), B(m.reg));
        return;
    }
    case 0x85: {
        const Rm m = DecodeRm(op);
        Alu16(4, GetRm16(m), W(m.reg));
        return;
    }
    case 0x86: {
        const Rm m = DecodeRm(op);
        const uint8_t a = GetRm8(m), b = B(m.reg);
        SetB(m.reg, a);
        PutRm8(m, b);
        return;
    }
    case 0x87: {
        const Rm m = DecodeRm(op);
        const uint16_t a = GetRm16(m), b = W(m.reg);
        SetW(m.reg, a);
        PutRm16(m, b);
        return;
    }
    case 0x88: {
        const Rm m = DecodeRm(op);
        PutRm8(m, B(m.reg));
        return;
    }
    case 0x89: {
        const Rm m = DecodeRm(op);
        PutRm16(m, W(m.reg));
        return;
    }
    case 0x8A: {
        const Rm m = DecodeRm(op);
        SetB(m.reg, GetRm8(m));
        return;
    }
    case 0x8B: {
        const Rm m = DecodeRm(op);
        SetW(m.reg, GetRm16(m));
        return;
    }
    case 0x8C: { // MOV r/m, sreg (only the low two bits of the register field count)
        const Rm m = DecodeRm(op);
        // the segment register numbers: ES 0, CS 1, SS 2, DS 3
        PutRm16(m, Sg(m.reg & 3));
        return;
    }
    case 0x8D: { // LEA
        const Rm m = DecodeRm(op);
        if (!m.isReg) {
            SetW(m.reg, m.off);
        }
        return;
    }
    case 0x8E: { // MOV sreg, r/m
        const Rm m = DecodeRm(op);
        const uint16_t v = GetRm16(m);
        SetSg(m.reg & 3, v);
        m_s.shadow = 1;
        return;
    }
    case 0x8F: { // POP r/m
        const Rm m = DecodeRm(op);
        if (m.isReg) { // (not an instruction: SP moves and nothing is read)
            SetW(SP, static_cast<uint16_t>(W(SP) + 2));
            return;
        }
        PutRm16(m, Pop());
        return;
    }
    case 0x90: return;
    case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: {
        const uint16_t t = W(op & 7);
        SetW(op & 7, W(AW));
        SetW(AW, t);
        return;
    }
    case 0x98: SetB(4, (B(0) & 0x80) ? 0xFF : 0); return;
    case 0x99: SetW(DW, (B(4) & 0x80) ? 0xFFFF : 0); return;
    case 0x9A: {
        const uint16_t off = Fetch16();
        const uint16_t seg = Fetch16();
        Push(Sg(PS));
        Push(m_s.ip);
        Jump(off);
        SetSg(PS, seg);
        return;
    }
    case 0x9B: return; // WAIT: the POLL pin is not wired
    case 0x9C: Push(Psw()); return;
    case 0x9D: {
        SetPsw(Pop());
        return;
    }
    case 0x9E: {
        const uint8_t ah = B(4);
        m_s.cf = ah & 1;
        m_s.pf = (ah >> 2) & 1;
        m_s.af = (ah >> 4) & 1;
        m_s.zf = (ah >> 6) & 1;
        m_s.sf = (ah >> 7) & 1;
        return;
    }
    case 0x9F: SetB(4, static_cast<uint8_t>(Psw() & 0xFF)); return;
    case 0xA0: SetB(0, Rd8(Lin(DS0, Fetch16()))); return;
    case 0xA1: SetW(AW, Rd16S(Lin(DS0, 0), Fetch16())); return;
    case 0xA2: Wr8(Lin(DS0, Fetch16()), B(0)); return;
    case 0xA3: Wr16S(Lin(DS0, 0), Fetch16(), W(AW)); return;
    case 0xA8: Alu8(4, B(0), Fetch8()); return;
    case 0xA9: Alu16(4, W(AW), Fetch16()); return;
    case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7:
        SetB(op & 7, Fetch8());
        return;
    case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
        SetW(op & 7, Fetch16());
        return;

    case 0xC0: case 0xC1: case 0xD0: case 0xD1: case 0xD2: case 0xD3: {
        const bool word = op & 1;
        const Rm m = DecodeRm(op);
        const uint32_t v = word ? GetRm16(m) : GetRm8(m);
        const unsigned count = op < 0xD0 ? Fetch8() : op < 0xD2 ? 1 : B(1);
        if (op < 0xD0 || op >= 0xD2) {
            Clk(count);
            if (!count) {
                SetGaps({static_cast<uint8_t>(op < 0xD0 ? 7 : m.isReg ? 8 : 12)});
            }
        }
        if (count) {
            const uint32_t r = ShiftRotate(m.reg, v, count, word);
            if (word) {
                PutRm16(m, static_cast<uint16_t>(r));
            } else {
                PutRm8(m, static_cast<uint8_t>(r));
            }
        }
        return;
    }
    case 0xC2: {
        const uint16_t n = Fetch16();
        Jump(Pop());
        SetW(SP, static_cast<uint16_t>(W(SP) + n));
        return;
    }
    case 0xC3: Jump(Pop()); return;
    case 0xC4: // LES
    case 0xC5: { // LDS
        const Rm m = DecodeRm(op);
        if (!m.isReg) {
            const uint16_t off = GetRm16(m);
            const uint16_t seg = GetRmNext16(m);
            SetW(m.reg, off);
            SetSg(op == 0xC4 ? DS1 : DS0, seg);
        }
        return;
    }
    case 0xC6: {
        const Rm m = DecodeRm(op);
        const uint8_t v = Fetch8();
        PutRm8(m, v);
        return;
    }
    case 0xC7: {
        const Rm m = DecodeRm(op);
        const uint16_t v = Fetch16();
        PutRm16(m, v);
        return;
    }
    case 0xC8: { // PREPARE (BP is pushed while its last byte is waited for)
        const uint16_t size = Fetch16();
        SetGaps({3, 4});
        const uint64_t before = m_t.at;
        Push(W(BP));
        const uint64_t pushed = m_t.at;
        m_t.at = before;
        const unsigned level = Fetch8();
        const uint16_t frame = W(SP);
        uint16_t bp = W(BP);
        if (level) {
            SetGaps({9, 4, 4, 4, 4, 4, 4, 4});
            for (unsigned i = 1; i < level; i++) {
                bp = static_cast<uint16_t>(bp - 2);
                Push(Rd16S(static_cast<uint32_t>(Sg(SS)) << 4, bp));
            }
            Push(frame);
        } else {
            m_t.at = std::max(m_t.at, pushed);
        }
        SetGaps({4});
        SetW(BP, frame);
        SetW(SP, static_cast<uint16_t>(W(SP) - size));
        return;
    }
    case 0xC9:
        SetW(SP, W(BP));
        SetW(BP, Pop());
        return;
    case 0xCA: {
        const uint16_t n = Fetch16();
        Jump(Pop());
        SetSg(PS, Pop());
        SetW(SP, static_cast<uint16_t>(W(SP) + n));
        return;
    }
    case 0xCB:
        Jump(Pop());
        SetSg(PS, Pop());
        return;
    case 0xCC: Interrupt(3); return;
    case 0xCD: Interrupt(Fetch8()); return;
    case 0xCE:
        if (m_s.of) {
            Interrupt(kVecBrkv);
        }
        return;
    case 0xCF: // IRET
        Jump(Pop());
        SetSg(PS, Pop());
        SetPsw(Pop());
        return;

    case 0xD4: { // AAM: the operand is the divisor
        // (a base of 0 does not trap: AH gets FFh and AL stays)
        const uint8_t base = Fetch8();
        const uint8_t al = B(0);
        SetB(4, base ? al / base : 0xFF);
        if (base) {
            SetB(0, al % base);
        }
        SetSzp8(B(0));
        m_s.cf = m_s.af = m_s.of = 0;
        return;
    }
    case 0xD5: { // AAD: the operand is not used; the multiplier is always ten
        Fetch8();
        const uint32_t v = Alu8(0, B(0), static_cast<uint8_t>(B(4) * 10));
        SetB(0, static_cast<uint8_t>(v));
        SetB(4, 0);
        return;
    }
    case 0xD6: // (the V20 takes this for XLAT)
    case 0xD7: SetB(0, Rd8(Lin(DS0, static_cast<uint16_t>(W(BW) + B(0))))); return;
    case 0x63:
    case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF:
    case 0x66: case 0x67: { // coprocessor escapes (and the undefined 63): the operand is read and nothing else happens
        const Rm m = DecodeRm(op);
        GetRm16(m);
        return;
    }

    case 0xE0: case 0xE1: case 0xE2: case 0xE3: {
        const int8_t d = static_cast<int8_t>(Fetch8());
        bool take;
        if (op == 0xE3) {
            take = W(CW) == 0;
        } else {
            SetW(CW, static_cast<uint16_t>(W(CW) - 1));
            take = W(CW) != 0;
            if (op == 0xE0) {
                take = take && !m_s.zf;
            } else if (op == 0xE1) {
                take = take && m_s.zf;
            }
        }
        if (take) {
            TakeJump();
            Jump(static_cast<uint16_t>(m_s.ip + d));
        }
        return;
    }
    case 0xE4: SetB(0, In8(Fetch8())); return;
    case 0xE5: SetW(AW, In16(Fetch8())); return;
    case 0xE6: Out8(Fetch8(), B(0)); return;
    case 0xE7: Out16(Fetch8(), W(AW)); return;
    case 0xE8: {
        const uint16_t d = Fetch16();
        Push(m_s.ip);
        Jump(static_cast<uint16_t>(m_s.ip + d));
        return;
    }
    case 0xE9: {
        const uint16_t d = Fetch16();
        Jump(static_cast<uint16_t>(m_s.ip + d));
        return;
    }
    case 0xEA: {
        const uint16_t off = Fetch16();
        const uint16_t seg = Fetch16();
        Jump(off);
        SetSg(PS, seg);
        return;
    }
    case 0xEB: {
        const int8_t d = static_cast<int8_t>(Fetch8());
        Jump(static_cast<uint16_t>(m_s.ip + d));
        return;
    }
    case 0xEC: SetB(0, In8(W(DW))); return;
    case 0xED: SetW(AW, In16(W(DW))); return;
    case 0xEE: Out8(W(DW), B(0)); return;
    case 0xEF: Out16(W(DW), W(AW)); return;
    case 0xF4: m_s.halted = 1; return;
    case 0xF5: m_s.cf = !m_s.cf; return;
    case 0xF6: GroupF6(false); return;
    case 0xF7: GroupF6(true); return;
    case 0xF8: m_s.cf = 0; return;
    case 0xF9: m_s.cf = 1; return;
    case 0xFA: m_s.ie = 0; return;
    case 0xFB: m_s.ie = 1; m_s.shadow = 1; return;
    case 0xFC: m_s.df = 0; return;
    case 0xFD: m_s.df = 1; return;
    case 0xFE: GroupFE(); return;
    case 0xFF: GroupFF(); return;
    default: return;
    }
}

void V30::RunHooks() {
    const uint32_t pc = Lin(PS, m_s.ip);
    if (!(m_hookBits >> (pc & 63) & 1)) {
        return;
    }
    for (const HookEntry &hook : m_hooks) {
        if (hook.pc == pc) {
            hook.fn(*this, hook.context);
            if (Lin(PS, m_s.ip) != pc) {
                return; // (the instruction there now is the one run)
            }
        }
    }
}

void V30::GoTo(uint32_t pc) {
    const uint16_t ip = static_cast<uint16_t>(pc - (static_cast<uint32_t>(m_s.seg[PS]) << 4));
    m_s.ip = ip;
    m_t.head = m_t.count = 0;
    m_t.fetch = ip;
}

unsigned V30::Step() {
    const uint64_t start = cycles;
    m_more = 0;
    m_jumped = false;
    if (m_s.repOp) {
        // (a repeat goes on: the interrupts are its own to see, as when it is run whole)
        const uint8_t op = m_s.repOp;
        m_s.repOp = 0;
        m_segOverride = m_s.repSeg - 1;
        m_startIp = m_s.repIp;
        m_irqStop = false;
        StringOp(op, m_s.repKind, true);
        Finish(m_s.tf);
        return static_cast<unsigned>(cycles - start);
    }
    if (m_s.halted && m_s.irq) {
        // (HALT ends for one that is masked too: the program goes on after it)
        cycles = std::max(cycles, m_s.irqAt + kIrqLead + 1);
        m_s.halted = 0;
    }
    if (m_s.ie && !m_s.shadow && Asked(cycles)) {
        // The two acknowledge cycles, then what BRK does
        m_t.at = cycles;
        SetGaps({4, 7, 10, 4, 8, 7, 6, 4});
        Bus(0, false);
        Bus(0, false);
        Vector(m_bus.InterruptAck());
        Flush();
        return static_cast<unsigned>(cycles - start);
    }
    if (m_s.halted) {
        cycles += 4;
        return 4;
    }
    if (m_s.shadow) {
        m_s.shadow--;
    }
    if (m_hookBits) {
        RunHooks();
    }
    const bool trap = m_s.tf;
    m_irqStop = false;
    Execute();
    Finish(trap);
    return static_cast<unsigned>(cycles - start);
}

// The instruction's end: when the next one can begin
void V30::Finish(bool trap) {
    if (m_s.repOp) {
        cycles = m_t.at;
        return;
    }
    if (trap && m_s.tf && !m_irqStop) {
        if (m_jumped) {
            Flush();
        }
        m_t.at = cycles;
        SetGaps({6, 4, 8, 7, 6, 4});
        Vector(kVecTrap);
    }
    if (m_jumped) {
        Flush();
    } else {
        cycles = m_t.at + Gap();
        if (m_irqStop) {
            // (the queue is filled again from the instruction's start, were the interrupt gone)
            m_t.head = m_t.count = 0;
            m_t.fetch = m_s.ip;
        }
    }
}

void V30::Serialize(Archive &ar) {
    ar.Mark(0x56333020); // "V30 "
    ar.Pod(m_s);
    ar.Pod(m_t);
    ar.Pod(cycles);
}

} // namespace spelunk

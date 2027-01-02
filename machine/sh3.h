// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp; the CPU core is the author's SH-4 core (from a port not yet public) made into an SH-3.
// The CV1000's CPU: a Hitachi SH-3 (SH7709S at 102.4 MHz) in big-endian mode, with the parts of its on-chip
// peripherals the games use (the interrupt controller with its IRQ pins, the three timers, the I/O ports). The MMU
// is not modelled: addresses are physical (the low 29 bits) in every area but P4.
//
// Built with SPELUNK_SH2 (Psikyo's SH-2 boards, machine/psikyosh.h), the same core is the SH-3's elder, a Hitachi
// SH-2 (SH7604): the instructions are the SH-3's less a few no SH-2 program has; what differs is the way into and
// out of an exception (SR and PC pushed on the stack, the handler's address from the vector table at VBR), the status
// register (no banks, no block bit), where RAM and the program are, and the on-chip peripherals (sh2_onchip.cpp:
// the interrupt controller, the free-running timer, the divider and the DMA controller, from the author's
// satrecomp SH-2).
//
// The instructions themselves are in sh3_ops.h, written once and used by both this interpreter and the translated
// code, so the two cannot disagree about what an instruction does.
//
// Main RAM is kept as the board holds it (big-endian bytes), so what the blitter and the checks read from it is the
// game's own layout; the accessors swap on the way in and out.
#pragma once

#include "bus_timing.h"
#ifdef SPELUNK_SH2
#include "sh2_timing.h"
#endif
#ifdef SPELUNK_SHADOW_TIMING
#include "bus_timing_shadow.h"
#endif

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <unordered_map>
#include <vector>

static_assert(std::endian::native == std::endian::little, "spelunkomp runs on little-endian hosts only");

namespace spelunk {

struct NativeBlock;

using uint8 = uint8_t;
using uint16 = uint16_t;
using uint32 = uint32_t;
using uint64 = uint64_t;
using sint8 = int8_t;
using sint16 = int16_t;
using sint32 = int32_t;
using sint64 = int64_t;

class Archive;

// What the CPU sees outside main RAM: the board (machine/cv1000.cpp). Sizes are 1, 2 or 4 bytes; values are
// numbers (the bus does not see byte order).
class Bus {
public:
    virtual ~Bus() = default;
    virtual uint32 Read(uint32 address, unsigned size) = 0;
    virtual void Write(uint32 address, uint32 value, unsigned size) = 0;
    // An instruction fetched from outside main RAM (the boot flash)
    virtual uint16 Fetch(uint32 address) = 0;
    // The CPU's I/O ports (A = 0, B = 1 ... H = 7, J = 8, K = 9, L = 10): what the board drives, what it is sent
    virtual uint8 PortRead(unsigned port) {
        return 0xFF;
    }
    virtual void PortWrite(unsigned port, uint8 value) {}
    // The cycle the board asked for (SH3::Schedule) has come
    virtual void Event() {}
    // A word of the board's (physical `address`) that a poll loop reads (SH3::PollTurn): true if a read of it at
    // `cycle`, later than the last, gives what that one gave and changes nothing. The board's own events end the loop
    // (blockStop) before anything else can change it
    virtual bool ReadSteady(uint32 address, uint64 cycle) {
        return false;
    }
};

class SH3;
using OpFn = void (*)(SH3 &, uint16);

// The status register's bits
enum : uint32 {
    kSrT = 1u << 0,
    kSrS = 1u << 1,
    kSrImask = 0xFu << 4,
    kSrQ = 1u << 8,
    kSrM = 1u << 9,
    kSrBL = 1u << 28,
    kSrRB = 1u << 29,
    kSrMD = 1u << 30,
#ifdef SPELUNK_SH2
    kSrMask = 0x000003F3u, // (the SH-2's: M Q I3-I0 S T)
#else
    kSrMask = 0x700003F3u,
#endif
};

class SH3 {
public:
    SH3();

    // --- state, as the instructions and the translated code work on it ---
    std::array<uint32, 16> R{};
    std::array<uint32, 8> bank{}; // the other bank of R0-R7 (swapped in and out as SR.MD && SR.RB change)
    uint32 PC = 0, PR = 0, GBR = 0, VBR = 0, SSR = 0, SPC = 0;
    uint32 MACH = 0, MACL = 0;
    uint32 sr = 0; // all but T, kept on its own (read and written through GetSR / SetSR)
    uint32 T = 0;

    uint64 cycles = 0; // CPU cycles run since reset (one per instruction, plus what memory adds)
    bool branched = false; // the instruction just run set PC itself
    bool sleeping = false;
    bool inSlot = false; // running a delay slot instruction

    void Reset();
    uint32 GetSR() const {
        return sr | T;
    }
    void SetSR(uint32 value);
    // The code of the interrupt last taken (INTEVT2: the source's own code)
    uint32 InterruptEvent() const {
        return INTEVT2;
    }

    // The interrupt the controller would take now: its code and level (0: none). Worked out by RecalcInterrupts
    // from the on-chip sources and the IRQ pins the board drives.
    uint32 pendingCode = 0, pendingLevel = 0;
    bool interruptReady = false; // pendingLevel above the mask, and SR.BL clear
    // An IRQ pin (0-5) asserted by the board; it stays asserted until the interrupt is taken
    void RaiseIrq(unsigned line) {
        irqLines |= 1u << line;
        RecalcInterrupts();
    }
    void RecalcInterrupts();
    // Takes the pending interrupt (the caller has checked interruptReady)
    void TakeInterrupt();
    // A general exception (TRAPA, illegal instruction): EXPEVT code, entered at VBR + 0x100
    void TakeException(uint32 code, uint32 returnPc);

    // Runs instructions until `cycles` reaches `until`, taking interrupts between instructions
    void Run(uint64 until);
    // One instruction at PC (or one taken interrupt)
    void Step();

    // --- memory ---
#ifdef SPELUNK_SH2
    // (Psikyo's SH-2 boards: 1 MB of main RAM at 0x06000000, and the program ROM at 0, where the game runs from; both
    // in the cached area and its cache-through mirror, 0x20000000 on)
    uint8 *ram = nullptr;
    static constexpr uint32 kRamSize = 0x00100000u;
    Bus *bus = nullptr;
    static bool IsRam(uint32 a) {
        return (a & 0xDFF00000u) == 0x06000000u;
    }
#ifdef SPELUNK_SKNS
    static bool IsFlash(uint32 a) {
        return (a & 0xDFF80000u) == 0 || (a & 0xDFE00000u) == 0x04000000u;
    }
    static size_t NativePage(uint32 a) {
        const uint32 p = a & 0x1FFFFFFFu;
        if (IsRam(p)) {
            return (p & (kRamSize - 1)) >> 12;
        }
        if ((p & 0xFFF80000u) == 0) {
            return (kRamSize >> 12) + (p >> 12);
        }
        return (kRamSize >> 12) + 128 + ((p & 0x1FFFFFu) >> 12);
    }
    static constexpr size_t kNativePages = (kRamSize >> 12) + 128 + 512;
#else
    static bool IsFlash(uint32 a) {
        return (a & 0xDFF00000u) == 0;
    }
    static size_t NativePage(uint32 a) {
        return ((a & (kRamSize - 1)) >> 12) + (IsFlash(a) ? (kRamSize >> 12) : 0);
    }
    static constexpr size_t kNativePages = 2 * (kRamSize >> 12);
#endif
#else
    uint8 *ram = nullptr; // main RAM at 0x0C000000: 8 MB on a CV1000-B, 16 MB on a CV1000-D (16 MB is kept for both)
    static constexpr uint32 kRamSize = 0x01000000u;
    Bus *bus = nullptr;
    static bool IsRam(uint32 a) {
        return (a & 0x1F000000u) == 0x0C000000u && a < 0xE0000000u;
    }
    // The program flash (U4), where the board starts: its boot code (the copy of the program into RAM) runs from there
    static bool IsFlash(uint32 a) {
        return (a & 0x1FFFFFFFu) < 0x400000u && a < 0xE0000000u;
    }
#endif
    // RTE: where it returns to, with SR put back (the SH-3's from SSR and SPC; the SH-2's popped off the stack, PC first)
    uint32 ReturnFromException() {
#ifdef SPELUNK_SH2
        const uint32 target = Read32(R[15]);
        R[15] += 4;
        const uint32 status = Read32(R[15]);
        R[15] += 4;
        SetSR(status);
        return target;
#else
        SetSR(SSR);
        return SPC;
#endif
    }
#ifdef SPELUNK_SH2
    // The SH-2's interrupt request lines from the board (IRL1-IRL15, an interrupt's level): `level` held from now on
    // (0: none), until the board takes it back. The vector is the level's auto-vector, 64 + level / 2
    void SetExternalLevel(uint32 level) {
        sh2.externalLevel = static_cast<uint8>(level);
        RecalcInterrupts();
    }
    // The SH7604's on-chip peripherals (sh2_onchip.cpp)
    struct Sh2OnChip {
        uint8 externalLevel = 0;
        void (*onExternalAck)(void *context, uint32 level) = nullptr;
        void *onExternalAckContext = nullptr;
        uint8 pendingVector = 0, pendingSource = 0;
        uint16 ICR = 0, IPRA = 0, IPRB = 0, VCRA = 0, VCRB = 0, VCRC = 0, VCRD = 0, VCRWDT = 0, VCRDIV = 0;
        uint32 VCRDMA[2] = {};
        // The free-running timer
        uint8 TIER = 0x01, FTCSR = 0, TCR = 0, TOCR = 0xE0;
        uint16 FRC = 0, OCRA = 0xFFFF, OCRB = 0xFFFF, FICR = 0;
        uint8 latch = 0;
        uint64 partial = 0, synced = 0;
        // The divider
        uint32 DVSR = 0, DVDNT = 0, DVCR = 0, DVDNTH = 0, DVDNTL = 0, DVDNTUH = 0, DVDNTUL = 0;
        // The DMA controller
        struct Channel {
            uint32 source = 0, target = 0, count = 0, control = 0;
            uint8 request = 0;
        } dma[2];
        uint32 DMAOR = 0;
        uint8 CCR = 0;
        uint16 BCR1 = 0x03F0, BCR2 = 0x00FC, WCR = 0xAAFF, MCR = 0, RTCSR = 0, RTCNT = 0, RTCOR = 0;
        uint8 WTCSR = 0x18, WTCNT = 0, RSTCSR = 0x1F;
        std::array<uint8, 0x1000> cacheData{}; // (the cache's data array, which programs can use as RAM)
    } sh2;
    void Sh2SyncTimer();
    void Sh2Divide32();
    void Sh2Divide64();
    void Sh2RunDma(unsigned channel);
    uint64 Sh2NextTimerEvent() const;
#endif
    // The board's slowdown (bus_timing.h): with `timing` on, every data access is charged what the pipeline, the
    // cache and the bus make it cost beyond the instruction's own cycles. `at` is the address of the instruction
    // making it (set as each instruction that touches memory begins); the model reads the code it walks from RAM
    bool timing = false;
    Sh3Timing memoryTiming;
    Sh3Paths timingPaths; // (not part of the state: forgotten when one is loaded)
    uint32 at = 0;
#ifdef SPELUNK_SH2
    // (the SH-2's own model instead: sh2_timing.h. `program`: the program ROM, which it reads the code from)
    Sh2Timing sh2Timing;
    const uint8 *program = nullptr;
    uint16 Sh2Code(uint32 p) const {
        if (IsRam(p)) {
            const uint8 *from = ram + (p & (kRamSize - 2));
            return static_cast<uint16>(from[0] << 8 | from[1]);
        }
        return bus->Fetch(p & 0x1FFFFFFEu);
    }
    void TimeAccess(uint32 a, uint32 bytes, bool write) {
        cycles += sh2Timing.Access(at, a, bytes, write, [this](uint32 p) { return Sh2Code(p); });
    }
    void TimeBranch(uint32 branch, uint32 target) {
        const uint16 op = Sh2Code(branch);
        // (bt, bf and trapa have no slot)
        const bool slot = (op & 0xFD00) != 0x8900 && (op & 0xFF00) != 0xC300;
        cycles += sh2Timing.Taken(branch, target, cycles, slot, [this](uint32 p) { return Sh2Code(p); });
        if (branch - target <= 20) { // (a short way back: one of the games' waits?)
            LoopTurn(target);
        }
    }
    // (turned on in the middle of a run: the code is walked from here on)
    void SetTiming(bool on) {
        if (on && !timing) {
            sh2Timing.Jump(PC, cycles);
        }
        timing = on;
    }
    void PollForget() {
        m_turning.head = 1;
    }
#endif
    // The light model (Sh3Timing::AccessLite; SPELUNK_LITE=1), and its counts beside the full model's
    // (SPELUNK_LITE_STATS=FILE: the full model runs the game, the light one runs beside it on its own state, and each
    // event's cycles in both are tallied by kind and run length, for tools/litefit.py)
    bool lite = false;
    bool liteForced = false; // (SPELUNK_LITE: light whenever the model is on)
    FILE *liteStats = nullptr;
    Sh3Timing liteShadow;
    struct LiteTally {
        uint64 events = 0, full = 0, light = 0, fullSq = 0;
    } liteTally[5][34][4] = {};
    void LiteShadow(int branch, uint32 insn, uint32 a, uint32 bytes, bool write, uint64 now, uint32 full) {
        liteShadow.bcr2 = memoryTiming.bcr2;
        liteShadow.wcr1 = memoryTiming.wcr1;
        liteShadow.wcr2 = memoryTiming.wcr2;
        liteShadow.mcr = memoryTiming.mcr;
        liteShadow.ccr = memoryTiming.ccr;
        auto code = [this](uint32 p) -> uint16 { return TimingCode(p); };
        uint32 light;
        uint32 kind = 0;
        if (branch) {
            kind = 1 + static_cast<uint32>(Sh3Timing::BranchKind(TimingCode(insn)));
            light = liteShadow.TakenLite(insn, a, now, code);
        } else {
            light = liteShadow.AccessLite(insn, a, bytes, write, now, code);
        }
        LiteTally &t = liteTally[kind][Sh3Timing::liteN > 33 ? 33 : Sh3Timing::liteN][Sh3Timing::liteM > 3 ? 3 : Sh3Timing::liteM];
        t.events++;
        t.full += full;
        t.light += light;
        t.fullSq += static_cast<uint64>(full) * full;
    }
    void LiteReport() {
        if (!liteStats) {
            return;
        }
        for (int k = 0; k < 5; k++) {
            for (int n = 0; n < 34 * 4; n++) {
                const LiteTally &t = liteTally[k][n / 4][n % 4];
                if (t.events) {
                    fprintf(liteStats, "%d %d %d %llu %llu %llu %llu\n", k, n / 4, n % 4, static_cast<unsigned long long>(t.events),
                            static_cast<unsigned long long>(t.full), static_cast<unsigned long long>(t.light),
                            static_cast<unsigned long long>(t.fullSq));
                }
            }
        }
        fflush(liteStats);
    }
    uint16 TimingCode(uint32 p) const {
        if (!IsRam(p)) {
            return 0;
        }
        uint16 op;
        std::memcpy(&op, ram + (p & (kRamSize - 2)), 2);
        return __builtin_bswap16(op);
    }
    // (the full model's, out of line: so the light model's path stays small where it is inlined. [[likely]] on the
    // light one only orders the code: a branch on `lite`, which a run does not change, predicts either way)
    // (SPELUNK_TIMING_SCALE=F: the full model's extra cycles times F, dithered by the cycle count: how far the late
    // frames move for a small change of the model, the band the light model is judged against, docs/SLOWDOWN.md)
    uint32 timingScale = 0; // (in 1/65536ths; 0: as it is)
    uint32 Scaled(uint32 extra) const {
        return timingScale ? static_cast<uint32>((static_cast<uint64>(extra) * timingScale + (cycles & 0xFFFF)) >> 16) : extra;
    }
    __attribute__((noinline)) void TimeAccessFull(uint32 a, uint32 bytes, bool write) {
        const uint64 now = cycles;
        cycles += Scaled(memoryTiming.Access(timingPaths, at, a, bytes, write, inSlot, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); }));
        if (liteStats) [[unlikely]] {
            LiteShadow(0, at, a, bytes, write, now, static_cast<uint32>(cycles - now));
        }
    }
    __attribute__((noinline)) void TimeBranchFull(uint32 branch, uint32 target) {
        const uint64 now = cycles;
        cycles += Scaled(memoryTiming.Taken(timingPaths, branch, target, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); }));
        if (liteStats) [[unlikely]] {
            LiteShadow(1, branch, target, 0, false, now, static_cast<uint32>(cycles - now));
        }
    }
#ifndef SPELUNK_SH2
    void TimeAccess(uint32 a, uint32 bytes, bool write) {
#ifdef SPELUNK_SHADOW_TIMING
        const uint32 want = refTiming.Access(refPaths, at, a, bytes, write, inSlot, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); });
        const uint32 got = memoryTiming.Access(timingPaths, at, a, bytes, write, inSlot, cycles,
                                               [this](uint32 p) -> uint16 { return TimingCode(p); });
        ShadowEvent(write ? 'W' : 'R', at, a, bytes, got, want);
        cycles += got;
#else
        if (lite) [[likely]] {
            cycles += memoryTiming.AccessLite(at, a, bytes, write, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); });
        } else {
            TimeAccessFull(a, bytes, write);
        }
#endif
        if (at == poll.reader) [[unlikely]] {
            poll.read = cycles; // (the poll loop's read: when it is made, after what the model charged)
        }
    }
    // A taken branch (or any instruction that set the PC) at `branch`, its delay slot run and counted: PC is where it
    // went. Translated code calls it at the same point
    void TimeBranch(uint32 branch, uint32 target) {
#ifdef SPELUNK_SHADOW_TIMING
        const uint32 want = refTiming.Taken(refPaths, branch, target, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); });
        const uint32 got = memoryTiming.Taken(timingPaths, branch, target, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); });
        ShadowEvent('B', branch, target, 0, got, want);
        cycles += got;
#else
        if (lite) [[likely]] {
            cycles += memoryTiming.TakenLite(branch, target, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); });
        } else {
            TimeBranchFull(branch, target);
        }
#endif
        if (branch == target + 4) [[unlikely]] {
            PollTurn(target);
        }
    }
#endif
#ifndef SPELUNK_SH2
    // The translated code's events, where their paths were worked out ahead (TimingSite): the same cycles and the same
    // state as TimeAccess and TimeBranch, which run them where the model is not on the site's path (sh3.cpp)
    void TimeAccessAt(uint32 a, uint32 bytes, const TimingSite &site);
    void TimeWriteAt(uint32 a, uint32 bytes, const TimingSite &site);
    void TimeBranchAt(uint32 target, const TimingSite &site);
    void TimeBranchAtSlow(uint32 target, const TimingSite &site);
    bool sitesOff = false; // (TimeAccess and TimeBranch alone: the light model; `sitesNever`)
    bool sitesNever = false; // (SPELUNK_NO_SITES, or a tool that looks at every event)
    void SetLite(bool on) {
        lite = on;
        sitesOff = lite || sitesNever;
    }
    uint64 siteEvents = 0, siteMissed = 0; // (counted in the shadow build)
#endif
    // The games' waits (docs/SLOWDOWN.md, "The poll loop"): a loop of four instructions that turns until what it reads
    // says to go on. Two shapes: the frame's wait, `sub Rm,Rn; cmp/hi Rm,Rn; bt/s back; mov.l @Rm,Rn`, reading a word
    // of main RAM or a timer's TCNT in the delay slot, until enough has counted; and the blitter's, `mov.l @Rm,R0;
    // tst #imm,R0; bt/s back; nop`, reading the blitter's status until it says it is done. Most of a busy frame's
    // timing events are their turns, each the same as the one before. Once two turns in a row have cost the same and
    // moved the model's state the same way (every field the same, or later by the turn's cycles), the turns after
    // them, up to the loop's end or the block's stop, are worked out here instead of run: the registers as the
    // instructions leave them, what each turn's read gives then, the model's state moved on by the same steps. Native
    // mode only (the interpreter's blocks mode, which tools/check.sh compares with, runs every turn). The shadow build
    // (tools/shadow/) runs every skip both ways and compares them
    struct PollLoop {
        uint32 head = 0, reader = 0xFFFFFFFFu; // (the loop's first instruction and the one that reads; none: 0, none)
        uint8 n0 = 0, m0 = 0, n1 = 0, m1 = 0, n3 = 0, m3 = 0; // (sub Rm0,Rn0; cmp/hi Rm1,Rn1; mov.l @Rm3,Rn3)
        bool status = false; // (the blitter's shape: mov.l @Rm3,R0; tst #mask,R0)
        uint8 mask = 0;
        int turns = 0;                // (turns seen in a row, each ending where the one before did)
        uint64 end = 0, read = 0;     // (the last turn's end, and this turn's read)
        uint64 cost = 0, readAt = 0;  // (the last turn's cycles, and its read's cycles into the turn)
        uint32 moved = 0;             // (the model's time fields the last turn moved, by its cycles: kPoll... bits)
        Sh3Timing before;             // (the model at the last turn's end)
    } poll;
    bool pollSkip = true; // (SPELUNK_NO_POLL_SKIP: every turn run)
    bool pollInside = false; // (the shadow build's turns run the slow way: no skip within them)
    uint64 pollSkips = 0, pollTurnsSkipped = 0, pollStatusTurns = 0; // (pollStatusTurns: the blitter-wait shape's)
    void PollTurn(uint32 target);
    bool PollReadable(uint32 a);
#ifndef SPELUNK_SH2
    void PollForget() {
        poll.head = 0;
        poll.reader = 0xFFFFFFFFu;
        poll.turns = 0;
    }
#endif
#ifdef SPELUNK_SHADOW_TIMING
    // The shadow build (tools/shadow/): the reference model (machine/bus_timing_ref.h) run beside the one in use, at
    // every event, and the two compared; the first difference stops the run with both states (ShadowFail)
    ref::Sh3Timing refTiming;
    ref::Sh3Paths refPaths;
    uint64 shadowEvents = 0;
    uint64 shadowSkips = 0, shadowSkipTurns = 0; // (poll-loop skips checked against the turns run, PollTurn)
    uint64 shadowAtOnce = 0; // (of them, worked out all at once, and checked against turn by turn as well)
    struct ShadowRecord {
        char kind;
        uint32 insn, address, bytes, got, want;
        uint64 cycles;
    };
    ShadowRecord shadowLog[64] = {};
    void ShadowEvent(char kind, uint32 insn, uint32 address, uint32 bytes, uint32 got, uint32 want) {
        shadowLog[shadowEvents & 63] = {kind, insn, address, bytes, got, want, cycles};
        shadowEvents++;
        if (got != want || !TimingScalarsEqual(memoryTiming, refTiming) ||
            !TimingSetsEqual(memoryTiming, refTiming, insn, address) ||
            ((shadowEvents & 255) == 0 && !TimingCacheEqual(memoryTiming, refTiming))) [[unlikely]] {
            ShadowFail("event");
        }
    }
    // Both whole, at a frame's end (the board's), and wherever the model was changed outside an event
    void ShadowCheckWhole(const char *where) {
        if (!TimingScalarsEqual(memoryTiming, refTiming) || !TimingCacheEqual(memoryTiming, refTiming)) {
            ShadowFail(where);
        }
    }
    [[noreturn]] void ShadowFail(const char *where);
    // (a state loaded: the reference given the same state, and its own paths forgotten as the model's are)
    void ShadowSync() {
        TimingCopy(memoryTiming, refTiming);
        refPaths.Forget();
    }
#endif
    uint8 Load8(uint32 a) {
        if (IsRam(a)) [[likely]] {
            return ram[a & (kRamSize - 1)];
        }
        return static_cast<uint8>(ReadSlow(a, 1));
    }
    uint8 Read8(uint32 a) {
        if (timing) [[unlikely]] {
            TimeAccess(a, 1, false);
        }
        return Load8(a);
    }
    uint16 Load16(uint32 a) {
        if (IsRam(a)) [[likely]] {
            uint16 v;
            std::memcpy(&v, ram + (a & (kRamSize - 2)), 2);
            return __builtin_bswap16(v);
        }
        return static_cast<uint16>(ReadSlow(a & ~1u, 2));
    }
    uint16 Read16(uint32 a) {
        if (timing) [[unlikely]] {
            TimeAccess(a, 2, false);
        }
        return Load16(a);
    }
    uint32 Load32(uint32 a) {
        if (IsRam(a)) [[likely]] {
            uint32 v;
            std::memcpy(&v, ram + (a & (kRamSize - 4)), 4);
            return __builtin_bswap32(v);
        }
        return ReadSlow(a & ~3u, 4);
    }
    uint32 Read32(uint32 a) {
        if (timing) [[unlikely]] {
            TimeAccess(a, 4, false);
        }
        return Load32(a);
    }
    // Main RAM's 4 KB pages, each with the generation of its last write while a keep is live (Cv1000::KeepNow: run-ahead
    // and online play's rollback copy, and put back, only the pages written since); null while none has been made
    uint32 *pageWritten = nullptr;
    uint32 writeGen = 1;
    void NoteRamWrite(uint32 a) {
        if (pageWritten) [[unlikely]] {
            pageWritten[(a & (kRamSize - 1)) >> 12] = writeGen;
        }
    }
    void Store8(uint32 a, uint8 v) {
        if (watching) [[unlikely]] {
            Watch(a, v, 1);
        }
        if (IsRam(a)) [[likely]] {
            NoteCodeWrite(a);
            NoteRamWrite(a);
            ram[a & (kRamSize - 1)] = v;
            return;
        }
        WriteSlow(a, v, 1);
    }
    void Write8(uint32 a, uint8 v) {
        if (timing) [[unlikely]] {
            TimeAccess(a, 1, true);
        }
        Store8(a, v);
    }
    void Store16(uint32 a, uint16 v) {
        if (watching) [[unlikely]] {
            Watch(a, v, 2);
        }
        if (IsRam(a)) [[likely]] {
            NoteCodeWrite(a);
            NoteRamWrite(a);
            v = __builtin_bswap16(v);
            std::memcpy(ram + (a & (kRamSize - 2)), &v, 2);
            return;
        }
        WriteSlow(a & ~1u, v, 2);
    }
    void Write16(uint32 a, uint16 v) {
        if (timing) [[unlikely]] {
            TimeAccess(a, 2, true);
        }
        Store16(a, v);
    }
    void Store32(uint32 a, uint32 v) {
        if (watching) [[unlikely]] {
            Watch(a, v, 4);
        }
        if (IsRam(a)) [[likely]] {
            NoteCodeWrite(a);
            NoteRamWrite(a);
            v = __builtin_bswap32(v);
            std::memcpy(ram + (a & (kRamSize - 4)), &v, 4);
            return;
        }
        WriteSlow(a & ~3u, v, 4);
    }
    void Write32(uint32 a, uint32 v) {
        if (timing) [[unlikely]] {
            TimeAccess(a, 4, true);
        }
        Store32(a, v);
    }
#ifndef SPELUNK_SH2
    // (the same, made by the translated code at one of its sites)
    uint8 Read8(uint32 a, const TimingSite &site) {
        if (timing) [[unlikely]] {
            TimeAccessAt(a, 1, site);
        }
        return Load8(a);
    }
    void Write8(uint32 a, uint8 v, const TimingSite &site) {
        if (timing) [[unlikely]] {
            TimeWriteAt(a, 1, site);
        }
        Store8(a, v);
    }
    uint16 Read16(uint32 a, const TimingSite &site) {
        if (timing) [[unlikely]] {
            TimeAccessAt(a, 2, site);
        }
        return Load16(a);
    }
    void Write16(uint32 a, uint16 v, const TimingSite &site) {
        if (timing) [[unlikely]] {
            TimeWriteAt(a, 2, site);
        }
        Store16(a, v);
    }
    uint32 Read32(uint32 a, const TimingSite &site) {
        if (timing) [[unlikely]] {
            TimeAccessAt(a, 4, site);
        }
        return Load32(a);
    }
    void Write32(uint32 a, uint32 v, const TimingSite &site) {
        if (timing) [[unlikely]] {
            TimeWriteAt(a, 4, site);
        }
        Store32(a, v);
    }
#endif
    uint16 Fetch(uint32 a) {
        if (IsRam(a)) [[likely]] {
            uint16 v;
            std::memcpy(&v, ram + (a & (kRamSize - 2)), 2);
            return __builtin_bswap16(v);
        }
        return bus->Fetch(a & 0x1FFFFFFEu);
    }
    // --- blocks and translations (runtime/blocks.h, runtime/dispatch.cpp) ---
    enum class Mode { Interpreter, Blocks, Native };
    Mode mode = Mode::Interpreter;
    static constexpr uint32 kPages = kRamSize >> 12;
    uint8 codeMark[kPages] = {};   // pages of RAM that hold translated code
    uint32 pageEpoch[kPages] = {}; // moved on by each write to such a page
    void NoteCodeWrite(uint32 a) {
        const uint32 page = (a & (kRamSize - 1)) >> 12;
        if (codeMark[page]) [[unlikely]] {
            ++pageEpoch[page];
        }
    }
    // Writes to RAM from outside the CPU
    void NoteRamWrite(uint32 a, uint32 length);
    void InstallTranslations();
    // One block by the interpreter (the reference the translations are checked against)
    void InterpretBlock();
    // Blocks seen (for the translator): written out by SaveRecording
    // (each version of a block's bytes at an address is recorded once). With `recordStatic`, blocks the recorded ones
    // can go to that never ran are found in RAM as they are recorded (branch and call targets, the way on past a
    // conditional branch or a call): `recordStatic` steps of that from each, written out marked as found that way
    bool recording = false;
    unsigned recordStatic = 0;
    void SaveRecording(const char *path) const;
    // The blocks the interpreter ran in native mode, by address, with how often (SPELUNK_INTERPRETED=FILE on the
    // runners: what is left for the translator)
    bool countInterpreted = false;
    void SaveInterpreted(const char *path);
    uint64 nativeBlocks = 0, interpretedBlocks = 0;
    // The board's next event (the blitter's IRQ1): Bus::Event is called at the first instruction or block boundary at or
    // after it, and at the latest when Run returns. Not state: the board sets it again when a state is loaded
    uint64 eventAt = ~0ull;
    void Schedule(uint64 at) {
        eventAt = at;
        if (at < blockStop) {
            blockStop = at;
        }
    }
    uint64 blockStop = 0; // (where RunBlocks stops: a translated block that loops to itself checks it as the dispatcher would)

    // --- on-chip peripherals (0xFFFFFExx, and 0xA4000000 up) ---
    uint32 ReadRegister(uint32 a, unsigned size);
    void WriteRegister(uint32 a, uint32 value, unsigned size);
    // Timers: brought up to the CPU's time (their counters are worked out lazily); the cycle of the next underflow
    void SyncTimers();
    uint64 NextTimerEvent() const;

    // Debugging: addresses where the registers are printed when reached (SPELUNK_BREAK=addr,addr...)
    std::vector<uint32> breakpoints;
    // Debugging: writes to main RAM in [watchLo, watchHi) are reported (SPELUNK_WATCH=lo-hi, physical)
    uint32 watchLo = 0, watchHi = 0;
    // Every write the CPU makes while `journal` is set is noted there first, with what it wrote over (the rewrites'
    // checks and their stepping aside: runtime/rewrite.h). A write outside main RAM is noted with `hardware` set
    struct Written {
        uint32 address;
        uint8 size;
        bool hardware;
        uint32 old;
        uint32 value;
    };
    std::vector<Written> *journal = nullptr;
    bool watching = false; // (either of the two: a write goes through Watch)
    void SetJournal(std::vector<Written> *j) {
        journal = j;
        watching = journal || watchHi;
    }
    // One block from PC, as the dispatcher runs it: C++ at the address first (unless `native` is false), then its
    // translation, else the interpreter (the rewrites' calls of the game's own routines: runtime/rewrite.h)
    void RunOneBlock(bool native = true);
    // C++ at an address (rewrites, hooks): when PC reaches it (as a block starts), `fn` runs instead of guest code,
    // and sets PC itself (to PR, for a call); or it returns false and the guest code there runs after all
    using NativeCall = bool (*)(SH3 &cpu, void *context);
    void SetNativeCall(uint32 address, NativeCall fn, void *context) {
        const uint32 phys = address & 0x1FFFFFFFu;
        m_quick.assign(kQuick, Quick{}); // (none kept at this page)
        m_quickTranslation.assign(kQuick, nullptr);
        m_nativeCalls[phys] = {fn, context};
        if (m_nativePages.empty()) {
            m_nativePages.assign(kPages, 0);
        }
#ifdef SPELUNK_SH2
        // (Sol Divide's and Kaneko Super Nova's programs run from ROM: pages of their own after the RAM's)
        if (IsFlash(phys)) {
            m_nativePages.resize(kNativePages, 0);
            m_nativePages[NativePage(phys)] = 1;
            return;
        }
#endif
        m_nativePages[(phys & (kRamSize - 1)) >> 12] = 1;
    }
    bool HasNativeCall(uint32 address) const {
        return m_nativeCalls.count(address & 0x1FFFFFFFu) != 0;
    }
    // (the page stays marked: a lookup that finds nothing there)
    void ClearNativeCall(uint32 address) {
        m_nativeCalls.erase(address & 0x1FFFFFFFu);
    }
    // (true if one ran: the caller goes on from the PC it set)
    bool RunNativeCall() {
#ifdef SPELUNK_SH2
        if ((!IsRam(PC) && !IsFlash(PC)) || m_nativePages.empty()) [[likely]] {
            return false;
        }
        const size_t page = NativePage(PC);
        if (page >= m_nativePages.size() || !m_nativePages[page]) [[likely]] {
            return false;
        }
#else
        if (m_nativePages.empty() || !IsRam(PC) || !m_nativePages[(PC & (kRamSize - 1)) >> 12]) [[likely]] {
            return false;
        }
#endif
        const auto it = m_nativeCalls.find(PC & 0x1FFFFFFFu);
        if (it == m_nativeCalls.end()) {
            return false;
        }
        if (!it->second.first(*this, it->second.second)) {
            return false;
        }
        cycles += 4;
        return true;
    }
    // Debugging and checks: called once when PC first reaches `stopPc` (a block's start; physical compare)
    uint32 stopPc = 0xFFFFFFFFu;
    std::function<void()> onStopPc;
    void Watch(uint32 a, uint32 v, unsigned size);
    void Report(const char *why) const;

    // The decoding table: one function per opcode (sh3_ops.h)
    static OpFn s_ops[0x10000];
    static uint8 s_cycles[0x10000];

    void Serialize(Archive &ar);
    // Run-ahead: while set, reading the state back leaves the translations' page marks alone (the board, which puts
    // RAM back itself, moves on only the pages whose code changed)
    bool keepEpochs = false;
    // Run-ahead and rollback: while set, reading the state back keeps the timing model's paths (the board, which puts
    // RAM back itself, then has those over the blocks written since forgotten: Sh3Paths::PutBack)
    bool keepPaths = false;
    // Every register as text, one per line (checks: two runs compared by name)
    void Describe(FILE *out) const;

    struct Translation {
        const struct NativeBlock *block = nullptr;
        Translation *next = nullptr; // (the same RAM run at another segment's address)
        uint32 epoch = UINT32_MAX, epoch2 = UINT32_MAX;
        bool valid = false;
        // (the games' waits with the timing model off, WaitAhead: -1 not looked at yet, 0 no wait, 1 the frame's, 3 one of the
        // SH-2 games' (m_waitLoops), 2 the blitter's, with its registers, the blitter's mask and a turn's cycles)
        sint8 wait = -1;
        uint8 n0 = 0, m0 = 0, n1 = 0, m1 = 0, m3 = 0, mask = 0;
        uint32 waitCost = 0;
    };
    // The frame's wait and the blitter's with the timing model off (docs/SLOWDOWN.md, "The poll loop"): the turns before
    // the block's last worked out at once, the block running that one itself
    void WaitAhead(Translation &t);
#ifdef SPELUNK_SH2
    // (one of the SH-2 games' waits, as read from its code)
    struct WaitLoop {
        enum Kind : uint8 { Literal, Load32, Load16, Load8, Count, Store, Test, Equal, Above, Leave, Back };
        struct Op {
            Kind kind;
            uint8 rn = 0, rm = 0;
            uint32 value = 0; // (a literal's address, a comparison's number, the T that goes on turning)
        };
        Op ops[12];
        unsigned count = 0;
        uint32 cost = 0; // (a turn's cycles)
    };
    std::vector<WaitLoop> m_waitLoops;
    bool ReadWaitLoop(uint32 head, WaitLoop &w);
    void WaitLoopAhead(const WaitLoop &w);
    bool WaitLoopTurns(const WaitLoop &w, uint64 turns); // (`turns` of it: the counter moved on; false: not alike)
    // The loop turning with the timing model on, as its last turn left it (not state: forgotten at an interrupt and
    // when a state is read)
    struct Turning {
        uint32 head = 1, epoch = 0; // (1: none; its page of RAM as its code was read)
        bool wait = false;
        unsigned alike = 0;
        uint64 end = 0, cost = 0;
        int64_t times[3] = {};
        uint32 flags = 0, fills = 0, began = 0;
        WaitLoop loop;
    } m_turning;
    void LoopTurn(uint32 head);
#endif
    void BlitterWaitAhead(const Translation &t);
    uint64 waitSkips = 0, waitTurnsSkipped = 0, waitStatusTurns = 0; // (waitStatusTurns: the blitter's)

private:
    std::unordered_map<uint32, std::pair<NativeCall, void *>> m_nativeCalls;
    std::vector<uint8> m_nativePages;
    std::vector<Translation *> m_pages[kPages]; // (per page, one slot per halfword once the page has any)
    std::unordered_map<uint32, Translation *> m_flash; // (the flash's translations, by address: it never changes)
    std::vector<Translation> m_translations;
    struct Recorded {
        uint32 pc;
        bool found; // (found by following the code, not run)
        std::vector<uint8> bytes;
    };
    std::vector<Recorded> m_recorded;
    std::unordered_map<uint32, std::vector<uint32>> m_recordedAt; // (each address's versions: indexes into m_recorded)
    std::unordered_map<uint32, uint64> m_interpretedAt;
    // The block at `pc` as RAM holds it now (by the shared rule), recorded unless this version already is; true if new
    bool RecordBlock(uint32 pc, bool found);
    void FollowBlock(uint32 pc, unsigned steps);
    Translation *Lookup(uint32 pc);
    // The blocks run last, by address: what Lookup found, good while neither page the block is on has been written (its
    // epochs), and no C++ stands in for code on its page. (`pc` 1: none; no block starts at an odd address)
    struct Quick {
        uint32 pc = 1, epoch = 0, epoch2 = 0;
        uint16 page = 0, page2 = 0;
        void (*run)(SH3 &) = nullptr;
    };
    static constexpr uint32 kQuick = 4096;
    std::vector<Quick> m_quick = std::vector<Quick>(kQuick);
    // (the translation each kept block came from: WaitAhead with the timing model off needs its wait)
    std::vector<Translation *> m_quickTranslation = std::vector<Translation *>(kQuick);
    static_assert(kPages <= 0x10000);
    bool KeepQuick(Quick &quick, const Translation &t);
    void RunBlocks(uint64 stop);

    uint32 ReadSlow(uint32 a, unsigned size);
    void WriteSlow(uint32 a, uint32 v, unsigned size);
    void SwapBanks();

    uint32 irqLines = 0; // the IRQ pins asserted and not yet taken

    // Interrupt controller
    uint16 ICR0 = 0, ICR1 = 0, ICR2 = 0, IPRA = 0, IPRB = 0, IPRC = 0, IPRD = 0, IPRE = 0;
    uint32 INTEVT = 0, INTEVT2 = 0, EXPEVT = 0, TRA = 0;
    // Timer unit
    struct Timer {
        uint32 TCOR = 0xFFFFFFFFu, TCNT = 0xFFFFFFFFu;
        uint16 TCR = 0;
        uint64 base = 0; // the cycle TCNT was last worked out at
    } tmu[3];
    uint8 TOCR = 0, TSTR = 0;
    // Cache and MMU registers kept as plain values
    uint32 CCR = 0, MMUCR = 0, PTEH = 0, PTEL = 0, TTB = 0, TEA = 0;
    // DMA controller: four channels (the games read the NAND flash a page at a time through channel 0)
    uint32 SAR[4] = {}, DAR[4] = {}, DMATCR[4] = {}, CHCR[4] = {}, DMAOR = 0;
    void RunDma(unsigned channel);
    std::array<uint8, 11> portOut{};   // what was last written to each port's data register
    // Other registers games write and read back, by address (the old hash let two of them overwrite each other)
    struct MiscReg {
        uint32 address = 0, value = 0;
    };
    std::vector<MiscReg> misc;
    uint32 ReadMisc(uint32 a);
    void WriteMisc(uint32 a, uint32 v);
};

} // namespace spelunk

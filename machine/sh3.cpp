// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
#include "sh3.h"
#include "sh3_ops.h"

#include "../runtime/state.h"

#include <cstdio>
#include <cstdlib>

#ifdef SPELUNK_SHADOW_TIMING
#define SHADOW_TIMING_ALSO(x) x
#else
#define SHADOW_TIMING_ALSO(x)
#endif

namespace spelunk {

OpFn SH3::s_ops[0x10000];
uint8 SH3::s_cycles[0x10000];

namespace {
    struct Pattern {
        uint16 mask, match;
        OpFn fn;
        uint8 cycles;
    };
    using namespace ops;
    // Every SH-3 instruction, by the bits that identify it (the fixed parts of the opcode)
    const Pattern kPatterns[] = {
        // 0000
        {0xF0FF, 0x0002, STC_SR, 1}, {0xF0FF, 0x0012, STC_GBR, 1}, {0xF0FF, 0x0022, STC_VBR, 1},
        {0xF0FF, 0x0032, STC_SSR, 1}, {0xF0FF, 0x0042, STC_SPC, 1}, {0xF08F, 0x0082, STC_BANK, 1},
        {0xF0FF, 0x0003, BSRF, 2}, {0xF0FF, 0x0023, BRAF, 2}, {0xF0FF, 0x0083, PREF, 1},
        {0xF00F, 0x0004, MOVB_S0, 1}, {0xF00F, 0x0005, MOVW_S0, 1}, {0xF00F, 0x0006, MOVL_S0, 1},
        {0xF00F, 0x0007, MULL, 2}, {0xFFFF, 0x0008, CLRT, 1}, {0xFFFF, 0x0018, SETT, 1},
        {0xFFFF, 0x0028, CLRMAC, 1}, {0xFFFF, 0x0038, LDTLB, 1}, {0xFFFF, 0x0048, CLRS, 1},
        {0xFFFF, 0x0058, SETS, 1}, {0xFFFF, 0x0009, NOP, 1}, {0xFFFF, 0x0019, DIV0U, 1}, {0xF0FF, 0x0029, MOVT, 1},
        {0xF0FF, 0x000A, STS_MACH, 1}, {0xF0FF, 0x001A, STS_MACL, 1}, {0xF0FF, 0x002A, STS_PR, 1},
        {0xFFFF, 0x000B, RTS, 2}, {0xFFFF, 0x001B, SLEEP, 4}, {0xFFFF, 0x002B, RTE, 4},
        {0xF00F, 0x000C, MOVB_L0, 1}, {0xF00F, 0x000D, MOVW_L0, 1}, {0xF00F, 0x000E, MOVL_L0, 1},
        {0xF00F, 0x000F, MACL, 2},
        // 0001, 0101
        {0xF000, 0x1000, MOVL_S4, 1}, {0xF000, 0x5000, MOVL_L4, 1},
        // 0010
        {0xF00F, 0x2000, MOVB_S, 1}, {0xF00F, 0x2001, MOVW_S, 1}, {0xF00F, 0x2002, MOVL_S, 1},
        {0xF00F, 0x2004, MOVB_M, 1}, {0xF00F, 0x2005, MOVW_M, 1}, {0xF00F, 0x2006, MOVL_M, 1},
        {0xF00F, 0x2007, DIV0S, 1}, {0xF00F, 0x2008, TST, 1}, {0xF00F, 0x2009, AND, 1}, {0xF00F, 0x200A, XOR, 1},
        {0xF00F, 0x200B, OR, 1}, {0xF00F, 0x200C, CMPSTR, 1}, {0xF00F, 0x200D, XTRCT, 1},
        {0xF00F, 0x200E, MULUW, 1}, {0xF00F, 0x200F, MULSW, 1},
        // 0011
        {0xF00F, 0x3000, CMPEQ, 1}, {0xF00F, 0x3002, CMPHS, 1}, {0xF00F, 0x3003, CMPGE, 1},
        {0xF00F, 0x3004, DIV1, 1}, {0xF00F, 0x3005, DMULU, 2}, {0xF00F, 0x3006, CMPHI, 1},
        {0xF00F, 0x3007, CMPGT, 1}, {0xF00F, 0x3008, SUB, 1}, {0xF00F, 0x300A, SUBC, 1}, {0xF00F, 0x300B, SUBV, 1},
        {0xF00F, 0x300C, ADD, 1}, {0xF00F, 0x300D, DMULS, 2}, {0xF00F, 0x300E, ADDC, 1}, {0xF00F, 0x300F, ADDV, 1},
        // 0100
        {0xF0FF, 0x4000, SHLL, 1}, {0xF0FF, 0x4001, SHLR, 1}, {0xF0FF, 0x4002, STSL_MACH, 1},
        {0xF0FF, 0x4003, STCL_SR, 1}, {0xF0FF, 0x4004, ROTL, 1}, {0xF0FF, 0x4005, ROTR, 1},
        {0xF0FF, 0x4006, LDSL_MACH, 1}, {0xF0FF, 0x4007, LDCL_SR, 7}, {0xF0FF, 0x4008, SHLL2, 1},
        {0xF0FF, 0x4009, SHLR2, 1}, {0xF0FF, 0x400A, LDS_MACH, 1}, {0xF0FF, 0x400B, JSR, 2},
        {0xF0FF, 0x400E, LDC_SR, 5}, {0xF0FF, 0x4010, DT, 1}, {0xF0FF, 0x4011, CMPPZ, 1},
        {0xF0FF, 0x4012, STSL_MACL, 1}, {0xF0FF, 0x4013, STCL_GBR, 1}, {0xF0FF, 0x4015, CMPPL, 1},
        {0xF0FF, 0x4016, LDSL_MACL, 1}, {0xF0FF, 0x4017, LDCL_GBR, 5}, {0xF0FF, 0x4018, SHLL8, 1},
        {0xF0FF, 0x4019, SHLR8, 1}, {0xF0FF, 0x401A, LDS_MACL, 1}, {0xF0FF, 0x401B, TASB, 3},
        {0xF0FF, 0x401E, LDC_GBR, 3}, {0xF0FF, 0x4020, SHAL, 1}, {0xF0FF, 0x4021, SHAR, 1},
        {0xF0FF, 0x4022, STSL_PR, 1}, {0xF0FF, 0x4023, STCL_VBR, 1}, {0xF0FF, 0x4024, ROTCL, 1},
        {0xF0FF, 0x4025, ROTCR, 1}, {0xF0FF, 0x4026, LDSL_PR, 1}, {0xF0FF, 0x4027, LDCL_VBR, 5},
        {0xF0FF, 0x4028, SHLL16, 1}, {0xF0FF, 0x4029, SHLR16, 1}, {0xF0FF, 0x402A, LDS_PR, 1},
        {0xF0FF, 0x402B, JMP, 2}, {0xF0FF, 0x402E, LDC_VBR, 3}, {0xF0FF, 0x4033, STCL_SSR, 1},
        {0xF0FF, 0x4037, LDCL_SSR, 5}, {0xF0FF, 0x403E, LDC_SSR, 3}, {0xF0FF, 0x4043, STCL_SPC, 1},
        {0xF0FF, 0x4047, LDCL_SPC, 5}, {0xF0FF, 0x404E, LDC_SPC, 3}, {0xF08F, 0x4083, STCL_BANK, 2},
        {0xF08F, 0x4087, LDCL_BANK, 5}, {0xF08F, 0x408E, LDC_BANK, 3}, {0xF00F, 0x400C, SHAD, 1},
        {0xF00F, 0x400D, SHLD, 1}, {0xF00F, 0x400F, MACW, 2},
        // 0110
        {0xF00F, 0x6000, MOVB_L, 1}, {0xF00F, 0x6001, MOVW_L, 1}, {0xF00F, 0x6002, MOVL_L, 1},
        {0xF00F, 0x6003, MOV, 1}, {0xF00F, 0x6004, MOVB_P, 1}, {0xF00F, 0x6005, MOVW_P, 1},
        {0xF00F, 0x6006, MOVL_P, 1}, {0xF00F, 0x6007, NOT, 1}, {0xF00F, 0x6008, SWAPB, 1},
        {0xF00F, 0x6009, SWAPW, 1}, {0xF00F, 0x600A, NEGC, 1}, {0xF00F, 0x600B, NEG, 1},
        {0xF00F, 0x600C, EXTUB, 1}, {0xF00F, 0x600D, EXTUW, 1}, {0xF00F, 0x600E, EXTSB, 1},
        {0xF00F, 0x600F, EXTSW, 1},
        // 0111
        {0xF000, 0x7000, ADD_I, 1},
        // 1000
        {0xFF00, 0x8000, MOVB_S4, 1}, {0xFF00, 0x8100, MOVW_S4, 1}, {0xFF00, 0x8400, MOVB_L4, 1},
        {0xFF00, 0x8500, MOVW_L4, 1}, {0xFF00, 0x8800, CMPEQ_I, 1}, {0xFF00, 0x8900, BT, 1},
        {0xFF00, 0x8B00, BF, 1}, {0xFF00, 0x8D00, BTS, 1}, {0xFF00, 0x8F00, BFS, 1},
        // 1001 - 1110
        {0xF000, 0x9000, MOVW_PC, 1}, {0xF000, 0xA000, BRA, 2}, {0xF000, 0xB000, BSR, 2},
        {0xFF00, 0xC000, MOVB_SG, 1}, {0xFF00, 0xC100, MOVW_SG, 1}, {0xFF00, 0xC200, MOVL_SG, 1},
        {0xFF00, 0xC300, TRAPA, 6}, {0xFF00, 0xC400, MOVB_LG, 1}, {0xFF00, 0xC500, MOVW_LG, 1},
        {0xFF00, 0xC600, MOVL_LG, 1}, {0xFF00, 0xC700, MOVA, 1}, {0xFF00, 0xC800, TST_I, 1},
        {0xFF00, 0xC900, AND_I, 1}, {0xFF00, 0xCA00, XOR_I, 1}, {0xFF00, 0xCB00, OR_I, 1},
        {0xFF00, 0xCC00, TSTB_G, 3}, {0xFF00, 0xCD00, ANDB_G, 3}, {0xFF00, 0xCE00, XORB_G, 3},
        {0xFF00, 0xCF00, ORB_G, 3}, {0xF000, 0xD000, MOVL_PC, 1}, {0xF000, 0xE000, MOV_I, 1},
    };

    // (the SH-2's where they are not the SH-3's: tools/translate.py reads these too, for a game of that hardware)
    struct Sh2Cycles {
        OpFn fn;
        uint8 cycles;
    };
    [[maybe_unused]] const Sh2Cycles kSh2Cycles[] = {
        {SLEEP, 3}, {TRAPA, 8}, {TASB, 4}, {MACL, 3}, {MACW, 3}, {LDC_SR, 1}, {LDC_GBR, 1}, {LDC_VBR, 1},
        {LDCL_SR, 3}, {LDCL_GBR, 3}, {LDCL_VBR, 3}, {STCL_SR, 2}, {STCL_GBR, 2}, {STCL_VBR, 2},
    };

    bool g_built = [] {
        for (uint32 op = 0; op < 0x10000; op++) {
            SH3::s_ops[op] = ops::ILLEGAL;
            SH3::s_cycles[op] = 1;
            for (const Pattern &p : kPatterns) {
                if ((op & p.mask) == p.match) {
                    SH3::s_ops[op] = p.fn;
                    SH3::s_cycles[op] = p.cycles;
#ifdef SPELUNK_SH2
                    for (const Sh2Cycles &own : kSh2Cycles) {
                        if (own.fn == p.fn) {
                            SH3::s_cycles[op] = own.cycles;
                        }
                    }
#endif
                    break;
                }
            }
        }
        return true;
    }();
} // namespace

namespace ops {
    void ILLEGAL(SH3 &c, uint16 op) {
        static int reported = 0;
        if (reported++ < 4) {
            fprintf(stderr, "sh3: illegal instruction %04X at %08X\n", op, c.PC);
            c.Report("illegal");
        }
        c.TakeException(c.inSlot ? 0x1A0 : 0x180, c.PC);
        c.branched = true;
    }

    void RunDelaySlot(SH3 &c, uint32 target) {
        const uint32 slot = c.PC + 2;
        const uint16 op = c.Fetch(slot);
        c.PC = slot;
        c.at = slot;
        c.inSlot = true;
        c.branched = false;
        SH3::s_ops[op](c, op);
        c.cycles += SH3::s_cycles[op];
        c.inSlot = false;
        c.PC = target;
        c.branched = true;
    }
} // namespace ops

SH3::SH3() {
    (void)g_built;
    Sh3Timing::opCycles = s_cycles;
#ifdef SPELUNK_SH2
    static const bool sh2Table = (Sh2Timing::MakeTable(s_cycles), true);
    (void)sh2Table;
#endif
    SHADOW_TIMING_ALSO(ref::Sh3Timing::opCycles = s_cycles);
    pollSkip = getenv("SPELUNK_NO_POLL_SKIP") == nullptr;
    lite = liteForced = getenv("SPELUNK_LITE") != nullptr;
    static const bool liteTables = (Sh3Timing::LiteTables(), true);
    (void)liteTables;
    if (const char *path = getenv("SPELUNK_LITE_STATS")) {
        liteStats = fopen(path, "w");
    }
    if (const char *mul = getenv("SPELUNK_LITE_MUL")) {
        Sh3Timing::liteMul = static_cast<int32_t>(strtol(mul, nullptr, 0));
    }
    Sh3Timing::liteFast = getenv("SPELUNK_LITE_FAST") != nullptr;
    if (const char *scale = getenv("SPELUNK_TIMING_SCALE")) {
        timingScale = static_cast<uint32>(strtod(scale, nullptr) * 65536.0 + 0.5);
    }
#ifndef SPELUNK_SH2
    sitesNever = getenv("SPELUNK_NO_SITES") != nullptr || liteStats || timingScale;
    SetLite(lite);
#endif
    if (const char *fit = getenv("SPELUNK_LITE_FIT")) { // (a0,b0,a1,b1,...: Sh3Timing::liteA, liteB in 256ths; fast's)
        int32_t *a = Sh3Timing::liteFast ? Sh3Timing::liteFastA : Sh3Timing::liteA;
        int32_t *b = Sh3Timing::liteFast ? Sh3Timing::liteFastB : Sh3Timing::liteB;
        for (int k = 0; k < 5 && *fit; k++) {
            char *end;
            a[k] = static_cast<int32_t>(strtol(fit, &end, 0));
            fit = *end == ',' ? end + 1 : end;
            b[k] = static_cast<int32_t>(strtol(fit, &end, 0));
            fit = *end == ',' ? end + 1 : end;
        }
    }
    if (const char *w = getenv("SPELUNK_WATCH")) {
        sscanf(w, "%x-%x", &watchLo, &watchHi);
        watching = watchHi != 0;
    }
    if (const char *list = getenv("SPELUNK_BREAK")) {
        for (const char *p = list; *p;) {
            char *end;
            breakpoints.push_back(static_cast<uint32>(strtoul(p, &end, 16)));
            p = *end ? end + 1 : end;
        }
    }
    Reset();
}

#ifndef SPELUNK_SH2 // (the SH-2 build has its own: sh2_onchip.cpp)
// Power on: privileged, the second register bank, interrupts blocked, running from the start of the boot flash
void SH3::Reset() {
    R.fill(0);
    bank.fill(0);
    sr = 0;
    T = 0;
    SetSR(kSrMD | kSrRB | kSrBL | kSrImask);
    VBR = 0;
    PC = 0xA0000000u;
    EXPEVT = 0;
    sleeping = false;
    irqLines = 0;
    eventAt = ~0ull;
    RecalcInterrupts();
}
#endif // !SPELUNK_SH2

void SH3::Watch(uint32 a, uint32 v, unsigned size) {
    const uint32 p = a & 0x1FFFFFFFu;
    if (journal) {
        Written w{a, static_cast<uint8>(size), !IsRam(a), 0, v};
        if (!w.hardware) {
            const uint8 *at = ram + (a & (kRamSize - size));
            for (unsigned i = 0; i < size; i++) {
                w.old = (w.old << 8) | at[i];
            }
        }
        journal->push_back(w);
    }
    if (p >= watchLo && p < watchHi) {
        fprintf(stderr, "watch %08X = %0*X (%u) pc %08X pr %08X\n", a, size * 2, v, size, PC, PR);
    }
}

void SH3::Report(const char *why) const {
    fprintf(stderr, "%s pc %08X pr %08X sr %08X | r0 %08X r1 %08X r2 %08X r3 %08X r4 %08X r5 %08X r6 %08X r7 %08X | r8 %08X r9 %08X r10 %08X r11 %08X r12 %08X r13 %08X r14 %08X r15 %08X\n",
            why, PC, PR, GetSR(), R[0], R[1], R[2], R[3], R[4], R[5], R[6], R[7], R[8], R[9], R[10], R[11], R[12], R[13], R[14], R[15]);
}

void SH3::SwapBanks() {
    for (int i = 0; i < 8; i++) {
        std::swap(R[i], bank[i]);
    }
}

void SH3::SetSR(uint32 value) {
    value &= kSrMask;
    const bool oldBank = (sr & kSrMD) && (sr & kSrRB);
    const bool newBank = (value & kSrMD) && (value & kSrRB);
    if (oldBank != newBank) {
        SwapBanks();
    }
    T = value & kSrT;
    sr = value & ~kSrT;
    RecalcInterrupts();
}

#ifndef SPELUNK_SH2 // (the SH-2 build has its own: sh2_onchip.cpp)
// ---------------------------------------------------------------------------------------------------------
// Interrupts and exceptions

void SH3::RecalcInterrupts() {
    uint32 code = 0, level = 0;
    auto offer = [&](uint32 c, uint32 l) {
        if (l > level) {
            level = l;
            code = c;
        }
    };
    // (the IRQ pins: IRQ0-3 take their priorities from IPRC, IRQ4-5 from IPRD)
    for (unsigned i = 0; i < 6; i++) {
        if (irqLines & (1u << i)) {
            offer(0x600 + 0x20 * i, i < 4 ? (IPRC >> (4 * i)) & 15 : (IPRD >> (4 * (i - 4))) & 15);
        }
    }
    // (timers: underflow flag and its interrupt enabled)
    for (int i = 0; i < 3; i++) {
        if ((tmu[i].TCR & 0x0120) == 0x0120) {
            offer(0x400 + 0x20 * i, (IPRA >> (12 - 4 * i)) & 15);
        }
    }
    // (DMA channels: transfer ended and its interrupt enabled)
    for (int i = 0; i < 4; i++) {
        if ((CHCR[i] & 0x6) == 0x6) {
            offer(0x800 + 0x20 * i, (IPRE >> 12) & 15);
        }
    }
    pendingCode = code;
    pendingLevel = level;
    interruptReady = level > ((sr & kSrImask) >> 4) && !(sr & kSrBL);
}

void SH3::TakeInterrupt() {
    SPC = PC;
    SSR = GetSR();
    INTEVT2 = pendingCode;
    // (INTEVT holds the source's code for the on-chip sources, and for the IRQ pins a code by priority level)
    INTEVT = pendingCode >= 0x600 ? 0x3E0 - pendingLevel * 0x20 : pendingCode;
    if (pendingCode >= 0x600 && pendingCode < 0x6C0) {
        irqLines &= ~(1u << ((pendingCode - 0x600) >> 5)); // (the pin is held only until it is taken)
    }
    SetSR(GetSR() | kSrMD | kSrRB | kSrBL);
    PC = VBR + 0x600;
    sleeping = false;
    cycles += 5;
    if (timing) {
        memoryTiming.Redirect(PC, cycles);
        if (liteStats) {
            liteShadow.Redirect(PC, cycles);
        }
        PollForget();
#ifdef SPELUNK_SHADOW_TIMING
        refTiming.Redirect(PC, cycles);
        ShadowCheckWhole("interrupt");
#endif
    }
}

void SH3::TakeException(uint32 code, uint32 returnPc) {
    if (code == 0x160) {
        TRA = (Fetch(PC) & 0xFF) << 2;
    }
    SPC = returnPc;
    SSR = GetSR();
    EXPEVT = code;
    SetSR(GetSR() | kSrMD | kSrRB | kSrBL);
    PC = VBR + 0x100;
}
#endif // !SPELUNK_SH2

// ---------------------------------------------------------------------------------------------------------
// Running

void SH3::Step() {
    if (interruptReady) [[unlikely]] {
        TakeInterrupt();
        return;
    }
    const uint32 pc = PC;
    const uint16 op = Fetch(pc);
    branched = false;
    s_ops[op](*this, op);
    cycles += s_cycles[op];
    if (!branched) {
        PC += 2;
    } else if (timing) [[unlikely]] {
        TimeBranch(pc, PC);
    }
}

void SH3::Run(uint64 until) {
    while (cycles < until) {
        if (cycles >= eventAt) [[unlikely]] {
            eventAt = ~0ull;
            bus->Event();
        }
        const uint64 timer = NextTimerEvent();
        if (cycles >= timer) {
            SyncTimers();
            RecalcInterrupts();
        }
        if (interruptReady) {
            TakeInterrupt();
            continue;
        }
        if (sleeping) {
            cycles = std::min(until, std::max(std::min(timer, eventAt), cycles + 1));
            continue;
        }
        const uint64 stop = std::min(std::min(until, timer), eventAt);
        if (mode != Mode::Interpreter) {
            RunBlocks(stop);
            continue;
        }
        blockStop = stop;
        while (cycles < blockStop && !interruptReady && !sleeping) {
            if (RunNativeCall()) [[unlikely]] {
                continue;
            }
            if (!breakpoints.empty()) [[unlikely]] {
                for (uint32 b : breakpoints) {
                    if ((PC & 0x1FFFFFFFu) == (b & 0x1FFFFFFFu)) {
                        Report("break");
                    }
                }
            }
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
        }
    }
    // (an event the run reached is not left for the next one: a state kept now has it done)
    if (cycles >= eventAt) [[unlikely]] {
        eventAt = ~0ull;
        bus->Event();
    }
}

// ---------------------------------------------------------------------------------------------------------
// The poll loop's fast-forward (sh3.h's PollLoop)

namespace {
    // The model's fields of a time: each either the same at the end of every turn, and past (it is not read), or later
    // by the turn's cycles. The rest must stay the same
    constexpr int kPollTimes = 6;
    uint64 &PollTime(Sh3Timing &m, int i) {
        switch (i) {
        case 0: return m.sdramFree;
        case 1: return m.postedDone;
        case 2: return m.otherFree;
        case 3: return m.lastTime;
        case 4: return m.nextDecode;
        default: return m.mmEnd;
        }
    }
    // `to` made the same as `from`, whose cache (most of its bytes) it holds already
    void PollCopy(const Sh3Timing &from, Sh3Timing &to) {
        constexpr size_t kCache = offsetof(Sh3Timing, ways), kAfter = offsetof(Sh3Timing, order) + sizeof from.order;
        static_assert(kAfter - kCache == sizeof from.ways + sizeof from.order);
        std::memcpy(reinterpret_cast<char *>(&to), reinterpret_cast<const char *>(&from), kCache);
        std::memcpy(reinterpret_cast<char *>(&to) + kAfter, reinterpret_cast<const char *>(&from) + kAfter, sizeof from - kAfter);
    }
    bool PollSame(const Sh3Timing &a, const Sh3Timing &b) {
        return a.bcr2 == b.bcr2 && a.wcr1 == b.wcr1 && a.wcr2 == b.wcr2 && a.mcr == b.mcr && a.ccr == b.ccr && a.lastInsn == b.lastInsn &&
               a.from == b.from && a.lastFetchLine == b.lastFetchLine && a.lastLoad == b.lastLoad && a.nextLoad == b.nextLoad &&
               a.inSlot == b.inSlot && a.own == b.own && a.portMask == b.portMask && std::memcmp(a.ways, b.ways, sizeof a.ways) == 0 &&
               std::memcmp(a.order, b.order, sizeof a.order) == 0;
    }
    bool IsTcnt(uint32 a) {
        return a == 0xFFFFFE98u || a == 0xFFFFFEA4u || a == 0xFFFFFEB0u;
    }
    uint64 PollTimerPeriod(uint16 tcr) {
        static const uint64 kDivide[8] = {4, 16, 64, 256, 256, 256, 256, 256};
        return 4 * kDivide[tcr & 7];
    }
} // namespace

// (what the loop may read: a timer's count, worked out for each turn's read; a word of main RAM, which nothing writes
// while the loop turns: the CPU writes nothing in it, an interrupt or the board's event ends it first; or, in the
// blitter's shape, a word of the board's that reads the same until its event (Bus::ReadSteady))
bool SH3::PollReadable(uint32 a) {
    if ((a & 3) != 0) {
        return false;
    }
    if (IsTcnt(a) || IsRam(a)) {
        return true;
    }
    return poll.status && a < 0xE0000000u && (a & 0x1C000000u) != 0x04000000u && bus->ReadSteady(a & 0x1FFFFFFFu, cycles);
}

#ifndef SPELUNK_SH2
// (the events the cache holds, whole, in a function that calls nothing; the others out of line, from their start)
template <bool kWrite>
SPELUNK_TIMING_COLD static void AccessAtSlow(SH3 &c, uint32 a, uint32 bytes, const TimingSite &site) {
    if (c.sitesOff || !c.memoryTiming.SiteOn(site)) {
        SHADOW_TIMING_ALSO(c.siteMissed++);
        c.at = site.insn;
        c.TimeAccess(a, bytes, kWrite);
        return;
    }
    c.cycles += c.memoryTiming.SiteAccess(c.timingPaths, site, a, bytes, kWrite, c.cycles);
    if (site.insn == c.poll.reader) [[unlikely]] {
        c.poll.read = c.cycles;
    }
}
#ifndef SPELUNK_SHADOW_TIMING
// (the light model's, and SPELUNK_NO_SITES': apart, so that neither pays for the other's registers)
template <bool kWrite>
__attribute__((noinline)) static void AccessAtOff(SH3 &c, uint32 a, uint32 bytes, const TimingSite &site) {
    c.at = site.insn;
    c.TimeAccess(a, bytes, kWrite);
}
__attribute__((noinline)) static void BranchAtOff(SH3 &c, uint32 target, const TimingSite &site) {
    c.TimeBranch(site.insn, target);
}
#endif
template <bool kWrite>
__attribute__((noinline)) static void AccessAt(SH3 &c, uint32 a, uint32 bytes, const TimingSite &site) {
#ifdef SPELUNK_SHADOW_TIMING
    if (!c.sitesOff && c.memoryTiming.SiteOn(site)) {
        c.siteEvents++;
        const uint32 want = c.refTiming.Access(c.refPaths, site.insn, a, bytes, kWrite, c.inSlot, c.cycles, [&](uint32 p) -> uint16 { return c.TimingCode(p); });
        uint32 got = 0;
        if (!c.memoryTiming.SiteAccessHeld(c.timingPaths, site, a, bytes, kWrite, c.cycles, got)) {
            got = c.memoryTiming.SiteAccess(c.timingPaths, site, a, bytes, kWrite, c.cycles);
        }
        c.ShadowEvent(kWrite ? 'W' : 'R', site.insn, a, bytes, got, want);
        c.cycles += got;
        if (site.insn == c.poll.reader) {
            c.poll.read = c.cycles;
        }
        return;
    }
#else
    uint32 extra;
    if (c.memoryTiming.SiteAccessHeld(c.timingPaths, site, a, bytes, kWrite, c.cycles, extra)) [[likely]] {
        c.cycles += extra;
        if (site.insn == c.poll.reader) [[unlikely]] {
            c.poll.read = c.cycles;
        }
        return;
    }
#endif
    AccessAtSlow<kWrite>(c, a, bytes, site);
}
void SH3::TimeAccessAt(uint32 a, uint32 bytes, const TimingSite &site) {
#ifndef SPELUNK_SHADOW_TIMING
    if (sitesOff) {
        return AccessAtOff<false>(*this, a, bytes, site);
    }
#endif
    AccessAt<false>(*this, a, bytes, site);
}
void SH3::TimeWriteAt(uint32 a, uint32 bytes, const TimingSite &site) {
#ifndef SPELUNK_SHADOW_TIMING
    if (sitesOff) {
        return AccessAtOff<true>(*this, a, bytes, site);
    }
#endif
    AccessAt<true>(*this, a, bytes, site);
}
SPELUNK_TIMING_COLD void SH3::TimeBranchAtSlow(uint32 target, const TimingSite &site) {
    // (a branch whose slot made the last access asks nothing: here, the model is not on its path)
    if (sitesOff || site.kind == TimingSite::kSlotDone || !memoryTiming.SiteOn(site)) {
        SHADOW_TIMING_ALSO(siteMissed++);
        TimeBranch(site.insn, target);
        return;
    }
    cycles += memoryTiming.SiteTaken(site, target, cycles);
    if (site.insn == target + 4) [[unlikely]] {
        PollTurn(target);
    }
}
void SH3::TimeBranchAt(uint32 target, const TimingSite &site) {
#ifdef SPELUNK_SHADOW_TIMING
    if (!sitesOff && (site.kind == TimingSite::kSlotDone ? memoryTiming.from == site.from : memoryTiming.SiteOn(site))) {
        siteEvents++;
        const uint32 want = refTiming.Taken(refPaths, site.insn, target, cycles, [this](uint32 p) -> uint16 { return TimingCode(p); });
        uint32 got = 0;
        if (!memoryTiming.SiteTakenHeld(site, target, cycles, got)) {
            got = memoryTiming.SiteTaken(site, target, cycles);
        }
        ShadowEvent('B', site.insn, target, 0, got, want);
        cycles += got;
        if (site.insn == target + 4) {
            PollTurn(target);
        }
        return;
    }
#else
    if (sitesOff) {
        return BranchAtOff(*this, target, site);
    }
    uint32 extra;
    if (memoryTiming.SiteTakenHeld(site, target, cycles, extra)) [[likely]] {
        cycles += extra;
        if (site.insn == target + 4) [[unlikely]] {
            PollTurn(target);
        }
        return;
    }
#endif
    TimeBranchAtSlow(target, site);
}
#endif

void SH3::PollTurn(uint32 target) {
    if (mode != Mode::Native || !pollSkip || pollInside || !timing) {
        return;
    }
    const uint64 now = cycles;
    if (poll.head != target) {
        // (a branch back two instructions: is this the loop?)
        PollForget();
        const uint16 op0 = TimingCode(target), op1 = TimingCode(target + 2), op2 = TimingCode(target + 4), op3 = TimingCode(target + 6);
        if (op2 != 0x8DFC) {
            return;
        }
        if ((op0 & 0xF00F) == 0x3008 && (op1 & 0xF00F) == 0x3006 && (op3 & 0xF00F) == 0x6002) {
            // (the frame's wait: sub Rm0,Rn0; cmp/hi Rm1,Rn1; bt/s; mov.l @Rm3,Rn3, which reads in the delay slot)
            poll.status = false;
            poll.n0 = (op0 >> 8) & 15;
            poll.m0 = (op0 >> 4) & 15;
            poll.n1 = (op1 >> 8) & 15;
            poll.m1 = (op1 >> 4) & 15;
            poll.n3 = (op3 >> 8) & 15;
            poll.m3 = (op3 >> 4) & 15;
            if (poll.m3 == poll.n0 || poll.m3 == poll.n3 || poll.n3 != poll.n0 || !PollReadable(R[poll.m3])) {
                return;
            }
            poll.reader = target + 6;
        } else if ((op0 & 0xFF0F) == 0x6002 && (op1 & 0xFF00) == 0xC800 && op3 == 0x0009) {
            // (the blitter's wait: mov.l @Rm3,R0; tst #mask,R0; bt/s; nop: it reads first)
            poll.status = true;
            poll.n3 = 0;
            poll.m3 = (op0 >> 4) & 15;
            poll.mask = op1 & 0xFF;
            if (poll.m3 == 0 || !PollReadable(R[poll.m3])) {
                return;
            }
            poll.reader = target;
        } else {
            return;
        }
        poll.head = target;
        poll.end = now;
        poll.before = memoryTiming;
        poll.turns = 0;
        return;
    }
    // (a turn: it began where the last ended, and its read was made within it)
    if (poll.read <= poll.end || poll.read > now || !PollReadable(R[poll.m3])) {
        poll.end = now;
        poll.before = memoryTiming;
        poll.turns = 0;
        return;
    }
    const uint64 cost = now - poll.end, readAt = poll.read - poll.end;
    uint32 moved = 0;
    const bool alike = PollSame(memoryTiming, poll.before);
    bool steady = alike && (memoryTiming.portBase == poll.before.portBase + cost ||
                                                          (memoryTiming.portBase == poll.before.portBase && memoryTiming.portBase + 64 <= poll.end));
    for (int i = 0; i < kPollTimes && steady; i++) {
        const uint64 was = PollTime(poll.before, i), is = PollTime(memoryTiming, i);
        if (is == was + cost) {
            moved |= 1u << i;
        } else if (!(is == was && is <= poll.end)) {
            steady = false;
        }
    }
    if (memoryTiming.portBase != poll.before.portBase) {
        moved |= 1u << kPollTimes;
    }
    const bool same = steady && poll.turns > 0 && cost == poll.cost && readAt == poll.readAt && moved == poll.moved;
    poll.turns = steady ? poll.turns + 1 : 0;
    poll.cost = cost;
    poll.readAt = readAt;
    poll.moved = moved;
    poll.end = now;
    if (alike) {
        PollCopy(memoryTiming, poll.before);
    } else {
        poll.before = memoryTiming;
    }
    if (!same) {
        return;
    }

    // Two turns alike: the turns after them worked out, each as the last, while the loop goes on and the block would
    // run another (the translated block's own test: under its stop, no interrupt ready)
#ifdef SPELUNK_SHADOW_TIMING
    const std::array<uint32, 16> keepR = R;
    const uint32 keepT = T, keepPC = PC;
    const uint64 keepCycles = cycles;
    Timer keepTmu[3];
    std::memcpy(keepTmu, tmu, sizeof tmu);
    const Sh3Timing keepModel = memoryTiming;
#endif
    uint64 lastRead = 0;
    // (the turns one at a time, each as the last: for a timer's count, which reads otherwise each turn; and where the
    // turns are all alike, the way the closed form below must agree with)
    auto turnByTurn = [&]() -> uint64 {
        uint64 turns = 0;
        while (cycles < blockStop && !interruptReady) {
            uint32 r0 = 0;
            if (!poll.status) {
                r0 = R[poll.n0] - R[poll.m0];
                const uint32 rn = poll.n1 == poll.n0 ? r0 : R[poll.n1], rm = poll.m1 == poll.n0 ? r0 : R[poll.m1];
                if (!(rn > rm)) {
                    break; // (the loop ends this turn: the block runs it)
                }
            }
            // (the word as it reads then: main RAM's; TCNT with the timers brought up to that cycle on a copy, as ReadSlow
            // would; or the board's word, the same as the last turn read while it is steady)
            const uint64 readCycle = cycles + poll.readAt;
            const uint32 address = R[poll.m3];
            uint32 value;
            if (IsRam(address)) {
                std::memcpy(&value, ram + (address & (kRamSize - 4)), 4);
                value = __builtin_bswap32(value);
            } else if (IsTcnt(address)) {
                Timer was[3];
                std::memcpy(was, tmu, sizeof tmu);
                const uint64 nowWas = cycles;
                cycles = readCycle;
                value = ReadSlow(address & ~3u, 4);
                std::memcpy(tmu, was, sizeof tmu);
                cycles = nowWas;
            } else if (bus->ReadSteady(address & 0x1FFFFFFFu, readCycle)) {
                value = R[poll.n3];
            } else {
                break; // (it may read otherwise now: the block runs the turn)
            }
            if (poll.status) {
                if ((value & poll.mask) != 0) {
                    break; // (the loop ends this turn: the block runs it)
                }
                R[0] = value;
            } else {
                R[poll.n0] = r0;
                R[poll.n3] = value;
            }
            T = 1;
            cycles += poll.cost;
            for (int i = 0; i < kPollTimes; i++) {
                if (poll.moved & (1u << i)) {
                    PollTime(memoryTiming, i) += poll.cost;
                }
            }
            if (poll.moved & (1u << kPollTimes)) {
                memoryTiming.portBase += poll.cost;
            }
            lastRead = readCycle;
            turns++;
        }
        return turns;
    };
    // (all the turns at once, where every one is alike: a word of main RAM, which reads the same every turn, the
    // blitter's status while it reads as the last read did (Bus::ReadSteady: true up to a cycle, and at every earlier
    // one), or a timer's count, which falls each turn: the turns whose test still passes are found from where the
    // count meets the test's threshold, before the underflow. The registers as the last turn left them, which the
    // turns seen already did; the cycles and the moving times by the turns' cycles. 0: not all alike, the turn by
    // turn way instead)
    auto allAtOnce = [&]() -> uint64 {
        if (cycles >= blockStop || interruptReady) {
            return 0;
        }
        const uint32 address = R[poll.m3];
        uint64 n = (blockStop - cycles + poll.cost - 1) / poll.cost; // (turns begun under the stop)
        uint32 value;
        if (IsRam(address)) {
            std::memcpy(&value, ram + (address & (kRamSize - 4)), 4);
            value = __builtin_bswap32(value);
            if (R[poll.n3] != value) {
                return 0; // (the last turn read otherwise: not yet alike)
            }
        } else if (poll.status && !IsTcnt(address)) {
            value = R[poll.n3];
            const uint32 board = address & 0x1FFFFFFFu;
            auto steady = [&](uint64 k) { return bus->ReadSteady(board, cycles + (k - 1) * poll.cost + poll.readAt); };
            if (!steady(1)) {
                return 0;
            }
            if (!steady(n)) {
                // (the last of the n turns whose read is steady: between lo, steady, and hi, not)
                uint64 lo = 1, hi = n;
                while (hi - lo > 1) {
                    const uint64 mid = lo + (hi - lo) / 2;
                    (steady(mid) ? lo : hi) = mid;
                }
                n = lo;
            }
        } else if (!poll.status && IsTcnt(address)) {
            // (a timer's count changes each turn: its value falls at every period until the underflow, so the turns
            // whose test still passes are found from where the value meets the test's threshold, and the turns after
            // them run one by one. One whose read crosses the underflow is left to those turns as well)
            const uint64 start = cycles;
            const uint32 reg = address & ~3u;
            const int which = static_cast<int>((reg - 0xFFFFFE98u) / 12u);
            const Timer &t = tmu[which];
            const bool running = (TSTR & (1u << which)) != 0;
            const uint64 period = PollTimerPeriod(t.TCR);
            auto continues = [&](uint32 v) {
                const uint32 r0 = v - (poll.m0 == poll.n0 ? v : R[poll.m0]);
                const uint32 rn = poll.n1 == poll.n0 ? r0 : R[poll.n1];
                const uint32 rm = poll.m1 == poll.n0 ? r0 : R[poll.m1];
                return rn > rm;
            };
            if (!continues(R[poll.n0])) {
                return 0; // (the loop's test fails at its first turn: the block runs it)
            }
            auto tcntAt = [&](uint64 readCycle) -> uint32 {
                Timer was[3];
                std::memcpy(was, tmu, sizeof tmu);
                const uint64 nowWas = cycles;
                cycles = readCycle;
                const uint32 got = ReadSlow(reg, 4);
                std::memcpy(tmu, was, sizeof tmu);
                cycles = nowWas;
                return got;
            };
            const bool depends =
                poll.m0 != poll.n0 && ((poll.n1 == poll.n0 && poll.m1 != poll.n0) || (poll.n1 != poll.n0 && poll.m1 == poll.n0));
            uint64 skip = n;
            if (depends && !running) {
                // (a stopped timer reads the same every turn, so its count decides every test after the first)
                skip = continues(t.TCNT) ? n : 1;
            } else if (depends) {
                // (the read of a turn whose test is checked: before the timer's underflow, or the turns after that
                // one decide the rest and are run one by one)
                uint64 tested = n;
                const uint64 overflow = t.base + (static_cast<uint64>(t.TCNT) + 1) * period;
                if (start < t.base || start + poll.readAt >= overflow) {
                    tested = 1;
                } else {
                    const uint64 before = 2 + (overflow - 1 - start - poll.readAt) / poll.cost;
                    tested = std::min(tested, before);
                }
                if (tested == 1) {
                    if (n > 1) {
                        return 0; // (the first read is past the underflow: let the turns be run one by one)
                    }
                    skip = 1;
                } else {
                    auto vAt = [&](uint64 k) -> uint32 {
                        const uint64 readCycle = start + (k - 1) * poll.cost + poll.readAt;
                        return t.TCNT - static_cast<uint32>((readCycle - t.base) / period);
                    };
                    auto firstAtMost = [&](uint32 bound) -> uint64 {
                        // (first k in [1, tested - 1] with vAt(k) <= bound: vAt falls from one k to the next)
                        if (vAt(1) <= bound) {
                            return 1;
                        }
                        if (vAt(tested - 1) > bound) {
                            return 0;
                        }
                        uint64 lo = 1, hi = tested - 1;
                        while (hi - lo > 1) {
                            const uint64 mid = lo + (hi - lo) / 2;
                            (vAt(mid) <= bound ? hi : lo) = mid;
                        }
                        return hi;
                    };
                    auto hit = [&](uint64 begin, uint64 length) -> uint64 {
                        // (first k under `tested` whose value is in [begin, begin + length) modulo 2^32)
                        if (!length) {
                            return 0;
                        }
                        if (length >= 0x100000000ull) {
                            return 1;
                        }
                        const uint64 last = begin + length - 1;
                        uint64 found = 0;
                        auto one = [&](uint32 lo, uint32 hi) {
                            const uint64 k = firstAtMost(hi);
                            if (k && vAt(k) >= lo) {
                                found = found ? std::min(found, k) : k;
                            }
                        };
                        if (last <= 0xFFFFFFFFull) {
                            one(static_cast<uint32>(begin), static_cast<uint32>(last));
                        } else {
                            one(static_cast<uint32>(begin), 0xFFFFFFFFu);
                            one(0, static_cast<uint32>(last - 0x100000000ull));
                        }
                        return found;
                    };
                    uint64 bad = 0; // (earliest turn under `tested` whose test fails; 0: none)
                    if (poll.n1 == poll.n0) {
                        // (r0 = v - R[m0], compared with R[m1]: false where (v - R[m0]) modulo 2^32 <= R[m1])
                        bad = hit(R[poll.m0], static_cast<uint64>(R[poll.m1]) + 1);
                    } else {
                        // (R[n1] > r0: false where (v - R[m0]) modulo 2^32 >= R[n1])
                        const uint32 threshold = R[poll.n1];
                        bad = hit(static_cast<uint32>(R[poll.m0] + threshold), 0x100000000ull - threshold);
                    }
                    if (bad) {
                        skip = bad;
                    } else if (tested < n) {
                        return 0; // (the loop goes on past the underflow: run its turns one by one)
                    }
                }
            }
            lastRead = start + (skip - 1) * poll.cost + poll.readAt;
            const uint32 loaded = tcntAt(lastRead);
            R[poll.n0] = loaded;
            R[poll.n3] = loaded;
            T = 1;
            cycles = start + skip * poll.cost;
            for (int i = 0; i < kPollTimes; i++) {
                if (poll.moved & (1u << i)) {
                    PollTime(memoryTiming, i) += skip * poll.cost;
                }
            }
            if (poll.moved & (1u << kPollTimes)) {
                memoryTiming.portBase += skip * poll.cost;
            }
            return skip;
        } else {
            return 0;
        }
        uint32 r0 = 0;
        if (poll.status) {
            if ((value & poll.mask) != 0) {
                return 0;
            }
            R[0] = value;
        } else {
            r0 = R[poll.n0] - R[poll.m0];
            const uint32 rn = poll.n1 == poll.n0 ? r0 : R[poll.n1], rm = poll.m1 == poll.n0 ? r0 : R[poll.m1];
            if (!(rn > rm)) {
                return 0;
            }
            R[poll.n0] = r0;
            R[poll.n3] = value;
        }
        T = 1;
        lastRead = cycles + (n - 1) * poll.cost + poll.readAt;
        cycles += n * poll.cost;
        for (int i = 0; i < kPollTimes; i++) {
            if (poll.moved & (1u << i)) {
                PollTime(memoryTiming, i) += n * poll.cost;
            }
        }
        if (poll.moved & (1u << kPollTimes)) {
            memoryTiming.portBase += n * poll.cost;
        }
        return n;
    };
    uint64 turns = allAtOnce();
#ifdef SPELUNK_SHADOW_TIMING
    if (turns) {
        // (the shadow build: the same turns turn by turn as well, from where they began; the closed form must give
        // the same turns, cycles, registers, T, timers and model. The run goes on from the turn by turn way's)
        const std::array<uint32, 16> onceR = R;
        const uint32 onceT = T;
        const uint64 onceCycles = cycles, onceTurns = turns, onceRead = lastRead;
        const Sh3Timing onceModel = memoryTiming;
        Timer onceTmu[3];
        std::memcpy(onceTmu, tmu, sizeof tmu);
        R = keepR;
        T = keepT;
        cycles = keepCycles;
        std::memcpy(tmu, keepTmu, sizeof tmu);
        memoryTiming = keepModel;
        turns = turnByTurn();
        if (turns != onceTurns || R != onceR || T != onceT || cycles != onceCycles || lastRead != onceRead ||
            std::memcmp(tmu, onceTmu, sizeof tmu) != 0 || std::memcmp(&memoryTiming, &onceModel, sizeof onceModel) != 0) {
            fprintf(stderr, "shadow: MISMATCH at a poll loop's skip at %08X, cycle %llu: all at once %llu turns to cycle %llu, "
                            "turn by turn %llu to cycle %llu\n",
                    poll.head, static_cast<unsigned long long>(keepCycles), static_cast<unsigned long long>(onceTurns),
                    static_cast<unsigned long long>(onceCycles), static_cast<unsigned long long>(turns),
                    static_cast<unsigned long long>(cycles));
            fflush(stderr);
            std::_Exit(3);
        }
        shadowAtOnce++;
    }
#endif
    if (!turns) {
        turns = turnByTurn();
    }
    if (!turns) {
        return;
    }
    // (the timers as the last turn's read left them)
    if (IsTcnt(R[poll.m3])) {
        const uint64 endCycles = cycles;
        cycles = lastRead;
        SyncTimers();
        cycles = endCycles;
    }
    at = poll.reader;
    inSlot = false;
    pollSkips++;
    pollTurnsSkipped += turns;
    if (poll.status) {
        pollStatusTurns += turns;
    }
    poll.end = cycles;
    poll.before = memoryTiming;
#ifdef SPELUNK_SHADOW_TIMING
    // The same turns the slow way, from where they began (the interpreter, turn by turn, both models at every event),
    // and the two compared: the skip's state must be the turns' to the last field. The run goes on from the slow way's
    const std::array<uint32, 16> fastR = R;
    const uint32 fastT = T;
    const uint64 fastCycles = cycles;
    Timer fastTmu[3];
    std::memcpy(fastTmu, tmu, sizeof tmu);
    const Sh3Timing fastModel = memoryTiming;
    R = keepR;
    T = keepT;
    cycles = keepCycles;
    std::memcpy(tmu, keepTmu, sizeof tmu);
    memoryTiming = keepModel;
    pollInside = true;
    for (uint64 i = 0; i < turns; i++) {
        PC = poll.head;
        InterpretBlock();
    }
    pollInside = false;
    std::string diff;
    char line[200];
    for (int r = 0; r < 16; r++) {
        if (R[r] != fastR[r]) {
            snprintf(line, sizeof line, "  R%d: skipped %08X, run %08X\n", r, fastR[r], R[r]);
            diff += line;
        }
    }
    if (T != fastT || cycles != fastCycles || PC != poll.head) {
        snprintf(line, sizeof line, "  T %u / %u, cycles %llu / %llu, pc %08X\n", fastT, T, static_cast<unsigned long long>(fastCycles),
                 static_cast<unsigned long long>(cycles), PC);
        diff += line;
    }
    if (std::memcmp(tmu, fastTmu, sizeof tmu) != 0) {
        diff += "  the timers differ\n";
    }
    if (!PollSame(memoryTiming, fastModel) || memoryTiming.portBase != fastModel.portBase) {
        diff += "  the model's fields differ\n";
    }
    for (int i = 0; i < kPollTimes; i++) {
        if (PollTime(memoryTiming, i) != PollTime(const_cast<Sh3Timing &>(fastModel), i)) {
            snprintf(line, sizeof line, "  the model's time %d: skipped %llu, run %llu\n", i,
                     static_cast<unsigned long long>(PollTime(const_cast<Sh3Timing &>(fastModel), i)),
                     static_cast<unsigned long long>(PollTime(memoryTiming, i)));
            diff += line;
        }
    }
    shadowSkips++;
    shadowSkipTurns += turns;
    if (!diff.empty()) {
        fprintf(stderr, "shadow: MISMATCH at a poll loop's skip of %llu turns at %08X, cycle %llu:\n%s", static_cast<unsigned long long>(turns),
                poll.head, static_cast<unsigned long long>(keepCycles), diff.c_str());
        fflush(stderr);
        std::_Exit(3);
    }
    PC = keepPC;
    poll.end = cycles;
    poll.before = memoryTiming;
#endif
}

#ifndef SPELUNK_SH2 // (the SH-2 build has its own: sh2_onchip.cpp)
// ---------------------------------------------------------------------------------------------------------
// Timers: TCNT counts down at the peripheral clock (a quarter of the CPU's) divided by 4, 16, 64 or 256

namespace {
    uint64 TimerPeriod(uint16 tcr) {
        static const uint64 kDivide[8] = {4, 16, 64, 256, 256, 256, 256, 256};
        return 4 * kDivide[tcr & 7];
    }
} // namespace

void SH3::SyncTimers() {
    for (int i = 0; i < 3; i++) {
        Timer &t = tmu[i];
        if (!(TSTR & (1 << i))) {
            t.base = cycles;
            continue;
        }
        const uint64 period = TimerPeriod(t.TCR);
        uint64 counts = (cycles - t.base) / period;
        t.base += counts * period;
        if (counts <= t.TCNT) {
            t.TCNT -= static_cast<uint32>(counts);
            continue;
        }
        counts -= static_cast<uint64>(t.TCNT) + 1;
        t.TCR |= 0x0100; // UNF
        const uint64 reload = static_cast<uint64>(t.TCOR) + 1;
        t.TCNT = t.TCOR - static_cast<uint32>(counts % reload);
    }
}

uint64 SH3::NextTimerEvent() const {
    uint64 next = UINT64_MAX;
    for (int i = 0; i < 3; i++) {
        const Timer &t = tmu[i];
        if ((TSTR & (1 << i)) && (t.TCR & 0x0020) && !(t.TCR & 0x0100)) {
            const uint64 at = t.base + (static_cast<uint64>(t.TCNT) + 1) * TimerPeriod(t.TCR);
            next = std::min(next, at);
        }
    }
    return next;
}

// ---------------------------------------------------------------------------------------------------------
// Memory outside main RAM

uint32 SH3::ReadSlow(uint32 a, unsigned size) {
    if (a >= 0xE0000000u) {
        if (a >= 0xFFFFFD00u) {
            return ReadRegister(a, size);
        }
        return 0; // (the cache's address and data arrays)
    }
    a &= 0x1FFFFFFFu;
    if ((a & 0x1C000000u) == 0x04000000u) {
        return ReadRegister(a | 0xA0000000u, size);
    }
    return bus->Read(a, size);
}

void SH3::WriteSlow(uint32 a, uint32 v, unsigned size) {
    if (a >= 0xE0000000u) {
        if (a >= 0xFFFFFD00u) {
            WriteRegister(a, v, size);
        } else if ((a & 0xFF000000u) == 0xF0000000u) {
            // (the cache's address array: a dirty line is written back)
            const uint32 cost = memoryTiming.ArrayWrite(a & 0x00FFFFFFu, v, cycles);
            if (liteStats) {
                liteShadow.ArrayWrite(a & 0x00FFFFFFu, v, cycles);
            }
#ifdef SPELUNK_SHADOW_TIMING
            ShadowEvent('A', at, a, 4, cost, refTiming.ArrayWrite(a & 0x00FFFFFFu, v, cycles));
            ShadowCheckWhole("cache array write");
#endif
            if (timing) {
                cycles += cost;
            }
        }
        return;
    }
    a &= 0x1FFFFFFFu;
    if ((a & 0x1C000000u) == 0x04000000u) {
        WriteRegister(a | 0xA0000000u, v, size);
        return;
    }
    bus->Write(a, v, size);
}

// ---------------------------------------------------------------------------------------------------------
// On-chip registers (SH7709S: 0xFFFFFExx up, and 0xA4000000 up)

uint32 SH3::ReadMisc(uint32 a) {
    for (const MiscReg &reg : misc) {
        if (reg.address == a) {
            return reg.value;
        }
    }
    return 0;
}

void SH3::WriteMisc(uint32 a, uint32 v) {
    for (MiscReg &reg : misc) {
        if (reg.address == a) {
            reg.value = v;
            return;
        }
    }
    misc.push_back({a, v});
}

uint32 SH3::ReadRegister(uint32 a, unsigned size) {
    (void)size;
    // (the ports' data registers: PADR at 0xA4000120, two apart, to PLDR at 0xA4000134)
    if (a >= 0xA4000120u && a <= 0xA4000135u) {
        return bus->PortRead((a - 0xA4000120u) >> 1);
    }
    switch (a) {
    case 0xFFFFFFD0: return TRA;
    case 0xFFFFFFD4: return EXPEVT;
    case 0xFFFFFFD8: return INTEVT;
    case 0xFFFFFFE0: return MMUCR;
    case 0xFFFFFFEC: return CCR;
    case 0xFFFFFFF0: return PTEH;
    case 0xFFFFFFF4: return PTEL;
    case 0xFFFFFFF8: return TTB;
    case 0xFFFFFFFC: return TEA;
    case 0xFFFFFEE0: return ICR0;
    case 0xFFFFFEE2: return IPRA;
    case 0xFFFFFEE4: return IPRB;
    case 0xFFFFFE90: return TOCR;
    case 0xFFFFFE92: return TSTR;
    case 0xFFFFFE94: case 0xFFFFFEA0: case 0xFFFFFEAC: return tmu[(a - 0xFFFFFE94) / 12].TCOR;
    case 0xFFFFFE98: case 0xFFFFFEA4: case 0xFFFFFEB0:
        SyncTimers();
        return tmu[(a - 0xFFFFFE98) / 12].TCNT;
    case 0xFFFFFE9C: case 0xFFFFFEA8: case 0xFFFFFEB4:
        SyncTimers();
        return tmu[(a - 0xFFFFFE9C) / 12].TCR;
    case 0xA4000020: case 0xA4000030: case 0xA4000040: case 0xA4000050: return SAR[((a >> 4) & 7) - 2];
    case 0xA4000024: case 0xA4000034: case 0xA4000044: case 0xA4000054: return DAR[((a >> 4) & 7) - 2];
    case 0xA4000028: case 0xA4000038: case 0xA4000048: case 0xA4000058: return DMATCR[((a >> 4) & 7) - 2];
    case 0xA400002C: case 0xA400003C: case 0xA400004C: case 0xA400005C: return CHCR[((a >> 4) & 7) - 2];
    case 0xA4000060: return DMAOR;
    case 0xA4000000: return INTEVT2;
    case 0xA4000004: return irqLines & 0x3F; // IRR0: the IRQ pins waiting
    case 0xA4000010: return ICR1;
    case 0xA4000012: return ICR2;
    case 0xA4000016: return IPRC;
    case 0xA4000018: return IPRD;
    case 0xA400001A: return IPRE;
    default: break;
    }
    if (getenv("SPELUNK_TRACE_ONCHIP")) {
        fprintf(stderr, "sh3: on-chip read %08X (pc %08X)\n", a, PC);
    }
    return ReadMisc(a);
}

void SH3::WriteRegister(uint32 a, uint32 v, unsigned size) {
    (void)size;
    if (a >= 0xA4000120u && a <= 0xA4000135u) {
        const unsigned port = (a - 0xA4000120u) >> 1;
        portOut[port] = static_cast<uint8>(v);
        bus->PortWrite(port, static_cast<uint8>(v));
        return;
    }
    switch (a) {
    case 0xFFFFFFD0: TRA = v; return;
    case 0xFFFFFFD4: EXPEVT = v; return;
    case 0xFFFFFFD8: INTEVT = v; return;
    case 0xFFFFFFE0: MMUCR = v; return;
    case 0xFFFFFFEC:
        // (the CF bit throws the cache away; it is not kept)
        if (v & 8) {
            if (timing) {
                cycles += Sh3Timing::kFlushCost;
            }
            memoryTiming.Flush();
            liteShadow.Flush();
#ifdef SPELUNK_SHADOW_TIMING
            refTiming.Flush();
#endif
        }
        CCR = v & ~8u;
        memoryTiming.ccr = CCR;
#ifdef SPELUNK_SHADOW_TIMING
        refTiming.ccr = CCR;
        ShadowCheckWhole("CCR");
#endif
        return;
    // The bus state controller: what the bus timing goes by
    case 0xFFFFFF62: memoryTiming.bcr2 = static_cast<uint16>(v); SHADOW_TIMING_ALSO(refTiming.bcr2 = static_cast<uint16>(v)); return;
    case 0xFFFFFF64: memoryTiming.wcr1 = static_cast<uint16>(v); SHADOW_TIMING_ALSO(refTiming.wcr1 = static_cast<uint16>(v)); return;
    case 0xFFFFFF66: memoryTiming.wcr2 = static_cast<uint16>(v); SHADOW_TIMING_ALSO(refTiming.wcr2 = static_cast<uint16>(v)); return;
    case 0xFFFFFF68: memoryTiming.mcr = static_cast<uint16>(v); SHADOW_TIMING_ALSO(refTiming.mcr = static_cast<uint16>(v)); return;
    case 0xFFFFFFF0: PTEH = v; return;
    case 0xFFFFFFF4: PTEL = v; return;
    case 0xFFFFFFF8: TTB = v; return;
    case 0xFFFFFFFC: TEA = v; return;
    case 0xFFFFFEE0: ICR0 = static_cast<uint16>(v); return;
    case 0xFFFFFEE2: IPRA = static_cast<uint16>(v); RecalcInterrupts(); return;
    case 0xFFFFFEE4: IPRB = static_cast<uint16>(v); RecalcInterrupts(); return;
    case 0xFFFFFE90: TOCR = static_cast<uint8>(v); return;
    case 0xFFFFFE92:
        SyncTimers();
        TSTR = static_cast<uint8>(v);
        for (auto &t : tmu) {
            t.base = cycles;
        }
        return;
    case 0xFFFFFE94: case 0xFFFFFEA0: case 0xFFFFFEAC: tmu[(a - 0xFFFFFE94) / 12].TCOR = v; return;
    case 0xFFFFFE98: case 0xFFFFFEA4: case 0xFFFFFEB0:
        SyncTimers();
        tmu[(a - 0xFFFFFE98) / 12].TCNT = v;
        return;
    case 0xFFFFFE9C: case 0xFFFFFEA8: case 0xFFFFFEB4: {
        SyncTimers();
        Timer &t = tmu[(a - 0xFFFFFE9C) / 12];
        // (UNF is cleared by writing 0 to it, and cannot be set by a write)
        t.TCR = static_cast<uint16>((v & 0x02FF & ~0x0100u) | (t.TCR & v & 0x0100));
        RecalcInterrupts();
        return;
    }
    case 0xA4000020: case 0xA4000030: case 0xA4000040: case 0xA4000050: SAR[((a >> 4) & 7) - 2] = v; return;
    case 0xA4000024: case 0xA4000034: case 0xA4000044: case 0xA4000054: DAR[((a >> 4) & 7) - 2] = v; return;
    case 0xA4000028: case 0xA4000038: case 0xA4000048: case 0xA4000058: DMATCR[((a >> 4) & 7) - 2] = v & 0x00FFFFFF; return;
    case 0xA400002C: case 0xA400003C: case 0xA400004C: case 0xA400005C: {
        const unsigned channel = ((a >> 4) & 7) - 2;
        // (the transfer-ended flag is cleared by writing 0 to it, and cannot be set by a write)
        CHCR[channel] = (v & ~2u) | (CHCR[channel] & v & 2);
        RunDma(channel);
        RecalcInterrupts();
        return;
    }
    case 0xA4000060:
        DMAOR = v;
        for (unsigned channel = 0; channel < 4; channel++) {
            RunDma(channel);
        }
        RecalcInterrupts();
        return;
    case 0xA4000000: INTEVT2 = v; return;
    case 0xA4000004: // IRR0: a waiting IRQ is cleared by writing 0 to its bit
        irqLines &= v | ~0x3Fu;
        RecalcInterrupts();
        return;
    case 0xA4000010: ICR1 = static_cast<uint16>(v); return;
    case 0xA4000012: ICR2 = static_cast<uint16>(v); return;
    case 0xA4000016: IPRC = static_cast<uint16>(v); RecalcInterrupts(); return;
    case 0xA4000018: IPRD = static_cast<uint16>(v); RecalcInterrupts(); return;
    case 0xA400001A: IPRE = static_cast<uint16>(v); RecalcInterrupts(); return;
    default: break;
    }
    if (getenv("SPELUNK_TRACE_ONCHIP")) {
        fprintf(stderr, "sh3: on-chip write %08X = %X (pc %08X)\n", a, v, PC);
    }
    WriteMisc(a, v);
}

// A DMA channel that is enabled and asked to go by itself (auto request) runs its whole transfer at once: the games
// wait for its end flag. The time it takes is the bus's: a byte from the NAND flash is five bus cycles, ten of the
// CPU's (MAME's cv1k.cpp notes the figure; the games' loading stalls depend on it). With the board's slowdown on, each
// transfer is the read and the write the controller makes on the bus instead (bus_timing.h).
void SH3::RunDma(unsigned channel) {
    uint32 &chcr = CHCR[channel];
    if (!(DMAOR & 1) || (chcr & 3) != 1 || ((chcr >> 8) & 15) != 4) {
        return;
    }
    const unsigned size = 1u << ((chcr >> 3) & 3); // (1, 2 or 4 bytes a transfer)
    const int sourceStep = ((chcr >> 12) & 3) == 1 ? size : ((chcr >> 12) & 3) == 2 ? -static_cast<int>(size) : 0;
    const int destStep = ((chcr >> 14) & 3) == 1 ? size : ((chcr >> 14) & 3) == 2 ? -static_cast<int>(size) : 0;
    uint32 count = DMATCR[channel] ? DMATCR[channel] : 0x01000000u;
    const bool timed = timing;
    timing = false; // (the transfers are not the CPU's own accesses)
    if (!timed) {
        timingPaths.Forget(); // (what they write may be code: with the model on, each write is noted below)
        SHADOW_TIMING_ALSO(refPaths.Forget());
        cycles += static_cast<uint64>(count) * 10;
    }
    for (; count; count--) {
        if (timed) {
            cycles += memoryTiming.DmaTransfer(SAR[channel], DAR[channel], size);
#ifdef SPELUNK_SHADOW_TIMING
            if (memoryTiming.DmaTransfer(SAR[channel], DAR[channel], size) != refTiming.DmaTransfer(SAR[channel], DAR[channel], size)) {
                ShadowFail("DMA transfer");
            }
#endif
        }
        switch (size) {
        case 1: Write8(DAR[channel], Read8(SAR[channel])); break;
        case 2: Write16(DAR[channel], Read16(SAR[channel])); break;
        default: Write32(DAR[channel], Read32(SAR[channel])); break;
        }
        if (timed) {
            timingPaths.Written(DAR[channel], size); // (a path kept over it is found again)
            SHADOW_TIMING_ALSO(refPaths.Written(DAR[channel], size));
        }
        SAR[channel] += sourceStep;
        DAR[channel] += destStep;
    }
    timing = timed;
    DMATCR[channel] = 0;
    chcr |= 2; // TE
}
#endif // !SPELUNK_SH2

void SH3::Serialize(Archive &ar) {
    ar.Mark(0x53483320);
    ar.Pod(R);
    ar.Pod(bank);
    ar.Pod(PC);
    ar.Pod(PR);
    ar.Pod(GBR);
    ar.Pod(VBR);
    ar.Pod(SSR);
    ar.Pod(SPC);
    ar.Pod(MACH);
    ar.Pod(MACL);
    ar.Pod(sr);
    ar.Pod(T);
    ar.Pod(cycles);
    ar.Pod(sleeping);
    ar.Pod(irqLines);
    ar.Pod(ICR0);
    ar.Pod(ICR1);
    ar.Pod(ICR2);
    ar.Pod(IPRA);
    ar.Pod(IPRB);
    ar.Pod(IPRC);
    ar.Pod(IPRD);
    ar.Pod(IPRE);
    ar.Pod(INTEVT);
    ar.Pod(INTEVT2);
    ar.Pod(EXPEVT);
    ar.Pod(TRA);
    ar.Pod(tmu);
    ar.Pod(TOCR);
    ar.Pod(TSTR);
    ar.Pod(CCR);
    ar.Pod(memoryTiming);
    if (!ar.Saving()) {
        if (!keepPaths) {
            timingPaths.Forget(); // (found over the code that was in RAM)
        }
        PollForget();
        SHADOW_TIMING_ALSO(ShadowSync());
    }
    ar.Pod(MMUCR);
    ar.Pod(PTEH);
    ar.Pod(PTEL);
    ar.Pod(TTB);
    ar.Pod(TEA);
    ar.Pod(SAR);
    ar.Pod(DAR);
    ar.Pod(DMATCR);
    ar.Pod(CHCR);
    ar.Pod(DMAOR);
    ar.Pod(portOut);
    ar.Vec(misc);
#ifdef SPELUNK_SH2
    ar.Pod(sh2);
    ar.Pod(sh2Timing);
    PollForget();
#endif
    if (!ar.Saving()) {
        // (every page of translated code is compared again; the interrupt state is worked out again)
        if (!keepEpochs) {
            for (uint32 &e : pageEpoch) {
                e++;
            }
        }
        RecalcInterrupts();
    }
}

void SH3::Describe(FILE *out) const {
    for (int i = 0; i < 16; i++) {
        fprintf(out, "sh3.R%d %08X\n", i, R[i]);
    }
    for (int i = 0; i < 8; i++) {
        fprintf(out, "sh3.bank%d %08X\n", i, bank[i]);
    }
    fprintf(out, "sh3.PC %08X\nsh3.PR %08X\nsh3.GBR %08X\nsh3.VBR %08X\nsh3.SSR %08X\nsh3.SPC %08X\n", PC, PR, GBR, VBR, SSR, SPC);
    fprintf(out, "sh3.MACH %08X\nsh3.MACL %08X\nsh3.SR %08X\nsh3.cycles %llu\n", MACH, MACL, GetSR(), static_cast<unsigned long long>(cycles));
    fprintf(out, "sh3.IPRA %04X\nsh3.IPRB %04X\nsh3.IPRC %04X\nsh3.IPRD %04X\nsh3.INTEVT %08X\nsh3.INTEVT2 %08X\nsh3.EXPEVT %08X\n", IPRA, IPRB,
            IPRC, IPRD, INTEVT, INTEVT2, EXPEVT);
    for (int i = 0; i < 3; i++) {
        fprintf(out, "sh3.TMU%d.TCOR %08X\nsh3.TMU%d.TCR %04X\n", i, tmu[i].TCOR, i, tmu[i].TCR);
    }
}

#ifdef SPELUNK_SHADOW_TIMING
void SH3::ShadowFail(const char *where) {
    fprintf(stderr, "shadow: MISMATCH at %s: cycle %llu, pc %08X, event %llu\n", where, static_cast<unsigned long long>(cycles), PC,
            static_cast<unsigned long long>(shadowEvents));
    const uint64 first = shadowEvents > 64 ? shadowEvents - 64 : 0;
    for (uint64 i = first; i < shadowEvents; i++) {
        const ShadowRecord &r = shadowLog[i & 63];
        fprintf(stderr, "shadow:   #%llu %c insn %08X addr %08X bytes %u at cycle %llu: %u, reference %u\n",
                static_cast<unsigned long long>(i), r.kind, r.insn, r.address, r.bytes, static_cast<unsigned long long>(r.cycles), r.got, r.want);
    }
    fprintf(stderr, "shadow: the fields that differ (in use, reference):\n%s", TimingDiff(memoryTiming, refTiming).c_str());
    fflush(stderr);
    std::_Exit(3);
}
#endif

} // namespace spelunk

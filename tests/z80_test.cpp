// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
// The Z80 interpreter's self-test (machine/z80.h): R's low seven bits count each M1 cycle and its top bit keeps its
// value (only LD R,A writes bit 7); the block I/O instructions' flags come from B after its decrement, the byte moved
// and its sum with C + 1 (INI), C - 1 (IND) or L after HL's step (OUTI/OUTD). Each R case runs LD R,A; NOP; LD A,R
// and looks at A and R after it; each block I/O case runs its one instruction with synthetic input and output.
//   ninja -C build/<game> z80-test && build/<game>/z80-test
#include "../machine/z80.h"

#include <cstdio>
#include <vector>

using namespace spelunk;

namespace {

// 64 KB of memory at 0; the block I/O cases set `in`, put the byte for OUT at HL, and look at the port and the byte
// transferred (and, for IN, the byte written to (HL))
struct Memory : Z80Bus {
    std::vector<uint8_t> bytes = std::vector<uint8_t>(0x10000, 0);
    uint8_t in = 0xFF;
    bool inCalled = false, outCalled = false;
    uint16_t inPort = 0, outPort = 0;
    uint8_t outValue = 0;
    uint8_t Read(uint16_t address) override {
        return bytes[address];
    }
    void Write(uint16_t address, uint8_t value) override {
        bytes[address] = value;
    }
    uint8_t In(uint16_t port) override {
        inCalled = true;
        inPort = port;
        return in;
    }
    void Out(uint16_t port, uint8_t value) override {
        outCalled = true;
        outPort = port;
        outValue = value;
    }
};

struct Case {
    const char *name;
    uint8_t a;            // before
    uint8_t aAfter;       // expected after
    uint8_t refreshAfter; // expected R after
};

const Case kCases[] = {
    // LD R,A; NOP; LD A,R: bit 7 set stays set while the low seven bits wrap 0x7F -> 0x00
    {"bit 7 stays set at the wrap", 0xFF, 0x82, 0x82},
    // the same with bit 7 clear
    {"bit 7 stays clear at the wrap", 0x7F, 0x02, 0x02},
    // no wrap
    {"low seven bits count", 0x12, 0x15, 0x15},
};

bool Run(const Case &c) {
    Memory memory;
    memory.bytes[0] = 0xED; // LD R,A
    memory.bytes[1] = 0x4F;
    memory.bytes[2] = 0x00; // NOP
    memory.bytes[3] = 0xED; // LD A,R
    memory.bytes[4] = 0x5F;
    Z80 cpu(memory);
    cpu.Reset();
    cpu.r[7] = c.a;
    for (int i = 0; i < 3; i++) {
        cpu.Step();
    }
    const bool ok = cpu.r[7] == c.aAfter && cpu.refresh == c.refreshAfter;
    if (!ok) {
        printf("FAIL %s: A %02X (%02X), R %02X (%02X)\n", c.name, cpu.r[7], c.aAfter, cpu.refresh, c.refreshAfter);
    }
    return ok;
}

// A block I/O instruction: what it starts with and what it leaves. F starts at 0xFF (Reset's value), so every bit
// of the expected F comes from the instruction.
struct IoCase {
    const char *name;
    bool out;          // outi/outd/otir/otdr rather than ini/ind/inir/indr
    uint8_t opcode;    // the opcode after ED
    uint8_t b, c;      // before
    uint16_t hl;       // before
    uint8_t value;     // the byte In gives, or what memory holds at HL for Out
    uint8_t fAfter;    // expected F
    uint8_t bAfter;    // expected B (C is unchanged)
    uint16_t hlAfter;  // expected HL
    uint16_t port;     // expected port: BC before IN's decrement, BC after OUT's
    uint16_t pcAfter;  // expected PC (0 when a repeat goes round again)
    unsigned cycles;   // expected clock cycles
};

const IoCase kIoCases[] = {
    // INI: C + 1 = 5B, D0 + 5B carries out of bit 7; B 02->01, N from D0's top bit
    {"ini", false, 0xA2, 0x02, 0x5A, 0x1000, 0xD0, 0x13, 0x01, 0x1001, 0x025A, 2, 16},
    // IND: C - 1 = 3F, 7F + 3F = BE; B 01->00 sets Z, P/V from (6 ^ 00), no carry
    {"ind", false, 0xAA, 0x01, 0x40, 0x2000, 0x7F, 0x44, 0x00, 0x1FFF, 0x0140, 2, 16},
    // INIR: C + 1 = FF, 01 + FF carries; B 03->02 goes round again
    {"inir", false, 0xB2, 0x03, 0xFE, 0x3000, 0x01, 0x11, 0x02, 0x3001, 0x03FE, 0, 21},
    // INDR: C - 1 = FF, 00 + FF = FF; B 0C->0B goes round again, X from B's bit 3
    {"indr", false, 0xBA, 0x0C, 0x00, 0x4000, 0x00, 0x0C, 0x0B, 0x3FFF, 0x0C00, 0, 21},
    // OUTI: L after HL's step = 01, 90 + 01 = 91; B 02->01, N from 90's top bit, P/V from (1 ^ 01)
    {"outi", true, 0xA3, 0x02, 0x34, 0x5000, 0x90, 0x06, 0x01, 0x5001, 0x0134, 2, 16},
    // OUTD: L after HL's step = FF, 40 + FF carries; B 01->00 sets Z
    {"outd", true, 0xAB, 0x01, 0x00, 0x6000, 0x40, 0x51, 0x00, 0x5FFF, 0x0000, 2, 16},
    // OTIR: L after HL's step = 01, 7E + 01 = 7F; B 03->02 goes round again, P/V from (7 ^ 02)
    {"otir", true, 0xB3, 0x03, 0x12, 0x7000, 0x7E, 0x04, 0x02, 0x7001, 0x0212, 0, 21},
    // OTDR: L after HL's step = FF, F0 + FF carries; B 01->00, no repeat
    {"otdr", true, 0xBB, 0x01, 0x80, 0x8000, 0xF0, 0x53, 0x00, 0x7FFF, 0x0080, 2, 16},
    // INI with B after the decrement in 0x80..0xBF (A1->A0): S and Y from B, N from F8's top bit, H and C from
    // F8 + 08 carrying, P/V from (0 ^ A0)
    {"ini with B's top bits", false, 0xA2, 0xA1, 0x07, 0x9000, 0xF8, 0xB7, 0xA0, 0x9001, 0xA107, 2, 16},
};

bool RunIo(const IoCase &c) {
    Memory memory;
    memory.bytes[0] = 0xED;
    memory.bytes[1] = c.opcode;
    if (c.out) {
        memory.bytes[c.hl] = c.value;
    } else {
        memory.in = c.value;
    }
    Z80 cpu(memory);
    cpu.Reset();
    cpu.r[0] = c.b;
    cpu.r[1] = c.c;
    cpu.SetHL(c.hl);
    const unsigned cycles = cpu.Step();
    const bool called = c.out ? memory.outCalled : memory.inCalled;
    const bool otherCalled = c.out ? memory.inCalled : memory.outCalled;
    const uint16_t port = c.out ? memory.outPort : memory.inPort;
    const uint8_t written = c.out ? memory.outValue : memory.bytes[c.hl];
    const bool ok = called && !otherCalled && cpu.f == c.fAfter && cpu.r[0] == c.bAfter && cpu.r[1] == c.c &&
                    cpu.HL() == c.hlAfter && cpu.pc == c.pcAfter && cycles == c.cycles && port == c.port &&
                    written == c.value;
    if (!ok) {
        printf("FAIL %s: F %02X (%02X), B %02X (%02X), HL %04X (%04X), PC %04X (%04X), cycles %u (%u), "
               "port %04X (%04X), byte %02X (%02X)\n",
               c.name, cpu.f, c.fAfter, cpu.r[0], c.bAfter, cpu.HL(), c.hlAfter, cpu.pc, c.pcAfter, cycles,
               c.cycles, port, c.port, written, c.value);
        if (!called || otherCalled) {
            printf("     %s called %d, the other direction %d\n", c.out ? "Out" : "In", called, otherCalled);
        }
    }
    return ok;
}

} // namespace

int main() {
    unsigned failed = 0, count = 0;
    for (const Case &c : kCases) {
        count++;
        failed += !Run(c);
    }
    for (const IoCase &c : kIoCases) {
        count++;
        failed += !RunIo(c);
    }
    printf("z80-test: %u of %u cases right\n", count - failed, count);
    return failed ? 1 : 0;
}

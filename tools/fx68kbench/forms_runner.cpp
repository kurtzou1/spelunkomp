// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// tools/fx68kbench/forms_runner.cpp: runs one synthetic instruction-form case on the port's 68000 interpreter
// (machine/m68k.h, machine/m68k.cpp, machine/m68k_020.cpp) from a 64 KB memory image and a small state file written
// by forms.py. Prints the CPU state after the requested steps and the memory probes audit.py asks for.
// Built by audit.py into its --build-dir, never into the source tree:
//   forms_runner IMAGE STATE
// state lines (hex, no 0x): pc, sr, d0-d7, a0-a7, otherSP, is020, steps, irq, probe ADDR LEN
// output lines: pc, sr, d0-d7, a0-a7, otherSP, supervisor, stopped, cycles, last_cycles, irqAck, mem ADDR HEX
#include "machine/m68k.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

using namespace spelunk;

namespace {

// 64 KB of memory at 0, big-endian; the stack pointers stay inside it
struct Bus : M68KBus {
    std::vector<uint8_t> mem = std::vector<uint8_t>(0x10000, 0);
    int acks = 0;
    int ackLevel = 0;
    uint8_t Read8(uint32_t address) override {
        return mem[address & 0xFFFF];
    }
    uint16_t Read16(uint32_t address) override {
        const uint32_t a = address & 0xFFFF;
        return static_cast<uint16_t>(mem[a] << 8 | mem[(a + 1) & 0xFFFF]);
    }
    void Write8(uint32_t address, uint8_t value) override {
        mem[address & 0xFFFF] = value;
    }
    void Write16(uint32_t address, uint16_t value) override {
        const uint32_t a = address & 0xFFFF;
        mem[a] = static_cast<uint8_t>(value >> 8);
        mem[(a + 1) & 0xFFFF] = static_cast<uint8_t>(value);
    }
    uint16_t Fetch16(uint32_t address) override {
        return Read16(address);
    }
    void InterruptAck(unsigned level) override {
        acks++;
        ackLevel = static_cast<int>(level);
    }
};

bool ParseHex(const char *text, uint32_t &out) {
    if (text[0] == '\0' || text[0] == '-' || text[0] == '+') {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    const unsigned long long value = strtoull(text, &end, 16);
    if (end == text || *end != '\0' || errno == ERANGE || value > 0xFFFFFFFFull) {
        return false;
    }
    out = static_cast<uint32_t>(value);
    return true;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: forms_runner IMAGE STATE\n");
        return 2;
    }
    Bus bus;
    if (FILE *f = fopen(argv[1], "rb")) {
        const size_t n = fread(bus.mem.data(), 1, bus.mem.size(), f);
        const int extra = fgetc(f);
        const bool readError = ferror(f) != 0;
        fclose(f);
        if (n != bus.mem.size() || extra != EOF || readError) {
            fprintf(stderr, "forms_runner: %s: expected exactly a 65536-byte image, read %zu bytes%s\n", argv[1], n,
                    extra != EOF ? " plus trailing bytes" : "");
            return 2;
        }
    } else {
        fprintf(stderr, "forms_runner: cannot open image %s\n", argv[1]);
        return 2;
    }

    uint32_t pc = 0x400, sr = 0x2000, otherSP = 0x1F00;
    uint32_t regsD[8] = {}, regsA[8] = {};
    regsA[7] = 0x2F00;
    unsigned steps = 1, irq = 0, irqAtStep = 1;
    bool is020 = false;
    std::vector<std::pair<uint32_t, unsigned>> probes;
    {
        FILE *f = fopen(argv[2], "r");
        if (!f) {
            fprintf(stderr, "forms_runner: cannot open state %s\n", argv[2]);
            return 2;
        }
        char line[256];
        while (fgets(line, sizeof line, f)) {
            char key[32] = {}, value[128] = {};
            if (sscanf(line, "%31s %127s", key, value) != 2) {
                continue;
            }
            uint32_t v = 0;
            if (strcmp(key, "probe") == 0) {
                char lenText[128] = {};
                uint32_t len = 0;
                if (sscanf(line, "probe %127s %127s", value, lenText) != 2 || !ParseHex(value, v) ||
                    !ParseHex(lenText, len) || len > 0x10000) {
                    fprintf(stderr, "forms_runner: bad probe line: %s", line);
                    return 2;
                }
                probes.emplace_back(v, static_cast<unsigned>(len));
                continue;
            }
            if (!ParseHex(value, v)) {
                fprintf(stderr, "forms_runner: bad value for %s: %s\n", key, value);
                return 2;
            }
            if (strcmp(key, "pc") == 0) {
                pc = v;
            } else if (strcmp(key, "sr") == 0) {
                sr = v;
            } else if (strcmp(key, "otherSP") == 0) {
                otherSP = v;
            } else if (strcmp(key, "is020") == 0) {
                is020 = v != 0;
            } else if (strcmp(key, "steps") == 0) {
                steps = v;
            } else if (strcmp(key, "irq") == 0) {
                irq = v;
            } else if (strcmp(key, "irq_at_step") == 0) {
                irqAtStep = v;
            } else if (key[0] == 'd' && key[1] >= '0' && key[1] <= '7' && key[2] == '\0') {
                regsD[key[1] - '0'] = v;
            } else if (key[0] == 'a' && key[1] >= '0' && key[1] <= '7' && key[2] == '\0') {
                regsA[key[1] - '0'] = v;
            } else {
                fprintf(stderr, "forms_runner: unknown state key %s\n", key);
                return 2;
            }
        }
        fclose(f);
    }

    M68K cpu(bus);
    cpu.is020 = is020;
    // (a7 is the supervisor stack, otherSP the user stack: SetSR swaps them when SR says user mode)
    cpu.a[7] = regsA[7];
    cpu.otherSP = otherSP;
    cpu.SetSR(static_cast<uint16_t>(sr));
    for (int i = 0; i < 8; i++) {
        cpu.d[i] = regsD[i];
    }
    for (int i = 0; i < 7; i++) {
        cpu.a[i] = regsA[i];
    }
    if (irqAtStep < 1 || irqAtStep > steps) {
        fprintf(stderr, "forms_runner: irq_at_step %u must be 1..%u\n", irqAtStep, steps);
        return 2;
    }
    cpu.pc = pc;
    cpu.cycles = 0;
    uint32_t last = 0;
    int acksSeen = 0;
    for (unsigned n = 0; n < steps; n++) {
        if (irq && n + 1 == irqAtStep) {
            cpu.SetInterruptLevel(static_cast<uint8_t>(irq));
        }
        last = cpu.Step();
        cpu.cycles += last;
        if (bus.acks > acksSeen) {
            acksSeen = bus.acks;
            cpu.SetInterruptLevel(0);
        }
    }

    printf("pc %08x\n", cpu.pc & 0xFFFFFF);
    printf("sr %04x\n", cpu.SR());
    for (int i = 0; i < 8; i++) {
        printf("d%d %08x\n", i, cpu.d[i]);
    }
    for (int i = 0; i < 8; i++) {
        printf("a%d %08x\n", i, cpu.a[i]);
    }
    printf("otherSP %08x\n", cpu.otherSP);
    printf("supervisor %d\n", cpu.supervisor ? 1 : 0);
    printf("stopped %d\n", cpu.stopped ? 1 : 0);
    printf("cycles %llu\n", static_cast<unsigned long long>(cpu.cycles));
    printf("last_cycles %u\n", last);
    printf("irqAck %d\n", bus.acks ? bus.ackLevel : 0);
    printf("irqAcks %d\n", bus.acks);
    for (const auto &p : probes) {
        printf("mem %08x ", p.first & 0xFFFF);
        for (unsigned i = 0; i < p.second; i++) {
            printf("%02x", bus.mem[(p.first + i) & 0xFFFF]);
        }
        printf("\n");
    }
    return 0;
}

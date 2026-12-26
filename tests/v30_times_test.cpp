// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The V30's clocks (machine/v30_times.h): every opcode has its own, but for those named here. The recordings of the chip that
// tools/v30test runs hold one register of the eight in some families, so that test can't see one without
// (MOV of a word to a register took 12 clocks for 4 in seven of the eight until 2026-12-24).
#include "../machine/v30.h"

#include <cstdio>

int main() {
    // Prefixes, which are not looked up (0F, the segments', LOCK, the repeats), and what no recording has: 63 to 65, the string
    // instructions of the ports, POLL, D6, F1 and HLT
    static constexpr unsigned kNone[] = {0x0F, 0x26, 0x2E, 0x36, 0x3E, 0x63, 0x64, 0x65, 0x6C, 0x6D, 0x6E, 0x6F, 0x9B, 0xD6, 0xF0, 0xF1, 0xF2, 0xF3, 0xF4};
    int failures = 0;
    for (unsigned opcode = 0; opcode < 0x100; opcode++) {
        bool none = false;
        for (const unsigned n : kNone) {
            none |= n == opcode;
        }
        if (spelunk::V30::Timed(opcode) == none) {
            fprintf(stderr, "v30_times: %02X %s\n", opcode, none ? "has clocks now: take it off this list" : "has no clocks");
            failures++;
        }
    }
    printf("v30_times: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kurt. Part of spelunkomp.
// The PGM sound chip reset while it runs (machine/ics2115.cpp, Ics2115::Reset): the 68000 resets the chip and lets
// the Z80 go at 0xC00008 (leaving the test menu does). Reset(at) starts the chip's clock at `at` and makes no samples
// of the time before it: a reset that started from tick 0 and ran the chip up to `now` made one silent sample for
// every sample time since power on, putting as many seconds of silence into `out` as the board had run.
//   ninja -C build/<game> ics2115-reset-test && build/<game>/ics2115-reset-test
#include "../machine/ics2115.h"

#include <cassert>
#include <cstdint>
#include <cstdio>

using namespace spelunk;

int main() {
    uint8_t rom[16] = {};
    Ics2115 chip;
    chip.rom = rom;
    chip.romSize = sizeof rom;
    chip.Reset();
    chip.RunTo(10240); // (samples at 0, 1024, ..., 10240: 11)
    assert(chip.Now() == 10240);
    assert(chip.out.size() == 11);
    chip.out.clear();
    const uint64_t at = 12345;
    chip.Reset(at);
    assert(chip.Now() == at);
    assert(chip.out.empty());
    chip.RunTo(at + 1024); // (samples at `at` and `at + 1024`)
    assert(chip.Now() == at + 1024);
    assert(chip.out.size() == 2);
    chip.Reset(); // (a power-on reset starts at 0 again)
    assert(chip.Now() == 0);
    assert(chip.out.empty());
    std::printf("ics2115-reset-test: ok\n");
    return 0;
}

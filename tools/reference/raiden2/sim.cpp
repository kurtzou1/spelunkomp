// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Runs board.sv: Raiden II's and Raiden DX's CPU board as the FPGA core has it, at 96 MHz.
//   sim PROGRAM Z80ROM SAMPLES1 SAMPLES2 CONTROLS FRAMES RAMLOG PICTURES
// The board's time here is the clocks the V30 is given (kFrameCycles of machine/seibucop.h to a frame), so the time the core
// stops it for the COP is none, as it is in the port: nobody knows the board's, and this tests the V30 and what the COP does.
// PICTURES: a line for each frame: the clock the sprites were last handed over at (0: they were not), how many times they
// were, and the clocks the core's COP would have stopped the V30 for. REF_TRACE=FROM:TO:FILE: every bus cycle between two clocks.
// CONTROLS: the runner's --controls-log. The random numbers are the frame's (the runner's --random-by-frame).
#include "Vboard.h"
#include "Vboard__Dpi.h"
#include "svdpi.h"
#include "verilated.h"

#include "seibuv30_sound.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

static std::vector<uint8_t> Bytes(const char *path) {
    std::vector<uint8_t> v;
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "no %s\n", path);
        exit(1);
    }
    for (int c; (c = fgetc(f)) != EOF;) {
        v.push_back(static_cast<uint8_t>(c));
    }
    fclose(f);
    return v;
}

int main(int argc, char **argv) {
    if (argc < 9) {
        fprintf(stderr, "sim PROGRAM Z80ROM SAMPLES1 SAMPLES2 CONTROLS FRAMES RAMLOG PICTURES\n");
        return 2;
    }
    const std::vector<uint8_t> program = Bytes(argv[1]);
    if (program.size() != 0x100000 && program.size() != 0x200000) {
        fprintf(stderr, "%s is not a program\n", argv[1]);
        return 1;
    }
    spelunk::SeibuV30Sound sound{spelunk::SeibuV30Sound::Kind::Ym2151};
    sound.rom = Bytes(argv[2]);
    sound.samples = Bytes(argv[3]);
    sound.samples2 = Bytes(argv[4]);
    sound.held = true;
    sound.Reset();
    FILE *controls = fopen(argv[5], "r");
    const uint64_t frames = strtoull(argv[6], nullptr, 0);
    FILE *ram = fopen(argv[7], "wb"), *pictures = fopen(argv[8], "w");
    if (!controls || !ram || !pictures) {
        fprintf(stderr, "the files\n");
        return 1;
    }
    auto top = std::make_unique<Vboard>();
    top->clk = 0;
    top->reset = 1;
    top->dx = program.size() == 0x200000;
    top->vblank = 0;
    top->random = 0;
    top->p1 = top->p2 = 0xFF;
    top->dips = top->system = top->snd_rdata = 0xFFFF;
    top->eval();
    svSetScope(svGetScopeFromName("TOP.board"));
    for (size_t i = 0; i < program.size() / 2; i++) {
        load(static_cast<int>(i), program[i * 2] | program[i * 2 + 1] << 8);
    }
    auto clock = [&] {
        top->clk = 1;
        top->eval();
        top->clk = 0;
        top->eval();
    };
    for (int i = 0; i < 64; i++) {
        clock();
    }
    top->reset = 0;

    constexpr uint64_t kFrame = 288354, kBlank = kFrame - 240 * 1028;
    FILE *trace = nullptr;
    unsigned long long traceFrom = 0, traceTo = 0;
    if (const char *e = getenv("REF_TRACE")) {
        char file[512] = "";
        if (sscanf(e, "%llu:%llu:%511s", &traceFrom, &traceTo, file) == 3) {
            trace = fopen(file, "w");
        }
    }
    uint64_t t = 0, real = 0, traceBegan = 0;
    bool reading = false, writing = false, wasBus = false;
    uint32_t traceAt = 0;
    char traceWhat = 0;
    std::vector<uint8_t> image(0x20000);
    const auto begun = std::chrono::steady_clock::now();
    for (uint64_t f = 0; f < frames; f++) {
        unsigned p1 = 0xFF, p2 = 0xFF, coins = 0, dips = 0xFFFF, system = 0xFFFF;
        if (fscanf(controls, "%x %x %x %x %x", &p1, &p2, &coins, &dips, &system) != 5) {
            fprintf(stderr, "no controls for frame %llu\n", static_cast<unsigned long long>(f));
            return 1;
        }
        top->p1 = static_cast<uint8_t>(p1);
        top->p2 = static_cast<uint8_t>(p2);
        top->dips = static_cast<uint16_t>(dips);
        top->system = static_cast<uint16_t>(system);
        top->random = static_cast<uint16_t>(f);
        sound.coins = static_cast<uint8_t>(coins);
        uint64_t handed = 0, count = 0, stopped = 0;
        for (const uint64_t end = (f + 1) * kFrame; t < end; real++) {
            top->vblank = t < f * kFrame + kBlank;
            clock();
            t += top->ce;
            stopped += top->stopped;
            if (top->picture) {
                handed = t;
                count++;
            }
            const bool bus = top->rd || top->wr;
            if (trace && t >= traceFrom && t < traceTo) {
                if (wasBus && !bus) {
                    fprintf(trace, "%llu %c %05X\n", static_cast<unsigned long long>(traceBegan), traceWhat, traceAt);
                }
                if (bus && !wasBus) {
                    traceBegan = t;
                }
                if (bus) {
                    traceAt = top->addr;
                    traceWhat = top->wr ? 'W' : top->code ? 'F' : 'R';
                }
            }
            wasBus = bus;
            if (top->snd_rd && !reading) {
                sound.RunTo(t);
                top->snd_rdata = static_cast<uint16_t>(0xFF00 | sound.LinkRead(top->snd_addr & 7));
            }
            reading = top->snd_rd;
            if (top->snd_wr && !writing) {
                sound.RunTo(t);
                sound.LinkWrite(top->snd_addr & 7, static_cast<uint8_t>(top->snd_wdata));
            }
            writing = top->snd_wr;
        }
        sound.RunTo(t);
        fprintf(pictures, "%llu %llu %llu\n", static_cast<unsigned long long>(handed), static_cast<unsigned long long>(count),
                static_cast<unsigned long long>(stopped / 6));
        for (int at = 0; at < 0x20000; at += 2) {
            const int w = peek(at);
            image[at] = static_cast<uint8_t>(w);
            image[at + 1] = static_cast<uint8_t>(w >> 8);
        }
        fwrite(image.data(), 1, image.size(), ram);
        if (f % 60 == 59) {
            fflush(ram);
            fflush(pictures);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count();
            fprintf(stderr, "frame %llu, %.2f a second, clocks given: %.4f of the real ones\n", static_cast<unsigned long long>(f + 1),
                    static_cast<double>(f + 1) / s, static_cast<double>(t) * 6 / static_cast<double>(real));
        }
    }
    if (trace) {
        fclose(trace);
    }
    fclose(ram);
    fclose(pictures);
    return 0;
}

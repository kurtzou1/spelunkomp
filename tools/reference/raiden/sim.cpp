// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Runs board.sv: the reference's two CPU boards at 80 MHz, a frame of 262 x 640 CPU clocks as machine/seibuv30.h has it.
// REF_TRACE=main|sub:FROM:TO:FILE: every bus cycle of one CPU between two clocks (its first clock, what, the address).
//   sim PROGRAM Z80ROM SAMPLES CONTROLS FRAMES RAMLOG MESSAGES
// PROGRAM: the runner's --dump-program (both programs, unscrambled). CONTROLS: its --controls-log (a line a frame: player 1,
// player 2, the coins, the switches, as the board reads them, in hex). RAMLOG: the 64 KB as `ram` lays it out, as each frame ends (its --ram-log).
// MESSAGES: each write to the shared RAM's first 16 bytes (compare.py).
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
    if (argc < 8) {
        fprintf(stderr, "sim PROGRAM Z80ROM SAMPLES CONTROLS FRAMES RAMLOG MESSAGES\n");
        return 2;
    }
    const std::vector<uint8_t> program = Bytes(argv[1]);
    if (program.size() != 0xA0000) {
        fprintf(stderr, "%s is not both programs\n", argv[1]);
        return 1;
    }
    spelunk::SeibuV30Sound sound;
    sound.rom = Bytes(argv[2]);
    sound.samples = Bytes(argv[3]);
    sound.held = true;
    sound.Reset();
    FILE *controls = fopen(argv[4], "r");
    const uint64_t frames = strtoull(argv[5], nullptr, 0);
    FILE *ram = fopen(argv[6], "wb"), *messages = fopen(argv[7], "w");
    if (!controls || !ram || !messages) {
        fprintf(stderr, "the files\n");
        return 1;
    }

    auto top = std::make_unique<Vboard>();
    top->clk = 0;
    top->reset = 1;
    top->vblank = 0;
    top->p1 = top->p2 = 0xFF;
    top->dips = 0xFFFF;
    top->snd_rdata = 0xFFFF;
    top->eval();
    svSetScope(svGetScopeFromName("TOP.board"));
    for (int i = 0; i < 0x30000; i++) {
        load(0, i, program[i * 2] | program[i * 2 + 1] << 8);
    }
    for (int i = 0; i < 0x20000; i++) {
        load(1, i, program[0x60000 + i * 2] | program[0x60000 + i * 2 + 1] << 8);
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

    constexpr uint64_t kFrame = 262 * 640, kBlank = 38 * 640;
    uint64_t traceFrom = ~0ull, traceTo = 0;
    bool traceSub = false, wasRead = false, wasWrite = false;
    FILE *trace = nullptr;
    if (const char *e = getenv("REF_TRACE")) {
        char who[8] = "", file[512] = "";
        unsigned long long a = 0, b = 0;
        if (sscanf(e, "%7[^:]:%llu:%llu:%511s", who, &a, &b, file) == 4 && (trace = fopen(file, "w"))) {
            traceSub = who[0] == 's';
            traceFrom = a * 8;
            traceTo = b * 8;
        }
    }
    uint64_t t = 0, mainClocks = 0, subClocks = 0;
    bool reading = false, writing = false, mainTold = false, subTold = false;
    std::vector<uint8_t> image(0x10000);
    const auto begun = std::chrono::steady_clock::now();
    for (uint64_t f = 0; f < frames; f++) {
        unsigned p1 = 0xFF, p2 = 0xFF, coins = 0, dips = 0xFFFF;
        if (fscanf(controls, "%x %x %x %x", &p1, &p2, &coins, &dips) != 4) {
            fprintf(stderr, "no controls for frame %llu\n", static_cast<unsigned long long>(f));
            return 1;
        }
        top->p1 = static_cast<uint8_t>(p1);
        top->p2 = static_cast<uint8_t>(p2);
        top->dips = static_cast<uint16_t>(dips);
        sound.coins = static_cast<uint8_t>(coins);
        for (uint64_t c = 0; c < kFrame * 8; c++, t++) {
            top->vblank = c < kBlank * 8;
            clock();
            if (trace && t >= traceFrom && t < traceTo) {
                // (the address's lowest bit is right a clock into the cycle, so a cycle is told of as it ends)
                static uint64_t began;
                static uint32_t at;
                static char what;
                const bool rd = traceSub ? top->s_rd : top->m_rd, wr = traceSub ? top->s_wr : top->m_wr;
                if ((wasRead && !rd) || (wasWrite && !wr)) {
                    fprintf(trace, "%llu %c %05X\n", static_cast<unsigned long long>(began / 8), what, at);
                }
                if ((rd && !wasRead) || (wr && !wasWrite)) {
                    began = t;
                }
                if (rd || wr) {
                    at = traceSub ? top->s_addr : top->m_addr;
                    what = wr ? 'W' : (traceSub ? top->s_code : top->m_code) ? 'F' : 'R';
                }
                wasRead = rd;
                wasWrite = wr;
            }
            mainClocks += top->main_ce;
            subClocks += top->sub_ce;
            if (top->snd_rd && !reading) {
                sound.RunTo(t / 8);
                top->snd_rdata = static_cast<uint16_t>(0xFF00 | sound.LinkRead(top->snd_addr));
            }
            reading = top->snd_rd;
            if (top->snd_wr && !writing) {
                sound.RunTo(t / 8);
                sound.LinkWrite(top->snd_addr, static_cast<uint8_t>(top->snd_wdata));
            }
            writing = top->snd_wr;
            if (top->m_message && !mainTold) {
                fprintf(messages, "%llu main %X %04X\n", static_cast<unsigned long long>(t / 8), top->m_message_at * 2, top->m_message_is);
            }
            mainTold = top->m_message;
            if (top->s_message && !subTold) {
                fprintf(messages, "%llu sub %X %04X\n", static_cast<unsigned long long>(t / 8), top->s_message_at * 2, top->s_message_is);
            }
            subTold = top->s_message;
        }
        sound.RunTo(t / 8);
        for (int at = 0; at < 0x10000; at += 2) {
            const int w = peek(at);
            image[at] = static_cast<uint8_t>(w);
            image[at + 1] = static_cast<uint8_t>(w >> 8);
        }
        fwrite(image.data(), 1, image.size(), ram);
        if (f % 60 == 59) {
            fflush(ram);
            fflush(messages);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count();
            fprintf(stderr, "frame %llu, %.2f a second, clocks given: main %.4f sub %.4f\n", static_cast<unsigned long long>(f + 1),
                    static_cast<double>(f + 1) / s, static_cast<double>(mainClocks) * 8 / static_cast<double>(t),
                    static_cast<double>(subClocks) * 8 / static_cast<double>(t));
        }
    }
    if (trace) {
        fclose(trace);
    }
    fclose(ram);
    fclose(messages);
    return 0;
}

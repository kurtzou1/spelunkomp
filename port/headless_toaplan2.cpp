// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// A Toaplan 2 board (machine/toaplan2.h) with no window: runs a game for a number of frames with scripted input, and
// writes screenshots, RAM dumps, per-frame hashes and the places its code reached (the checks and the translator's
// input). The same options as port/headless68k.cpp, Cave's 68000 board's, less its measurements of that board:
//
//   --game games/<id>/game.cfg   --roms FOLDER   --frames N
//   --cpu interpreter|blocks|native|check   how the game's code is run
//   --shot FRAME:file.png   (--raw-shots: as the board draws it, 320 x 240)
//   --dump-ram FRAME:file   --dump-program FILE   --dump-z80 FRAME:file
//   --features NAME[=VALUE],...   the game's features on (runtime/game.h)   --boxes FRAME:file   its hit boxes then
//   --press FRAME:COUNT:BITS[:PLAYER]   --system FRAME:COUNT:BITS   --auto SEED[:FROM]
//   --poke FROM:ADDRESS:VALUE[:BYTES]   --poke-at FRAME:ADDRESS:VALUE[:BYTES]
//   --dips A:B:C                       the DIP switches (hex) in place of game.cfg's
//   --hash-log FILE   --frame-log FILE   --spin ADDRESS   --record-entries FILE   --wav FILE
//   --z80 interpreter|native   --record-z80-entries FILE   --save-state FRAME:file   --load-state file
//   SPELUNK_WATCH=lo-hi   SPELUNK_TRACE_AT=ADDRESS,...   SPELUNK_FRAME_DUMP=FILE[:DIV]
//   SPELUNK_GP9001_SPRITE_CLOCKS=N   (an unsigned 32-bit decimal or 0x hex sprite clock budget in place of 432 * 262;
//   also turns on the per-frame counts)   SPELUNK_GP9001_SPRITE_STATS=1   (the counts with the default budget)
#include "../machine/read_file.h"
#include "../machine/toaplan2.h"
#include "../runtime/game.h"
#include "../runtime/native68k.h"
#include "../runtime/native_z80.h"
#include "../runtime/romset.h"
#include "../runtime/state.h"
#include "frame_dump.h"
#include "png_write.h"
#include "state_file.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <string>

using namespace spelunk;

namespace {
struct Held {
    uint64_t from, count;
    uint32_t bits;
    int player; // (-1: the system switches)
};

// The picture turned `degrees` clockwise (0, 90, 180 or 270)
std::vector<uint32_t> Turned(const uint32_t *in, int w, int h, int degrees, int &outW, int &outH) {
    outW = degrees % 180 ? h : w;
    outH = degrees % 180 ? w : h;
    std::vector<uint32_t> out(static_cast<size_t>(outW) * outH);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int ox = x, oy = y;
            switch (degrees) {
            case 90: ox = h - 1 - y; oy = x; break;
            case 180: ox = w - 1 - x; oy = h - 1 - y; break;
            case 270: ox = y; oy = w - 1 - x; break;
            default: break;
            }
            out[static_cast<size_t>(oy) * outW + ox] = in[static_cast<size_t>(y) * w + x];
        }
    }
    return out;
}
} // namespace

int main(int argc, char **argv) {
    std::string configPath, romFolder = "rom", cpuMode = "native", z80Mode = "native", z80EntriesPath, hashLog, entriesPath, loadState, scoresPath, wavPath, programPath;
    std::vector<int16_t> wav;
    uint64_t frames = 600, autoSeed = 0, autoFrom = 400;
    bool autoPlay = false, rawShots = false;
    std::map<uint64_t, std::string> shots, dumps, z80Dumps, saveStates, boxDumps;
    std::string featureList;
    std::vector<Held> held;
    std::string frameLog, ramLog;
    uint32_t spinAt = 1;
    std::string dipsGiven;
    struct Poke {
        uint64_t from;
        uint32_t address, value, bytes;
        bool once;
    };
    std::vector<Poke> pokes;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        auto frameAnd = [&](std::map<uint64_t, std::string> &into) {
            const std::string v = next();
            const size_t colon = v.find(':');
            into[strtoull(v.substr(0, colon).c_str(), nullptr, 0)] = v.substr(colon + 1);
        };
        if (a == "--poke" || a == "--poke-at") {
            const std::string v = next();
            Poke poke{0, 0, 0, 2, a == "--poke-at"};
            char *end = nullptr;
            poke.from = strtoull(v.c_str(), &end, 0);
            poke.address = static_cast<uint32_t>(strtoul(*end ? end + 1 : end, &end, 0));
            poke.value = static_cast<uint32_t>(strtoul(*end ? end + 1 : end, &end, 0));
            if (*end) {
                poke.bytes = static_cast<uint32_t>(strtoul(end + 1, nullptr, 0));
            }
            pokes.push_back(poke);
        } else if (a == "--game") {
            configPath = next();
        } else if (a == "--roms") {
            romFolder = next();
        } else if (a == "--frames") {
            frames = strtoull(next().c_str(), nullptr, 0);
        } else if (a == "--cpu") {
            cpuMode = next();
        } else if (a == "--shot") {
            frameAnd(shots);
        } else if (a == "--raw-shots") {
            rawShots = true;
        } else if (a == "--dump-ram") {
            frameAnd(dumps);
        } else if (a == "--features") {
            featureList = next();
        } else if (a == "--boxes") {
            frameAnd(boxDumps);
        } else if (a == "--dump-z80") {
            frameAnd(z80Dumps);
        } else if (a == "--z80") {
            z80Mode = next();
        } else if (a == "--record-z80-entries") {
            z80EntriesPath = next();
        } else if (a == "--dump-program") {
            programPath = next();
        } else if (a == "--save-state") {
            frameAnd(saveStates);
        } else if (a == "--load-state") {
            loadState = next();
        } else if (a == "--hash-log") {
            hashLog = next();
        } else if (a == "--frame-log") {
            frameLog = next();
        } else if (a == "--ram-log") {
            ramLog = next();
        } else if (a == "--dips") {
            dipsGiven = next();
        } else if (a == "--spin") {
            spinAt = static_cast<uint32_t>(strtoul(next().c_str(), nullptr, 16));
        } else if (a == "--wav") {
            wavPath = next();
        } else if (a == "--record-entries") {
            entriesPath = next();
        } else if (a == "--auto") {
            const std::string v = next();
            autoPlay = true;
            autoSeed = strtoull(v.c_str(), nullptr, 0);
            if (const size_t colon = v.find(':'); colon != std::string::npos) {
                autoFrom = strtoull(v.c_str() + colon + 1, nullptr, 0);
            }
        } else if (a == "--press" || a == "--system") {
            const std::string v = next();
            Held h{0, 1, 0, a == "--system" ? -1 : 0};
            unsigned long long from = 0, count = 1;
            unsigned bits = 0;
            int player = 1;
            if (sscanf(v.c_str(), "%llu:%llu:%i:%d", &from, &count, &bits, &player) < 3) {
                fprintf(stderr, "%s wants FRAME:COUNT:BITS\n", a.c_str());
                return 2;
            }
            h.from = from;
            h.count = count;
            h.bits = bits;
            if (h.player >= 0) {
                h.player = player == 2 ? 1 : 0;
            }
            held.push_back(h);
        } else {
            fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
    }

    GameConfig config;
    std::string error;
    if (configPath.empty()) {
        ParseGameConfig(BuiltInGameConfig(), config);
    } else if (!ReadGameConfig(configPath, config, error)) {
        fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    bool spriteStats = false;
    auto board = std::make_unique<Toaplan2>();
    if (const char *clocks = getenv("SPELUNK_GP9001_SPRITE_CLOCKS")) {
        const std::string text = clocks;
        bool ok = !text.empty();
        size_t i = 0;
        uint32_t base = 10;
        if (ok && text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
            base = 16;
            i = 2;
        }
        uint64_t value = 0;
        for (; ok && i < text.size(); i++) {
            const char c = text[i];
            uint32_t digit;
            if (c >= '0' && c <= '9') {
                digit = static_cast<uint32_t>(c - '0');
            } else if (base == 16 && c >= 'a' && c <= 'f') {
                digit = static_cast<uint32_t>(c - 'a' + 10);
            } else if (base == 16 && c >= 'A' && c <= 'F') {
                digit = static_cast<uint32_t>(c - 'A' + 10);
            } else {
                ok = false;
                break;
            }
            if (value > (0xFFFFFFFFull - digit) / base) {
                ok = false;
                break;
            }
            value = value * base + digit;
        }
        if (!ok || i != text.size()) {
            fprintf(stderr, "SPELUNK_GP9001_SPRITE_CLOCKS=%s: not an unsigned 32-bit decimal or 0x hex number\n", clocks);
            return 2;
        }
        const uint32_t budget = static_cast<uint32_t>(value);
        board->video.SetSpriteClockBudget(budget);
        board->video2.SetSpriteClockBudget(budget);
        spriteStats = true;
    }
    if (const char *stats = getenv("SPELUNK_GP9001_SPRITE_STATS")) {
        if (std::string(stats) == "1") {
            spriteStats = true;
        }
    }
    if (!LoadSet(romFolder, config, *board, error)) {
        fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    // (Batsugun's board and Dogyuun's have a second GP9001, mixed with the first)
    const std::string boardName = !board->boardName.empty() ? board->boardName
                                : config.count("board") ? config.at("board") : std::string();
    const bool twoChips = boardName == "batsugun" || boardName == "dogyuun";
    if (!programPath.empty()) {
        if (FILE *f = fopen(programPath.c_str(), "wb")) {
            fwrite(board->program.data(), 1, board->program.size(), f);
            fclose(f);
        }
        return 0;
    }
    const int rotate = atoi(config["rotate"].c_str());
    board->mode = cpuMode == "interpreter" ? M68K::Mode::Interpreter : cpuMode == "blocks" ? M68K::Mode::Blocks : cpuMode == "check" ? M68K::Mode::Check
                                                                                                                  : M68K::Mode::Native;
    board->cpu.recording = !entriesPath.empty();
    // The game's features, when asked for (none: the board alone, as the checks run it): --features name[=value],...
    std::vector<int> features(AllFeatures().size(), 0);
    const bool withGame = !featureList.empty() || !boxDumps.empty();
    for (size_t from = 0; !featureList.empty() && from <= featureList.size();) {
        const size_t comma = featureList.find(',', from);
        std::string name = featureList.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
        int value = 1;
        if (const size_t equals = name.find('='); equals != std::string::npos) {
            value = atoi(name.c_str() + equals + 1);
            name.resize(equals);
        }
        if (const size_t at = FeatureIndex(name); at < features.size()) {
            if (!FeatureTakes(at, value)) {
                return 2;
            }
            features[at] = value;
        } else {
            fprintf(stderr, "no feature %s\n", name.c_str());
            return 2;
        }
        if (comma == std::string::npos) {
            break;
        }
        from = comma + 1;
    }
    if (withGame && ThisGame().start) {
        ThisGame().start(*board);
    }
    board->z80.z80Mode = z80Mode == "interpreter" ? Z80::Mode::Interpreter : Z80::Mode::Native;
    board->z80.z80.recording = !z80EntriesPath.empty();
    if (const char *watch = getenv("SPELUNK_WATCH")) {
        unsigned lo = 0, hi = 0;
        if (sscanf(watch, "%x-%x", &lo, &hi) == 2) {
            board->cpu.watchLow = lo;
            board->cpu.watchHigh = hi;
        }
    }
    if (!dipsGiven.empty()) {
        unsigned d0 = 0, d1 = 0, d2 = 0;
        if (sscanf(dipsGiven.c_str(), "%x:%x:%x", &d0, &d1, &d2) == 3) {
            board->dips[0] = static_cast<uint16_t>(d0);
            board->dips[1] = static_cast<uint16_t>(d1);
            board->dips[2] = static_cast<uint16_t>(d2);
        }
    }
    board->cpu.keepHistory = getenv("SPELUNK_PC_HISTORY") != nullptr;
    board->cpu.noteWrites = !ramLog.empty();
    board->cpu.spinAt = spinAt;
    // SPELUNK_TRACE_AT=50E62,5101A (with --cpu blocks: the places need not be ones the translated code stops by at):
    // a line on stdout each time the game's code comes to one of the places, with the frame, the registers and the
    // sixteen longs on top of the stack
    if (const char *places = getenv("SPELUNK_TRACE_AT")) {
        static Toaplan2 *traced;
        traced = board.get();
        for (const char *at = places; *at;) {
            char *end = nullptr;
            const uint32_t address = static_cast<uint32_t>(strtoul(at, &end, 16));
            AddHook(address, "trace", [](M68K &c) {
                // (SPELUNK_TRACE_FRAMES=file: only in the frames the file lists, one a line)
                static const std::set<uint64_t> frames = [] {
                    std::set<uint64_t> list;
                    if (const char *path = getenv("SPELUNK_TRACE_FRAMES")) {
                        if (FILE *in = fopen(path, "r")) {
                            unsigned long long f = 0;
                            while (fscanf(in, "%llu", &f) == 1) {
                                list.insert(f);
                            }
                            fclose(in);
                        }
                    }
                    return list;
                }();
                if (!frames.empty() && !frames.count(traced->frame)) {
                    return false;
                }
                printf("%llu %06X", static_cast<unsigned long long>(traced->frame), c.pc);
                for (uint32_t r : c.d) {
                    printf(" %08X", r);
                }
                for (uint32_t r : c.a) {
                    printf(" %08X", r);
                }
                for (uint32_t i = 0; i < 16; i++) {
                    printf(" %08X", native::R32(c, c.a[7] + i * 4));
                }
                // (and, for the games whose objects are a5 and a6: the longs at a5 + 4, a5 + 0xC, a6, a6 + 6, where those
                // are in RAM; then the longs at SPELUNK_TRACE_MEM's places)
                for (uint32_t at : {c.a[5] + 4, c.a[5] + 0xC, c.a[6], c.a[6] + 6}) {
                    printf(" %08X", (at & 0xFFFFFF) - c.ramBase < c.ramSize - 4 ? native::R32(c, at) : 0);
                }
                if (const char *mem = getenv("SPELUNK_TRACE_MEM")) {
                    for (const char *m = mem; *m;) {
                        char *end = nullptr;
                        printf(" %08X", native::R32(c, static_cast<uint32_t>(strtoul(m, &end, 16))));
                        m = *end ? end + 1 : end;
                    }
                }
                // (SPELUNK_TRACE_OBJECT=1: after " #", the 0x40 bytes of a5's record and the 0x20 of a6's, in longs, where
                // those are in RAM: a game's object as its task and its body)
                if (getenv("SPELUNK_TRACE_OBJECT")) {
                    printf(" #");
                    for (auto [base, longs] : {std::pair{c.a[5], 16u}, std::pair{c.a[6], 8u}}) {
                        for (uint32_t i = 0; i < longs; i++) {
                            const uint32_t at = base + i * 4;
                            printf(" %08X", (at & 0xFFFFFF) - c.ramBase < c.ramSize - 4 ? native::R32(c, at) : 0);
                        }
                    }
                }
                // (SPELUNK_TRACE_SPRITES=101216: the long there is where the frame's next sprite goes; after " |", the
                // 16-byte entries written since the frame's last traced line, five words of each; with
                // SPELUNK_TRACE_PALETTE=C00000:512 (the palette's place, and the bytes from one sprite colour's entries to the
                // next's) each is followed by its colour's first 16 entries)
                if (const char *where = getenv("SPELUNK_TRACE_SPRITES")) {
                    static uint64_t frame = ~0ull;
                    static uint32_t before = 0;
                    const uint32_t now = native::R32(c, static_cast<uint32_t>(strtoul(where, nullptr, 16)));
                    printf(" |");
                    if (frame == traced->frame && now > before && now - before < 0x4000) {
                        for (uint32_t at = before; at < now; at += 16) {
                            for (uint32_t w = 0; w < 5; w++) {
                                printf(" %04X", native::R16(c, at + w * 2));
                            }
                            if (const char *palette = getenv("SPELUNK_TRACE_PALETTE")) {
                                char *end = nullptr;
                                const uint32_t base = static_cast<uint32_t>(strtoul(palette, &end, 16));
                                const uint32_t step = *end ? static_cast<uint32_t>(strtoul(end + 1, nullptr, 0)) : 512;
                                const uint32_t colour = (native::R16(c, at) >> 8) & 0x3F;
                                for (uint32_t w = 0; w < 16; w++) {
                                    printf(" %04X", native::R16(c, base + colour * step + w * 2));
                                }
                            }
                        }
                    }
                    frame = traced->frame;
                    before = now;
                }
                printf("\n");
                return false;
            });
            at = *end ? end + 1 : end;
        }
    }
    if (!loadState.empty()) {
        std::vector<uint8_t> data;
        if (!ReadWholeFile(loadState, data) || !UnpackState(data)) {
            fprintf(stderr, "cannot read %s\n", loadState.c_str());
            return 1;
        }
        Archive ar(data, false);
        board->Serialize(ar);
        if (!ar.Ok()) {
            fprintf(stderr, "%s is not a state of this game and build\n", loadState.c_str());
            return 1;
        }
    }

    FILE *hashes = hashLog.empty() ? nullptr : fopen(hashLog.c_str(), "w");
    FILE *frameOut = frameLog.empty() ? nullptr : fopen(frameLog.c_str(), "w");
    FILE *ramOut = ramLog.empty() ? nullptr : fopen(ramLog.c_str(), "wb");
    uint64_t spinsBefore = 0;
    std::vector<uint32_t> picture(Gp9001::kWidth * Gp9001::kHeight);
    FrameDump frameDump; // (SPELUNK_FRAME_DUMP: every frame, small and grey; port/frame_dump.h)
    const auto began = std::chrono::steady_clock::now();
    const uint64_t first = board->frame;
    uint64_t random = autoSeed * 0x9E3779B97F4A7C15ull + 0x1234567;
    uint32_t autoStick = 0, autoLeft = 0;
    while (board->frame < frames) {
        const uint64_t f = board->frame;
        board->inputs[0] = board->inputs[1] = board->system = 0;
        for (const Held &h : held) {
            if (f >= h.from && f < h.from + h.count) {
                (h.player < 0 ? board->system : board->inputs[h.player]) |= h.bits;
            }
        }
        if (autoPlay && f >= autoFrom) {
            // (a coin and a start now and then; the stick held a while each way; the shot mostly held, a bomb seldom)
            auto roll = [&]() {
                random ^= random << 13;
                random ^= random >> 7;
                random ^= random << 17;
                return random;
            };
            if (autoLeft-- == 0) {
                static constexpr uint32_t kWays[] = {0, kInUp, kInDown, kInLeft, kInRight, kInUp | kInLeft, kInUp | kInRight, kInDown | kInLeft, kInDown | kInRight};
                autoStick = kWays[roll() % 9];
                autoLeft = 5 + roll() % 40;
            }
            board->inputs[0] |= autoStick | (roll() % 8 ? kInButton1 : 0) | (roll() % 600 == 0 ? kInButton2 : 0) | (roll() % 5 == 0 ? kInButton3 : 0);
            const uint64_t phase = (f - autoFrom) % 240;
            board->system |= phase < 6 ? kSysCoin1 : 0;
            board->system |= phase >= 30 && phase < 34 ? kSysStart1 : 0;
        }
        for (const Poke &poke : pokes) {
            if (poke.once ? f == poke.from : f >= poke.from) {
                for (uint32_t i = 0; i < poke.bytes; i++) {
                    board->ram[(poke.address + i) & 0xFFFF] = static_cast<uint8_t>(poke.value >> ((poke.bytes - 1 - i) * 8));
                }
            }
        }
        if (withGame) {
            // (a game run unseen to where a mode begins: the controls are the game's, as in the game program)
            if (const int bits = ThisGame().unseen ? ThisGame().unseen(*board, features) : -1; bits >= 0) {
                board->inputs[0] = static_cast<uint32_t>(bits);
                board->inputs[1] = board->system = 0;
            }
            if (ThisGame().beforeFrame) {
                ThisGame().beforeFrame(*board, features);
            }
        }
        static unsigned long long traceFrom = 0, traceTo = 0;
        static FILE *traceOut = [] {
            const char *v = getenv("SPELUNK_CYCLE_TRACE");
            char path[1024] = {};
            return v && sscanf(v, "%llu-%llu:%1023s", &traceFrom, &traceTo, path) == 3 ? fopen(path, "w") : nullptr;
        }();
        if (traceOut) {
            board->cpu.cycleTrace = f >= traceFrom && f <= traceTo ? traceOut : nullptr;
            board->cpu.traceWrites = getenv("SPELUNK_CYCLE_TRACE_WRITES") != nullptr;
            if (board->cpu.cycleTrace) {
                fprintf(traceOut, "frame %llu %llu\n", static_cast<unsigned long long>(f), static_cast<unsigned long long>(board->cpu.cycles));
            }
        }
        board->RunFrame();
        const uint64_t done = board->frame;
        if (spriteStats) {
            auto printChip = [&](const Gp9001 &chip, const char *second) {
                fprintf(stderr,
                        "frame %llu%s sprites %u truncated %u not_started %u pieces_dropped %u sprite_clocks %u/%u\n",
                        static_cast<unsigned long long>(done), second, static_cast<unsigned>(chip.spritesDrawn),
                        static_cast<unsigned>(chip.spritesTruncated), static_cast<unsigned>(chip.spritesNotStarted),
                        static_cast<unsigned>(chip.spritePiecesDropped), static_cast<unsigned>(chip.spriteClocksUsed),
                        static_cast<unsigned>(chip.SpriteClockBudget()));
            };
            printChip(board->video, "");
            if (twoChips) {
                printChip(board->video2, " chip2");
            }
        }
        if (withGame && ThisGame().afterFrame) {
            ThisGame().afterFrame(*board, features);
        }
        if (const auto it = boxDumps.find(done); it != boxDumps.end() && ThisGame().hitBoxes) {
            std::vector<HitBox> boxes;
            ThisGame().hitBoxes(*board, boxes);
            if (FILE *out = fopen(it->second.c_str(), "w")) {
                for (const HitBox &b : boxes) {
                    fprintf(out, "%d %.3f %.3f %.3f %.3f\n", static_cast<int>(b.kind), b.x0, b.y0, b.x1, b.y1);
                }
                fclose(out);
            }
        }
        if (!wavPath.empty()) {
            wav.insert(wav.end(), board->SoundOut().begin(), board->SoundOut().end());
        }
        board->SoundOut().clear();
        if (frameOut) {
            // (a line a frame: the frame, 1 if the game had a new picture ready, the idle loop's spins)
            fprintf(frameOut, "%llu %u %llu\n", static_cast<unsigned long long>(done),
                    board->spritesWritten ? 1u : 0u,
                    static_cast<unsigned long long>(board->cpu.spins - spinsBefore));
            spinsBefore = board->cpu.spins;
        }
        if (ramOut) {
            // (as the bus had it at the blank: an instruction it fell inside has not made its late writes yet)
            const std::vector<uint8_t> ram = board->cpu.RamAt(done * board->FrameCycles());
            fwrite(ram.data(), 1, ram.size(), ramOut);
        }
        if (hashes) {
            fprintf(hashes, "%llu %016llx\n", static_cast<unsigned long long>(done), static_cast<unsigned long long>(board->StateHash()));
        }
        if (frameDump.on()) {
            board->Picture(picture.data());
            int w = Gp9001::kWidth, h = Gp9001::kHeight;
            const std::vector<uint32_t> out = Turned(picture.data(), w, h, rotate, w, h);
            frameDump.Write(out.data(), w, h);
        }
        if (const auto it = shots.find(done); it != shots.end()) {
            board->Picture(picture.data());
            int w = Gp9001::kWidth, h = Gp9001::kHeight;
            const std::vector<uint32_t> out = Turned(picture.data(), w, h, rawShots ? 0 : rotate, w, h);
            WritePng(it->second.c_str(), out.data(), w, h);
        }
        if (const auto it = dumps.find(done); it != dumps.end()) {
            if (FILE *out = fopen(it->second.c_str(), "wb")) {
                fwrite(board->ram.data(), 1, board->ram.size(), out);
                fclose(out);
            }
            // (and the video chip's memory beside it, its words high byte first)
            if (FILE *out = fopen((it->second + ".vram").c_str(), "wb")) {
                for (uint16_t w : board->video.vram) {
                    const uint8_t two[2] = {static_cast<uint8_t>(w >> 8), static_cast<uint8_t>(w)};
                    fwrite(two, 1, 2, out);
                }
                fclose(out);
            }
        }
        if (const auto it = z80Dumps.find(done); it != z80Dumps.end()) {
            std::vector<uint8_t> image;
            board->z80.Image(image);
            if (FILE *out = fopen(it->second.c_str(), "wb")) {
                fwrite(image.data(), 1, image.size(), out);
                fclose(out);
            }
        }
        if (const auto it = saveStates.find(done); it != saveStates.end()) {
            std::vector<uint8_t> data, packed;
            Archive ar(data, true);
            board->Serialize(ar);
            if (PackState(data, packed)) {
                if (FILE *out = fopen(it->second.c_str(), "wb")) {
                    fwrite(packed.data(), 1, packed.size(), out);
                    fclose(out);
                }
            }
        }
    }
    if (hashes) {
        fclose(hashes);
    }
    if (frameOut) {
        fclose(frameOut);
    }
    if (ramOut) {
        fclose(ramOut);
    }
    if (!wavPath.empty()) {
        if (FILE *f = fopen(wavPath.c_str(), "wb")) {
            const uint32_t rate = CaveZ80::sampleRate, bytes = static_cast<uint32_t>(wav.size() * 2), riff = 36 + bytes, fmt = 16, byteRate = rate * 2;
            const uint16_t pcm = 1, channels = 1, align = 2, bits = 16;
            fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f);
            fwrite(&pcm, 2, 1, f); fwrite(&channels, 2, 1, f); fwrite(&rate, 4, 1, f); fwrite(&byteRate, 4, 1, f);
            fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
            fwrite(wav.data(), 2, wav.size(), f);
            fclose(f);
        }
        long long peak = 0, nonzero = 0;
        for (int16_t v : wav) { peak = std::max<long long>(peak, v < 0 ? -v : v); nonzero += v != 0; }
        fprintf(stderr, "sound: %zu samples at %u Hz, peak %lld, %lld not silent\n", wav.size(), CaveZ80::sampleRate, peak, nonzero);
    }
    {
        const Z80 &z80 = board->z80.z80;
        fprintf(stderr, "z80: pc %04X, %llu cycles; %llu commands from the 68000, %llu answers; %llu writes to the FM chip (its loudest sample %d), %llu to the OKIs (%d)\n",
                z80.pc, static_cast<unsigned long long>(z80.cycles), static_cast<unsigned long long>(board->z80.commands),
                static_cast<unsigned long long>(board->z80.answers), static_cast<unsigned long long>(board->z80.fmWrites), board->z80.fmPeak,
                static_cast<unsigned long long>(board->z80.okiWrites), board->z80.okiPeak);
        const uint64_t native = z80.nativeCycles, interpreted = z80.interpretedCycles;
        fprintf(stderr, "z80 code: %s; %llu cycles run translated, %llu interpreted (%.3f%% interpreted)%s\n",
                !HasZ80Code() ? "none translated" : z80.codeDiffers ? "translated, but not what the ROM holds" : "translated, the ROM holds it",
                static_cast<unsigned long long>(native), static_cast<unsigned long long>(interpreted),
                native + interpreted ? 100.0 * interpreted / (native + interpreted) : 0.0, z80Mode == "interpreter" ? " (--z80 interpreter)" : "");
    }
    if (!z80EntriesPath.empty()) {
        std::set<uint32_t> entries(board->z80.z80.newEntries.begin(), board->z80.z80.newEntries.end());
        if (FILE *in = fopen(z80EntriesPath.c_str(), "r")) {
            char line[64];
            while (fgets(line, sizeof line, in)) {
                if (line[0] != '#' && line[0] != '\n') {
                    entries.insert(static_cast<uint32_t>(strtoul(line, nullptr, 16)));
                }
            }
            fclose(in);
        }
        if (FILE *out = fopen(z80EntriesPath.c_str(), "w")) {
            fprintf(out, "# Places the Z80's code was seen to reach in ways the translator cannot follow\n");
            for (uint32_t e : entries) {
                fprintf(out, "%04X\n", e);
            }
            fclose(out);
        }
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    const uint64_t ran = board->frame - first;
    fprintf(stderr, "%llu frames in %.2f s (%.0f fps); %u with a new sprite list; pc %06X; %llu instructions interpreted; %llu blocks checked (%llu not comparable)\n",
            static_cast<unsigned long long>(ran), seconds, seconds > 0 ? ran / seconds : 0.0, board->pictures, board->cpu.pc,
            static_cast<unsigned long long>(board->cpu.interpreted), static_cast<unsigned long long>(BlocksChecked()),
            static_cast<unsigned long long>(BlocksUnsure()));
    if (!entriesPath.empty()) {
        // (added to what the file has)
        std::set<uint32_t> entries(board->cpu.newEntries.begin(), board->cpu.newEntries.end());
        if (FILE *in = fopen(entriesPath.c_str(), "r")) {
            char line[64];
            while (fgets(line, sizeof line, in)) {
                if (line[0] != '#' && line[0] != '\n') {
                    entries.insert(static_cast<uint32_t>(strtoul(line, nullptr, 16)));
                }
            }
            fclose(in);
        }
        if (FILE *out = fopen(entriesPath.c_str(), "w")) {
            fprintf(out, "# Places the game's code was seen to reach in ways the translator cannot follow\n");
            for (uint32_t e : entries) {
                fprintf(out, "%06X\n", e);
            }
            fclose(out);
        }
    }
    return 0;
}

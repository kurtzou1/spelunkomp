// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Seibu's V30 boards (machine/seibuv30.h, machine/seibucop.h) with no window: runs a game for a number of frames with scripted input, and writes
// screenshots, RAM dumps, per-frame hashes and its sound.
//
//   --game games/<id>/game.cfg   --roms FOLDER   --frames N
//   --shot FRAME:file.png   (--raw-shots: as the board draws it, 256 x 224 or 320 x 240)
//   --ram-log FILE[:EVERY]   the work RAM after every frame (or every EVERY), one after another
//   --dump-ram FRAME:file   --dump-sound-ram FRAME:file (the Z80's)   --hash-log FILE   --wav FILE
//   --auto SEED[:FROM]   made-up play from frame FROM: a coin and Start now and then, the stick about, the shot mostly held
//   --press FRAME:COUNT:BITS[:PLAYER]   --system FRAME:COUNT:BITS   --poke FROM:ADDRESS:VALUE[:BYTES]
//   --dips VALUE   the DIP switches as the port reads them (hex: SW2 in the high byte; game.cfg's dips otherwise)
//   --features NAME[=VALUE],...   the game's features on (runtime/game.h)   --boxes   its hit boxes drawn on the shots and printed
//   --peek ADDR:BYTES,...   those values of RAM (low byte first) after each frame, with --boxes the frame's boxes
//   --trace-pc N   the two CPUs' program counters each N frames
//   --dump-program FILE   the main CPU's program, unscrambled, and the sub CPU's after it (for a disassembler)
//   --load-program FILE   such a file in place of the set's program   --controls-log FILE   what the board reads each frame, in
//                   hex (both for tools/reference)   --random-by-frame   the COP's random numbers are the frame's
//   --state-out FILE   the board's state at the end
//   --scores FILE   the rankings kept, as the saves folder keeps them (scores.bin, runtime/score_table.h): put back where
//                   the file is there, written as the game makes new ones
//   environment SPELUNK_BREAK=PC,... and SPELUNK_BREAK_SUB (hex)   prints a CPU's registers each time it is there
//   environment SPELUNK_WATCH=LO-HI (hex, RAM addresses)   prints each write there with the frame, the CPU, its pc and the value
#include "../machine/board.h"
#include "../runtime/game.h"
#include "../runtime/romset.h"
#include "../runtime/score_table.h"
#include "png_write.h"

#include <algorithm>
#include <chrono>
#include "../runtime/state.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace spelunk;

namespace {
struct Held {
    uint64_t from, count;
    uint32_t bits;
    int player; // (-1: the system switches)
};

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

void WriteWav(const std::string &path, const std::vector<int16_t> &samples, uint32_t rate) {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) {
        return;
    }
    const uint32_t bytes = static_cast<uint32_t>(samples.size() * 2);
    auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f);
    u32(36 + bytes);
    fwrite("WAVEfmt ", 1, 8, f);
    u32(16);
    u16(1);
    u16(1);
    u32(rate);
    u32(rate * 2);
    u16(2);
    u16(16);
    fwrite("data", 1, 4, f);
    u32(bytes);
    fwrite(samples.data(), 2, samples.size(), f);
    fclose(f);
}

void WriteFileBytes(const std::string &path, const uint8_t *data, size_t size) {
    if (FILE *f = fopen(path.c_str(), "wb")) {
        fwrite(data, 1, size, f);
        fclose(f);
    }
}
} // namespace

// (the board with the COP has one CPU)
static V30 &SubOf(Board &board) {
#ifdef SPELUNK_SEIBUCOP
    return board.cpu;
#else
    return board.sub;
#endif
}

int main(int argc, char **argv) {
    std::string configPath, romFolder = "rom", hashLog, wavPath, dipList;
    uint64_t frames = 600, tracePc = 0;
    bool autoPlay = false;
    uint64_t ramEvery = 1;
    uint64_t autoSeed = 1, autoFrom = 0, autoLeft = 0;
    uint32_t autoStick = 0;
    std::string stateOut, programOut, programIn, ramLog, scoresPath, controlsLog;
    bool rawShots = false, randomByFrame = false;
    std::map<uint64_t, std::string> shots, dumps, soundDumps;
    std::vector<Held> held;
    struct Poke {
        uint64_t from;
        uint32_t address, value, bytes;
    };
    std::vector<Poke> pokes;
    std::string featureList;
    bool boxesShown = false;
    std::vector<std::pair<uint32_t, uint32_t>> peeks;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        auto frameAnd = [&](std::map<uint64_t, std::string> &into) {
            const std::string v = next();
            const size_t colon = v.find(':');
            into[strtoull(v.substr(0, colon).c_str(), nullptr, 0)] = v.substr(colon + 1);
        };
        if (a == "--game") {
            configPath = next();
        } else if (a == "--roms") {
            romFolder = next();
        } else if (a == "--frames") {
            frames = strtoull(next().c_str(), nullptr, 0);
        } else if (a == "--shot") {
            frameAnd(shots);
        } else if (a == "--raw-shots") {
            rawShots = true;
        } else if (a == "--dump-ram") {
            frameAnd(dumps);
        } else if (a == "--dump-sound-ram") {
            frameAnd(soundDumps);
        } else if (a == "--hash-log") {
            hashLog = next();
        } else if (a == "--wav") {
            wavPath = next();
        } else if (a == "--auto") {
            const std::string v = next();
            autoPlay = true;
            autoSeed = strtoull(v.c_str(), nullptr, 0) | 1;
            if (const size_t colon = v.find(':'); colon != std::string::npos) {
                autoFrom = strtoull(v.c_str() + colon + 1, nullptr, 0);
            }
        } else if (a == "--ram-log") {
            ramLog = next();
            if (const size_t colon = ramLog.rfind(':'); colon != std::string::npos && colon > 1) {
                ramEvery = strtoull(ramLog.c_str() + colon + 1, nullptr, 0);
                ramLog.resize(colon);
            }
        } else if (a == "--dips") {
            dipList = next();
        } else if (a == "--dump-program") {
            programOut = next();
        } else if (a == "--state-out") {
            stateOut = next();
        } else if (a == "--load-program") {
            programIn = next();
        } else if (a == "--random-by-frame") {
            randomByFrame = true;
        } else if (a == "--controls-log") {
            controlsLog = next();
        } else if (a == "--scores") {
            scoresPath = next();
        } else if (a == "--features") {
            featureList = next();
        } else if (a == "--boxes") {
            boxesShown = true;
        } else if (a == "--peek") {
            for (std::string v = next(); !v.empty();) {
                unsigned address = 0, bytes = 1;
                sscanf(v.c_str(), "%x:%u", &address, &bytes);
                peeks.push_back({address, bytes});
                const size_t comma = v.find(',');
                v = comma == std::string::npos ? std::string() : v.substr(comma + 1);
            }
        } else if (a == "--trace-pc") {
            tracePc = strtoull(next().c_str(), nullptr, 0);
        } else if (a == "--poke") {
            const std::string v = next();
            Poke poke{0, 0, 0, 1};
            char *end = nullptr;
            poke.from = strtoull(v.c_str(), &end, 0);
            poke.address = static_cast<uint32_t>(strtoul(*end ? end + 1 : end, &end, 0));
            poke.value = static_cast<uint32_t>(strtoul(*end ? end + 1 : end, &end, 0));
            if (*end) {
                poke.bytes = static_cast<uint32_t>(strtoul(end + 1, nullptr, 0));
            }
            pokes.push_back(poke);
        } else if (a == "--press" || a == "--system") {
            const std::string v = next();
            unsigned long long from = 0, count = 1;
            unsigned bits = 0;
            int player = 1;
            if (sscanf(v.c_str(), "%llu:%llu:%i:%d", &from, &count, &bits, &player) < 3) {
                fprintf(stderr, "%s wants FRAME:COUNT:BITS\n", a.c_str());
                return 2;
            }
            held.push_back({from, count, bits, a == "--system" ? -1 : (player == 2 ? 1 : 0)});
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
    auto board = std::make_unique<Board>();
    if (const char *watch = getenv("SPELUNK_WATCH")) {
        board->watchLo = static_cast<uint32_t>(strtoul(watch, nullptr, 16));
        const char *dash = strchr(watch, '-');
        board->watchHi = dash ? static_cast<uint32_t>(strtoul(dash + 1, nullptr, 16)) : board->watchLo;
    }
    if (!LoadSet(romFolder, config, *board, error)) {
        fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    if (!dipList.empty()) {
        board->dips[0] = static_cast<uint16_t>(strtoul(dipList.c_str(), nullptr, 16));
    }
    // (--load-program FILE: the program as --dump-program writes it, in place of the set's: the same patched one can be given to
    // tools/reference/raiden and raiden2)
    if (!programIn.empty()) {
        std::vector<uint8_t> all;
        if (FILE *in = fopen(programIn.c_str(), "rb")) {
            for (int c = fgetc(in); c != EOF; c = fgetc(in)) {
                all.push_back(static_cast<uint8_t>(c));
            }
            fclose(in);
        }
        size_t size = board->program.size();
#ifndef SPELUNK_SEIBUCOP
        size += board->subProgram.size();
#endif
        if (all.size() != size) {
            fprintf(stderr, "%s is not this board's program\n", programIn.c_str());
            return 1;
        }
        std::copy_n(all.begin(), board->program.size(), board->program.begin());
#ifndef SPELUNK_SEIBUCOP
        std::copy(all.begin() + static_cast<std::ptrdiff_t>(board->program.size()), all.end(), board->subProgram.begin());
#endif
        board->Reset();
    }
#ifdef SPELUNK_SEIBUCOP
    board->randomByFrame = randomByFrame;
#endif
    // (--controls-log FILE: what the board reads each frame, for the same)
    FILE *controls = controlsLog.empty() ? nullptr : fopen(controlsLog.c_str(), "w");
    if (!programOut.empty()) {
        std::vector<uint8_t> both = board->program;
        #ifndef SPELUNK_SEIBUCOP
        both.insert(both.end(), board->subProgram.begin(), board->subProgram.end());
#endif
        WriteFileBytes(programOut, both.data(), both.size());
    }
    const bool withGame = !featureList.empty() || boxesShown;
    std::vector<int> features;
    if (withGame) {
        features.assign(AllFeatures().size(), 0);
        for (size_t from = 0; from < featureList.size();) {
            const size_t comma = std::min(featureList.find(',', from), featureList.size());
            std::string name = featureList.substr(from, comma - from);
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
            from = comma + 1;
        }
        if (ThisGame().start) {
            ThisGame().start(*board);
        }
    }
    // (SPELUNK_BREAK=PC,... (SPELUNK_BREAK_SUB: the sub CPU's): the registers printed each time the CPU is at one)
    for (const char *name : {"SPELUNK_BREAK", "SPELUNK_BREAK_SUB"}) {
        const char *list = getenv(name);
        for (const char *p = list ? list : ""; *p;) {
            char *end = nullptr;
            const uint32_t pc = static_cast<uint32_t>(strtoul(p, &end, 16));
            V30 &which = strcmp(name, "SPELUNK_BREAK") ? SubOf(*board) : board->cpu;
            which.SetHook(pc, [](V30 &cpu, void *context) {
                const Board &b = *static_cast<const Board *>(context);
                const uint32_t stack = (cpu.Seg(V30::SS) * 16u + cpu.Reg(V30::SP)) + (&cpu != &b.cpu ? 0x10000 : 0);
                fprintf(stderr, "break frame %llu clock %llu pc %05X ret %02X%02X", static_cast<unsigned long long>(b.frame),
                        static_cast<unsigned long long>(cpu.cycles),
                        (cpu.Seg(V30::PS) * 16u + cpu.Ip()) & 0xFFFFF, b.ram[(stack + 1) & 0xFFFF], b.ram[stack & 0xFFFF]);
                static const char *const kNames[] = {"aw", "cw", "dw", "bw", "sp", "bp", "ix", "iy"};
                for (int r = 0; r < 8; r++) {
                    fprintf(stderr, " %s=%04X", kNames[r], cpu.Reg(r));
                }
                fprintf(stderr, " ds1=%04X ds0=%04X\n", cpu.Seg(V30::DS1), cpu.Seg(V30::DS0));
            }, board.get());
            p = *end ? end + 1 : end;
        }
    }
    ScoreTable scores;
    if (!scoresPath.empty()) {
        if (!scores.Declare(config["score_table"], config["score_high"]) || !scores.Any()) {
            fprintf(stderr, "game.cfg has no score_table that can be read\n");
            return 2;
        }
        std::vector<uint8_t> kept;
        if (FILE *in = fopen(scoresPath.c_str(), "rb")) {
            for (int c = fgetc(in); c != EOF; c = fgetc(in)) {
                kept.push_back(static_cast<uint8_t>(c));
            }
            fclose(in);
            if (!scores.Read(kept)) {
                fprintf(stderr, "%s is not this game's score table\n", scoresPath.c_str());
                return 2;
            }
        }
    }
    const int rotate = atoi(config["rotate"].c_str());
    FILE *hashes = hashLog.empty() ? nullptr : fopen(hashLog.c_str(), "w");
    FILE *ramFile = ramLog.empty() ? nullptr : fopen(ramLog.c_str(), "wb");
    std::vector<int16_t> wav;
    const auto begun = std::chrono::steady_clock::now();
    for (uint64_t f = 0; f < frames; f++) {
        board->inputs[0] = board->inputs[1] = board->system = 0;
        for (const Held &h : held) {
            if (f >= h.from && f < h.from + h.count) {
                (h.player < 0 ? board->system : board->inputs[h.player]) |= h.bits;
            }
        }
        if (autoPlay && f >= autoFrom) {
            auto roll = [&]() {
                autoSeed ^= autoSeed << 13;
                autoSeed ^= autoSeed >> 7;
                autoSeed ^= autoSeed << 17;
                return autoSeed;
            };
            if (autoLeft-- == 0) {
                static constexpr uint32_t kWays[] = {0, kInUp, kInDown, kInLeft, kInRight, kInUp | kInLeft, kInUp | kInRight, kInDown | kInLeft, kInDown | kInRight};
                autoStick = kWays[roll() % 9];
                autoLeft = 5 + roll() % 40;
            }
            board->inputs[0] |= autoStick | (roll() % 8 ? kInButton1 : 0) | (roll() % 600 == 0 ? kInButton2 : 0);
            const uint64_t phase = (f - autoFrom) % 240;
            board->system |= phase < 6 ? kSysCoin1 : 0;
            board->system |= phase >= 30 && phase < 34 ? kSysStart1 : 0;
        }
        for (const Poke &p : pokes) {
            if (f >= p.from) {
                for (uint32_t b = 0; b < p.bytes; b++) {
                    board->ram[(p.address + b) & (board->ram.size() - 1)] = static_cast<uint8_t>(p.value >> ((p.bytes - 1 - b) * 8));
                }
            }
        }
        if (withGame) {
            const int bits = ThisGame().unseen ? ThisGame().unseen(*board, features) : -1;
            if (bits >= 0) {
                board->inputs[0] = static_cast<uint32_t>(bits) & 0xFFFFu;
                board->inputs[1] = 0;
                board->system = (bits & kUnseenStart ? kSysStart1 : 0u) | (bits & kUnseenCoin ? kSysCoin1 : 0u);
            }
            if (ThisGame().beforeFrame) {
                ThisGame().beforeFrame(*board, features);
            }
        }
        if (controls) {
            auto held = [&](int player) {
                const uint32_t in = board->inputs[player];
                uint32_t bits = (in & kInUp ? 0x01u : 0) | (in & kInDown ? 0x02u : 0) | (in & kInLeft ? 0x04u : 0) | (in & kInRight ? 0x08u : 0) |
                                (in & kInButton1 ? 0x10u : 0) | (in & kInButton2 ? 0x20u : 0);
#ifdef SPELUNK_SEIBUCOP
                bits |= board->dx && in & kInButton3 ? 0x40u : 0;
#else
                bits |= board->system & (player ? kSysStart2 : kSysStart1) ? 0x80u : 0;
#endif
                return 0xFFu & ~bits;
            };
            fprintf(controls, "%02X %02X %X %04X", held(0), held(1),
                    (board->system & kSysCoin1 ? 1u : 0) | (board->system & kSysCoin2 ? 2u : 0) | (board->system & kSysService ? 4u : 0),
                    static_cast<unsigned>(board->dips[0] & ~board->dipsOn[0]));
#ifdef SPELUNK_SEIBUCOP
            fprintf(controls, " %04X", 0xFFFFu & ~((board->system & kSysStart1 ? 1u : 0) | (board->system & kSysStart2 ? 2u : 0) | (board->system & kSysService ? 8u : 0)));
#endif
            fprintf(controls, "\n");
        }
        if (scores.Any()) {
            scores.BeforeFrame(board->ram.data(), 0);
        }
        board->RunFrame();
        if (scores.Any() && scores.Look(board->ram.data(), 0)) {
            const std::vector<uint8_t> data = scores.File();
            WriteFileBytes(scoresPath, data.data(), data.size());
        }
        if (withGame && ThisGame().afterFrame) {
            ThisGame().afterFrame(*board, features);
        }
        if (!peeks.empty()) {
            printf("peek %llu", static_cast<unsigned long long>(f));
            for (const auto &[address, bytes] : peeks) {
                uint32_t value = 0;
                for (uint32_t b = 0; b < bytes; b++) {
                    value |= static_cast<uint32_t>(board->ram[(address + b) & (board->ram.size() - 1)]) << (8 * b);
                }
                printf(" %X", value);
            }
            printf("\n");
            if (boxesShown && ThisGame().hitBoxes) {
                std::vector<HitBox> boxes;
                ThisGame().hitBoxes(*board, boxes);
                for (const HitBox &b : boxes) {
                    printf("at %d %g %g %g %g\n", b.kind, b.x0, b.y0, b.x1, b.y1);
                }
            }
        }
        if (tracePc && f % tracePc == 0) {
            fprintf(stderr, "frame %llu main %05X at %llu, sub %05X at %llu\n", static_cast<unsigned long long>(f), board->cpu.Pc(),
                    static_cast<unsigned long long>(board->cpu.cycles), SubOf(*board).Pc(), static_cast<unsigned long long>(SubOf(*board).cycles));
        }
        if (!wavPath.empty()) {
            wav.insert(wav.end(), board->SoundOut().begin(), board->SoundOut().end());
        }
        board->SoundOut().clear();
        if (ramFile && f % (ramEvery ? ramEvery : 1) == 0) {
            fwrite(board->ram.data(), 1, board->ram.size(), ramFile);
        }
        if (hashes) {
            fprintf(hashes, "%llu %016llx\n", static_cast<unsigned long long>(f), static_cast<unsigned long long>(board->StateHash()));
        }
        if (auto it = shots.find(f); it != shots.end()) {
            std::vector<uint32_t> pixels(Board::kWidth * Board::kHeight);
            board->Picture(pixels.data());
            if (boxesShown && ThisGame().hitBoxes) {
                std::vector<HitBox> boxes;
                ThisGame().hitBoxes(*board, boxes);
                for (const HitBox &b : boxes) {
                    static const uint32_t kColours[HitBox::kKinds] = {0xFF00FF00u, 0xFF0000FFu, 0xFFFF00FFu, 0xFFFFFF00u, 0xFF00FFFFu, 0xFFFFFFFFu};
                    const int x0 = static_cast<int>(b.x0), y0 = static_cast<int>(b.y0);
                    const int x1 = std::max(x0 + 1, static_cast<int>(b.x1)), y1 = std::max(y0 + 1, static_cast<int>(b.y1));
                    for (int y = std::max(y0, 0); y < std::min(y1, static_cast<int>(Board::kHeight)); y++) {
                        for (int x = std::max(x0, 0); x < std::min(x1, static_cast<int>(Board::kWidth)); x++) {
                            if (y == y0 || y == y1 - 1 || x == x0 || x == x1 - 1) {
                                pixels[y * Board::kWidth + x] = kColours[b.kind];
                            }
                        }
                    }
                }
            }
            int w = Board::kWidth, h = Board::kHeight;
            if (!rawShots && rotate) {
                pixels = Turned(pixels.data(), Board::kWidth, Board::kHeight, rotate, w, h);
            }
            WritePng(it->second.c_str(), pixels.data(), w, h);
        }
        if (auto it = soundDumps.find(f); it != soundDumps.end()) {
            WriteFileBytes(it->second, board->sound.Ram().data(), board->sound.Ram().size());
        }
        if (auto it = dumps.find(f); it != dumps.end()) {
            WriteFileBytes(it->second, board->ram.data(), board->ram.size());
        }
    }
    if (hashes) {
        fclose(hashes);
    }
    if (controls) {
        fclose(controls);
    }
    if (ramFile) {
        fclose(ramFile);
    }
    if (!wavPath.empty()) {
        WriteWav(wavPath, wav, board->sound.SampleRate());
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count();
    if (!stateOut.empty()) {
        std::vector<uint8_t> state;
        Archive ar(state, true);
        board->Serialize(ar);
        if (FILE *f = fopen(stateOut.c_str(), "wb")) {
            fwrite(state.data(), 1, state.size(), f);
            fclose(f);
        }
    }
#ifdef SPELUNK_SEIBUCOP
    fprintf(stderr, "%u sprite lists, %u COP commands not known, %llu sound commands, the loudest sample %d\n", board->pictures,
            board->unknownCommands, static_cast<unsigned long long>(board->sound.commands), board->sound.peak);
#endif
    fprintf(stderr, "ran %llu frames in %.2f s (%.1f fps), pc %05X\n", static_cast<unsigned long long>(frames), seconds,
            seconds > 0 ? static_cast<double>(frames) / seconds : 0.0, board->cpu.Pc());
    return 0;
}

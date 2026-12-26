// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// A Seibu SPI board (machine/seibuspi.h) with no window: runs a game for a number of frames with scripted input, and
// writes screenshots, RAM dumps, per-frame hashes and its sound.
//
//   --game games/<id>/game.cfg   --roms FOLDER   --frames N
//   --shot FRAME:file.png   (--raw-shots: as the board draws it, 320 x 240)
//   --dump-ram FRAME:file   --hash-log FILE   --wav FILE
//   --press FRAME:COUNT:BITS[:PLAYER]   --system FRAME:COUNT:BITS   --poke FROM:ADDRESS:VALUE[:BYTES]
//   --jumper N   the board's JP1 as the Z80 reads it (3 update, 0 normal)
//   --flash-in FILE / --flash-out FILE   the sound chip's flash memory kept between runs (2 MB)
//   --nvram-in FILE / --nvram-out FILE   the DS2404's RAM kept between runs (512 bytes)
//   --features NAME[=VALUE],...   the game's features on (runtime/game.h)   --boxes   its hit boxes drawn on the shots and printed
//   --peek ADDR:BYTES,...   those values of RAM (low byte first) after each frame, with --boxes the frame's boxes
//   --trace-pc N   the 386's program counter each N frames
//   --dump-program FILE   the 2 MB program as the 386 sees it at 0x200000 (for a disassembler)
//   environment SPELUNK_WATCH=LO-HI (hex, RAM addresses)   prints each write there with the frame, the 386's eip and the value
#include "../machine/seibuspi.h"
#include "../runtime/game.h"
#include "../runtime/romset.h"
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
// A board whose RAM writes in a range are printed (SPELUNK_WATCH): for finding which code writes a game's variable
class WatchedBoard : public SeibuSpi {
public:
    uint32_t lo = 1, hi = 0;
    void Note(uint32_t address, uint32_t value, int bytes) {
        if (address <= hi && address + static_cast<uint32_t>(bytes) > lo) {
            fprintf(stderr, "write frame %llu eip %08X [%05X] = %0*X\n", static_cast<unsigned long long>(frame), cpu.Eip(), address,
                    bytes * 2, value);
        }
    }
    void Write8(uint32_t a, uint8_t v) override {
        Note(a, v, 1);
        SeibuSpi::Write8(a, v);
    }
    void Write16(uint32_t a, uint16_t v) override {
        Note(a, v, 2);
        SeibuSpi::Write16(a, v);
    }
    void Write32(uint32_t a, uint32_t v) override {
        Note(a, v, 4);
        SeibuSpi::Write32(a, v);
    }
};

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

bool ReadFileBytes(const std::string &path, std::vector<uint8_t> &out) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) {
        return false;
    }
    fseek(f, 0, SEEK_END);
    out.resize(static_cast<size_t>(ftell(f)));
    fseek(f, 0, SEEK_SET);
    const size_t got = fread(out.data(), 1, out.size(), f);
    fclose(f);
    return got == out.size();
}

void WriteFileBytes(const std::string &path, const uint8_t *data, size_t size) {
    if (FILE *f = fopen(path.c_str(), "wb")) {
        fwrite(data, 1, size, f);
        fclose(f);
    }
}
} // namespace

int main(int argc, char **argv) {
    std::string configPath, romFolder = "rom", hashLog, wavPath, flashIn, flashOut, nvramIn, nvramOut;
    uint64_t frames = 600, tracePc = 0;
    int jumper = -1;
    uint32_t layersOff = 0;
    std::string sheetPath, stateOut, programOut;
    int runFirst = 0;
    bool rawShots = false;
    std::map<uint64_t, std::string> shots, dumps;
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
        } else if (a == "--hash-log") {
            hashLog = next();
        } else if (a == "--wav") {
            wavPath = next();
        } else if (a == "--layers-off") {
            layersOff = static_cast<uint32_t>(strtoul(next().c_str(), nullptr, 16));
        } else if (a == "--sprite-sheet") {
            sheetPath = next(); // FILE:FIRST:ROWS
        } else if (a == "--dump-program") {
            programOut = next();
        } else if (a == "--state-out") {
            stateOut = next();
        } else if (a == "--run-first") {
            runFirst = atoi(next().c_str());
        } else if (a == "--jumper") {
            jumper = atoi(next().c_str());
        } else if (a == "--flash-in") {
            flashIn = next();
        } else if (a == "--flash-out") {
            flashOut = next();
        } else if (a == "--nvram-in") {
            nvramIn = next();
        } else if (a == "--nvram-out") {
            nvramOut = next();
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
    auto watched = std::make_unique<WatchedBoard>();
    if (const char *watch = getenv("SPELUNK_WATCH")) {
        watched->lo = static_cast<uint32_t>(strtoul(watch, nullptr, 16));
        const char *dash = strchr(watch, '-');
        watched->hi = dash ? static_cast<uint32_t>(strtoul(dash + 1, nullptr, 16)) : watched->lo;
    }
    std::unique_ptr<SeibuSpi> board = std::move(watched);
    if (!LoadSet(romFolder, config, *board, error)) {
        fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    if (!programOut.empty()) {
        WriteFileBytes(programOut, board->program.data(), board->program.size());
    }
    board->layersOff = layersOff;
    if (jumper >= 0) {
        board->sound.jumper = static_cast<uint8_t>(jumper);
    }
    std::vector<uint8_t> bytes;
    if (!flashIn.empty() && ReadFileBytes(flashIn, bytes)) {
        board->PutFlashImage(bytes);
    }
    // (no flash given, and the jumper not asked for: the first start's update is run unseen, as the program does)
    if (jumper < 0 && !board->sound.flashReady) {
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = board->EnsureFlash();
        fprintf(stderr, "sound flash update %s in %.1f s\n", ok ? "done" : "DID NOT FINISH",
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    if (!nvramIn.empty() && ReadFileBytes(nvramIn, bytes) && bytes.size() == SeibuSpi::kNvramSize) {
        std::copy(bytes.begin(), bytes.end(), board->Nvram());
    }
    if (runFirst > 0) {
        // (for checking that a board run, then reset, starts as a new one: this many frames, then the reset)
        for (int i = 0; i < runFirst; i++) {
            board->RunFrame();
        }
        const uint8_t j = board->sound.jumper;
        board->Reset();
        std::fill(board->Nvram(), board->Nvram() + SeibuSpi::kNvramSize, 0);
        board->sound.jumper = j;
    }
    if (!sheetPath.empty()) {
        const size_t c1 = sheetPath.find(':'), c2 = sheetPath.find(':', c1 + 1);
        std::vector<uint32_t> sheet;
        const uint32_t rows = static_cast<uint32_t>(atoi(sheetPath.substr(c2 + 1).c_str()));
        board->SpriteSheet(static_cast<uint32_t>(strtoul(sheetPath.substr(c1 + 1, c2 - c1 - 1).c_str(), nullptr, 0)), rows, sheet);
        WritePng(sheetPath.substr(0, c1).c_str(), sheet.data(), 512, static_cast<int>(rows * 16));
        return 0;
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
    const int rotate = atoi(config["rotate"].c_str());
    FILE *hashes = hashLog.empty() ? nullptr : fopen(hashLog.c_str(), "w");
    std::vector<int16_t> wav;
    const auto begun = std::chrono::steady_clock::now();
    for (uint64_t f = 0; f < frames; f++) {
        board->inputs[0] = board->inputs[1] = board->system = 0;
        for (const Held &h : held) {
            if (f >= h.from && f < h.from + h.count) {
                (h.player < 0 ? board->system : board->inputs[h.player]) |= h.bits;
            }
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
        board->RunFrame();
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
            fprintf(stderr, "frame %llu eip %08X cycles %llu z80 pc %04X toZ80 %llu fromZ80 %llu chipWrites %llu flashWrites %llu\n",
                    static_cast<unsigned long long>(f), board->cpu.Eip(), static_cast<unsigned long long>(board->cpu.cycles),
                    board->sound.z80.pc, static_cast<unsigned long long>(board->sound.toZ80),
                    static_cast<unsigned long long>(board->sound.fromZ80), static_cast<unsigned long long>(board->sound.chipWrites),
                    static_cast<unsigned long long>(board->sound.flashWrites));
            fprintf(stderr, "  crtc bank %04X enable %04X scroll %04X %04X %04X %04X %04X %04X\n", board->CrtcRegister(0x1A), board->CrtcRegister(0x1C),
                    board->CrtcRegister(0x20), board->CrtcRegister(0x22), board->CrtcRegister(0x24), board->CrtcRegister(0x26),
                    board->CrtcRegister(0x28), board->CrtcRegister(0x2A));
        }
        if (!wavPath.empty()) {
            wav.insert(wav.end(), board->soundOut.begin(), board->soundOut.end());
        }
        board->soundOut.clear();
        if (hashes) {
            fprintf(hashes, "%llu %016llx\n", static_cast<unsigned long long>(f), static_cast<unsigned long long>(board->StateHash()));
        }
        if (auto it = shots.find(f); it != shots.end()) {
            std::vector<uint32_t> pixels(SeibuSpi::kWidth * SeibuSpi::kHeight);
            board->Picture(pixels.data());
            if (boxesShown && ThisGame().hitBoxes) {
                std::vector<HitBox> boxes;
                ThisGame().hitBoxes(*board, boxes);
                for (const HitBox &b : boxes) {
                    static const uint32_t kColours[HitBox::kKinds] = {0xFF00FF00u, 0xFF0000FFu, 0xFFFF00FFu, 0xFFFFFF00u, 0xFF00FFFFu, 0xFFFFFFFFu};
                    const int x0 = static_cast<int>(b.x0), y0 = static_cast<int>(b.y0);
                    const int x1 = std::max(x0 + 1, static_cast<int>(b.x1)), y1 = std::max(y0 + 1, static_cast<int>(b.y1));
                    for (int y = std::max(y0, 0); y < std::min(y1, static_cast<int>(SeibuSpi::kHeight)); y++) {
                        for (int x = std::max(x0, 0); x < std::min(x1, static_cast<int>(SeibuSpi::kWidth)); x++) {
                            if (y == y0 || y == y1 - 1 || x == x0 || x == x1 - 1) {
                                pixels[y * SeibuSpi::kWidth + x] = kColours[b.kind];
                            }
                        }
                    }
                }
            }
            int w = SeibuSpi::kWidth, h = SeibuSpi::kHeight;
            if (!rawShots && rotate) {
                pixels = Turned(pixels.data(), SeibuSpi::kWidth, SeibuSpi::kHeight, rotate, w, h);
            }
            WritePng(it->second.c_str(), pixels.data(), w, h);
        }
        if (auto it = dumps.find(f); it != dumps.end()) {
            WriteFileBytes(it->second, board->ram.data(), board->ram.size());
        }
    }
    if (hashes) {
        fclose(hashes);
    }
    if (!wavPath.empty()) {
        WriteWav(wavPath, wav, SeibuSpi::kSoundHz);
    }
    if (!flashOut.empty()) {
        const std::vector<uint8_t> image = board->FlashImage();
        WriteFileBytes(flashOut, image.data(), image.size());
    }
    if (!nvramOut.empty()) {
        WriteFileBytes(nvramOut, board->Nvram(), SeibuSpi::kNvramSize);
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
    fprintf(stderr, "ran %llu frames in %.2f s (%.1f fps), eip %08X, region %02X\n", static_cast<unsigned long long>(frames), seconds,
            seconds > 0 ? static_cast<double>(frames) / seconds : 0.0, board->cpu.Eip(), board->Region());
    return 0;
}

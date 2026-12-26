// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// A set of Seibu's board with the COP (machine/seibucop.h), laid out as MAME's raiden2.cpp does: the program from a pair of
// ROMs, a byte of each word (Raiden DX's, `seibucop_dx = 1`, from four, a byte of each long), the text's tiles (`chars`), the layers' (`tiles`), the sprites' (two pairs, a word of each long),
// the Z80's program and the two OKIs' samples. The sprites are scrambled in their ROMs: each long is turned round, its bits
// moved about and a key added with only some of the carries passed on, all by its place. The tables (third_party/seibu_sprite_tables.h) are those of
// MAME's r2crypt.cpp (BSD-3-Clause; Andreas Naive, Olivier Galibert), who worked the scrambling out.
#include "../machine/seibucop.h"
#include "../third_party/seibu_sprite_tables.h"
#include "romset.h"
#include "romset_source.h"

#include <cstdlib>
#include <functional>
#include <sstream>
#include <utility>

namespace spelunk {

using namespace romset;

namespace {
    using Bytes = std::vector<uint8_t>;

    // Bit n of the result is bit `from[31 - n]` of a long
    constexpr uint8_t kSpriteFrom[32] = {25, 28, 15, 19, 6, 0, 3, 24, 11, 1, 2, 30, 16, 7, 22, 17,
                                         31, 14, 23, 9, 27, 18, 4, 10, 13, 20, 5, 12, 8, 29, 26, 21};
    constexpr uint8_t kKeyFrom[16] = {0, 8, 1, 9, 2, 10, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15};

    // A sum in which only the bits of `carries` pass their carry on; one out of the top comes round to the bottom
    uint32_t CarrySum(uint32_t a, uint32_t b, uint32_t carries) {
        uint32_t sum = 0, carry = 0;
        for (int i = 0; i < 32; i++) {
            const uint32_t bit = (a >> i & 1) + (b >> i & 1) + carry;
            sum |= (bit & 1) << i;
            carry = carries >> i & 1 ? bit >> 1 : 0;
        }
        return sum ^ carry;
    }

    void UnscrambleSprites(Bytes &bytes) {
        for (uint32_t i = 0; i < bytes.size() / 4; i++) {
            uint8_t *at = &bytes[i * 4];
            const uint32_t was = at[0] | at[1] << 8 | at[2] << 16 | static_cast<uint32_t>(at[3]) << 24;
            const uint32_t line = (i & 0xFF) ^ (i >> 15 & 1);
            const uint32_t round = kRound[line ^ (i >> 20 & 1) << 8];
            const uint32_t turned = round ? was << round | was >> (32 - round) : was;
            uint32_t moved = 0;
            for (const uint8_t bit : kSpriteFrom) {
                moved = moved << 1 | (turned >> bit & 1);
            }
            uint32_t key = static_cast<uint32_t>(kKeyTop[line]) << 11 ^ kKeyLow[i >> 8 & 0xFF];
            for (uint32_t n = 0; n < 4; n++) {
                key ^= i >> (16 + n) & 1 ? 0xFu << (n * 4) : 0;
            }
            key &= 0xFFFF;
            uint32_t high = 0;
            for (const uint8_t bit : kKeyFrom) {
                high = high << 1 | (key >> bit & 1);
            }
            const uint32_t out = CarrySum(moved, (high << 16 | key) ^ 0x60860000u, 0x176C91A8u) ^ 0x0F488000u;
            for (int n = 0; n < 4; n++) {
                at[n] = static_cast<uint8_t>(out >> (n * 8));
            }
        }
    }
    // Four planes in each 16 bits, four dots of each: `size` lines of a tile's left eight dots, then (16 across) of its right
    void Decode(const Bytes &from, unsigned size, Bytes &to) {
        const size_t bytes = size * size / 2, count = from.size() / bytes;
        to.assign(count * size * size, 15);
        for (size_t tile = 0; tile < count; tile++) {
            for (unsigned y = 0; y < size; y++) {
                for (unsigned x = 0; x < size; x++) {
                    const uint8_t *at = &from[tile * bytes + (x / 8) * 64 + y * 4 + (x / 4 % 2) * 2];
                    const unsigned bit = x % 4; // (the leftmost dot is the lowest)
                    const unsigned pen = (at[0] >> bit & 1) | (at[0] >> (bit + 4) & 1) << 1 | (at[1] >> bit & 1) << 2 |
                                         (at[1] >> (bit + 4) & 1) << 3;
                    to[(tile * size + y) * size + x] = static_cast<uint8_t>(pen);
                }
            }
        }
    }
} // namespace

bool LoadSet(const std::string &where, const GameConfig &config, SeibuCop &board, std::string &error) {
    auto value = [&](const char *key) {
        const auto it = config.find(key);
        return it == config.end() ? std::string() : it->second;
    };
    const std::string set = value("rom_set");
    std::string missing, first;
    for (const std::string &place : Places(where, set, value("rom_parent"))) {
        Source source;
        if (!source.Open(place)) {
            continue;
        }
        source.OpenParents(place, where, value("rom_parent"));
        if (first.empty()) {
            first = missing;
        }
        missing.clear();
        auto files = [&](const char *key, std::initializer_list<size_t> sizes, std::vector<Bytes> &into) {
            std::istringstream list(value(key));
            for (const size_t size : sizes) {
                std::string one, name;
                uint32_t crc = 0;
                Bytes data;
                if (!(list >> one) || !ParseFile(one, name, crc) || !source.FindAny(crc, data) || data.size() != size) {
                    missing = name.empty() ? key : name;
                    return false;
                }
                into.push_back(std::move(data));
            }
            return true;
        };
        std::vector<Bytes> main, chars, tiles, sprites, z80, sound;
        const bool dx = value("seibucop_dx") == "1";
        if (!(dx ? files("program", {0x80000, 0x80000, 0x80000, 0x80000}, main) : files("program", {0x80000, 0x80000}, main)) || !files("chars", {0x20000}, chars) ||
            !files("tiles", {0x200000, 0x200000}, tiles) || !files("sprites", {0x200000, 0x200000, 0x200000, 0x200000}, sprites) ||
            !files("z80", {0x10000}, z80) || !files("sound", {0x40000, 0x40000}, sound)) {
            continue;
        }
        board.dx = dx;
        board.program.resize(main.size() * 0x80000);
        for (size_t n = 0; n < main.size(); n++) {
            for (size_t i = 0; i < 0x80000; i++) {
                board.program[i * main.size() + n] = main[n][i];
            }
        }
        Decode(chars[0], 8, board.text);
        tiles[0].insert(tiles[0].end(), tiles[1].begin(), tiles[1].end());
        Decode(tiles[0], 16, board.tiles);
        Bytes objects;
        objects.reserve(0x800000);
        for (size_t pair = 0; pair < 4; pair += 2) {
            for (size_t i = 0; i < 0x200000; i += 2) {
                for (const Bytes &half : {std::cref(sprites[pair]), std::cref(sprites[pair + 1])}) {
                    objects.push_back(half[i]);
                    objects.push_back(half[i + 1]);
                }
            }
        }
        UnscrambleSprites(objects);
        board.sprites.resize(objects.size() * 2); // (two dots a byte, the left one low, 16 x 16 in order)
        for (size_t i = 0; i < objects.size(); i++) {
            board.sprites[i * 2] = objects[i] & 15;
            board.sprites[i * 2 + 1] = objects[i] >> 4;
        }
        board.sound.rom = std::move(z80[0]);
        board.sound.samples = std::move(sound[0]);
        board.sound.samples2 = std::move(sound[1]);
        if (!value("dips").empty()) {
            board.dips[0] = static_cast<uint16_t>(std::strtoul(value("dips").c_str(), nullptr, 16));
        }
        board.Reset();
        return true;
    }
    missing = first.empty() ? missing : first;
    error = missing.empty() ? "no " + set + " set in " + where : "the " + set + " set in " + where + " has no " + missing + " with the checksum expected" + ParentsNeeded(value("rom_parent"));
    return false;
}

} // namespace spelunk

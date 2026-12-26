// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The picture of Seibu's SPI board (seibuspi.h): unscrambling the graphics ROMs, and drawing the sprites and the four
// layers in the order and with the blending MAME's seibuspi_v.cpp has.
//
// The tile and text ROMs' unscrambling (a permutation of 24 bits, a sum of the tile's number and a key with a partial carry,
// an XOR) and the sprite ROMs' (the SEI252's: 48 bits of three ROMs permuted by one of sixteen patterns, summed with
// keys read from a 256-entry table with partial carries, XORed) follow seibuspi_v.cpp and seibuspi_m.cpp closely,
// including the key and permutation tables below, which are theirs (BSD-3-Clause; Ville Linde, Nicola Salmoria): see
// THIRD_PARTY_NOTICES.md. The sprite chip's drawing is sei25x_rise1x_spr.cpp's; the layers' order, scrolling and the
// alpha table are seibuspi_v.cpp's.
#include "seibuspi.h"

#include <algorithm>
#include <cstring>

namespace spelunk {

namespace {

// A sum of `bits` bits in which only some of the bits pass their carry on (those `carryMask` has); a carry out of
// the top bit comes round to the bottom one
uint32_t CarrySum(uint32_t a, uint32_t b, uint32_t carryMask, int bits) {
    uint32_t result = 0;
    uint32_t carry = 0;
    for (int i = 0; i < bits; i++) {
        const uint32_t bit = ((a >> i) & 1) + ((b >> i) & 1) + carry;
        result |= (bit & 1) << i;
        carry = ((carryMask >> i) & 1) ? (bit >> 1) : 0;
    }
    if (carry) {
        result ^= 1;
    }
    return result;
}

uint32_t Permute24(uint32_t v) {
    static const uint8_t from[24] = {18, 19, 9, 5, 10, 17, 16, 20, 21, 22, 6, 11, 15, 14, 4, 23, 0, 1, 7, 8, 13, 12, 3, 2};
    uint32_t out = 0;
    for (int i = 0; i < 24; i++) {
        out |= ((v >> from[i]) & 1) << (23 - i);
    }
    return out;
}

uint32_t DecryptTile(uint32_t v, uint32_t tile, const uint32_t key[3]) {
    return CarrySum(Permute24(v), tile + key[0], key[1], 24) ^ key[2];
}

const uint16_t kKeyTable[256] = {
    0x3ad7,0x54b1,0x2d41,0x8ca0,0xa69b,0x9018,0x9db9,0x6559,
    0xe9a7,0xb087,0x8a5e,0x821c,0xaafc,0x2ae7,0x557b,0xcd80,
    0xcfee,0x653e,0x9b31,0x7ab5,0x8b2a,0xbda8,0x707a,0x3c83,
    0xcbb7,0x7157,0x8226,0x5c4a,0x8bf2,0x6397,0x13e2,0x3102,
    0x8093,0x44cd,0x5f2d,0x7639,0xa7a4,0x9974,0x5263,0x8318,
    0xb78c,0xa120,0xafb4,0x615f,0x6e0b,0x1d7d,0x8c29,0x4466,
    0x3f35,0x794e,0xaea6,0x601c,0xe478,0xcf6e,0x4ee3,0xa009,
    0x4b99,0x51d3,0x3474,0x3e4d,0xe5b7,0x9088,0xb5c0,0xba9f,
    0x5646,0xa0af,0x970b,0xb14f,0x8216,0x2386,0x496d,0x9245,
    0x7e4c,0xad5f,0x89d9,0xb801,0xdf64,0x8ca8,0xe019,0xde9b,
    0x6836,0x70e2,0x7dcd,0x7ac1,0x98ef,0x71aa,0x7d6f,0x70bd,
    0x9e14,0x75b6,0x8153,0xab6c,0x1f85,0x79cd,0xb2a1,0x934a,
    0x6f74,0x37d7,0xa05a,0x6563,0x1972,0x2dcd,0x7e59,0x6a60,
    0x5163,0x84c4,0xc451,0x8d80,0x4287,0x57e8,0xacc9,0x539d,
    0xbe71,0xdb7c,0x9424,0xb224,0xcc0f,0xe3dd,0xb79c,0x461e,
    0x96a9,0x4c7c,0x5443,0x6b2b,0x3cdc,0xbee8,0x2602,0x3282,
    0x7f9c,0x59c3,0xc69a,0x39f4,0x5138,0xb7ca,0x6ca7,0x62e7,
    0xc455,0x56cf,0x8a9a,0x695c,0x5af2,0xdebf,0x4dbb,0xdaec,
    0xb564,0xc89c,0x7d2d,0x6dc3,0xa15a,0x6584,0xb8ea,0xb7ac,
    0x88d8,0xc5aa,0x98c5,0xc506,0xc13c,0x7f59,0xab65,0x8fc8,
    0x3a3c,0xd5f6,0x554d,0x5682,0x8ce7,0x40fc,0x8fd7,0x535c,
    0x6aa0,0x52fe,0x8834,0x5316,0x6c27,0x80a9,0x9e6f,0x2c08,
    0x4092,0xc7c1,0xc468,0x9520,0xbc4d,0xb621,0x3cdb,0xdce8,
    0x481f,0xd0bd,0x3a57,0x807e,0x3025,0x5aa0,0x5e49,0xa29b,
    0xd2d6,0x7bee,0x97f0,0xe28e,0x2fff,0x48e4,0x6367,0x933f,
    0x57c5,0x28d4,0x68a0,0xd22e,0x39a6,0x9d2b,0x7a64,0x7e72,
    0x5379,0xe86c,0x7554,0x8fbb,0xc06a,0x9533,0x7eec,0x4d52,
    0xa800,0x5d35,0xa47d,0xe515,0x8d19,0x703b,0x5a2e,0x627c,
    0x7cea,0x1b2c,0x5a05,0x8598,0x9e00,0xcf01,0x62d9,0x7a10,
    0x1f42,0x87ce,0x575d,0x6e23,0x86ef,0x93c2,0x3d1a,0x89aa,
    0xe199,0xba1d,0x1b72,0x4513,0x5131,0xc23c,0xba9f,0xa069,
    0xfbfb,0xda92,0x42b2,0x3a48,0xdb96,0x5fad,0xba96,0xc6eb,
};

const uint8_t kBitSwap[16][16] = {
    {15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0},
    {7,6,5,14,0,15,4,3,2,8,9,10,11,12,13,1},
    {9,15,14,13,12,0,1,2,10,8,7,6,5,4,3,11},
    {5,4,3,2,9,14,13,12,11,6,7,8,1,15,0,10},
    {12,11,0,7,8,5,6,15,10,13,14,1,2,3,4,9},
    {14,0,1,2,3,9,8,7,15,5,6,13,12,11,10,4},
    {13,12,11,10,2,7,8,9,0,14,15,3,4,5,6,1},
    {2,9,10,11,12,7,6,5,14,3,4,0,15,1,8,13},
    {8,7,4,3,2,13,12,11,0,9,10,14,15,6,5,1},
    {3,2,10,11,12,5,14,0,1,4,15,6,7,8,9,13},
    {2,10,6,5,4,14,13,12,11,1,0,15,9,8,7,3},
    {12,11,8,1,15,3,2,9,10,13,14,4,5,6,7,0},
    {8,7,0,11,12,5,6,15,14,9,10,1,2,3,4,13},
    {3,2,1,0,14,9,8,7,6,4,15,13,12,11,10,5},
    {2,10,11,12,13,7,8,9,15,1,0,3,4,5,6,14},
    {12,11,10,9,2,7,6,5,4,13,14,0,15,1,8,3},
};

int Key(int table, int addr) {
    const int xorBit = 8 + ((table & 0xC) >> 2);
    return ((kKeyTable[addr & 0xFF] >> 4) >> table & 1) ^ ((addr >> xorBit) & 1);
}

void DecryptSprites(uint8_t *src, int size) {
    for (int i = 0; i < size / 2; i++) {
        const int addr = i >> 8;
        auto word = [&](int rom) { return static_cast<uint16_t>(src[2 * i + rom * size] | (src[2 * i + rom * size + 1] << 8)); };
        const uint16_t y1 = word(0), y2 = word(1);
        uint16_t y3 = word(2);
        auto bit = [](uint32_t v, int n) { return (v >> n) & 1u; };
        const uint8_t *bs = kBitSwap[kKeyTable[addr & 0xFF] & 0xF];
        uint16_t swapped = 0;
        for (int k = 0; k < 16; k++) {
            swapped |= static_cast<uint16_t>(bit(y3, bs[k]) << (15 - k));
        }
        y3 = swapped;
        // planes 4 and 5, interleaved
        uint32_t s1 = bit(y1, 4) << 0 | bit(y3, 7) << 1 | bit(y3, 6) << 2 | bit(y2, 12) << 3 | bit(y2, 3) << 4 | bit(y1, 10) << 5 |
                      bit(y1, 1) << 6 | bit(y3, 14) << 7 | bit(y3, 2) << 8 | bit(y2, 9) << 9 | bit(y2, 0) << 10 | bit(y1, 7) << 11 |
                      bit(y3, 12) << 12 | bit(y2, 15) << 13 | bit(y2, 6) << 14 | bit(y1, 13) << 15;
        const uint32_t a11 = bit(addr, 11), a10 = bit(addr, 10);
        uint32_t add1 = a11 << 0 | a10 << 1 | Key(10, addr) << 2 | Key(5, addr) << 3 | Key(4, addr) << 4 | a11 << 5 | a11 << 6 |
                        Key(7, addr) << 7 | Key(6, addr) << 8 | Key(1, addr) << 9 | Key(0, addr) << 10 | a11 << 11 |
                        Key(9, addr) << 12 | Key(8, addr) << 13 | Key(3, addr) << 14 | Key(2, addr) << 15;
        // planes 0 to 3, interleaved
        uint32_t s2 = bit(y1, 5) << 0 | bit(y3, 0) << 1 | bit(y3, 5) << 2 | bit(y2, 13) << 3 | bit(y2, 4) << 4 | bit(y1, 11) << 5 |
                      bit(y1, 2) << 6 | bit(y3, 9) << 7 | bit(y3, 3) << 8 | bit(y2, 8) << 9 | bit(y1, 15) << 10 | bit(y1, 6) << 11 |
                      bit(y3, 11) << 12 | bit(y2, 14) << 13 | bit(y2, 5) << 14 | bit(y1, 12) << 15 | bit(y1, 3) << 16 |
                      bit(y3, 8) << 17 | bit(y3, 15) << 18 | bit(y2, 11) << 19 | bit(y2, 2) << 20 | bit(y1, 9) << 21 |
                      bit(y1, 0) << 22 | bit(y3, 10) << 23 | bit(y3, 1) << 24 | bit(y2, 10) << 25 | bit(y2, 1) << 26 |
                      bit(y1, 8) << 27 | bit(y3, 13) << 28 | bit(y3, 4) << 29 | bit(y2, 7) << 30 | bit(y1, 14) << 31;
        uint32_t add2 = Key(0, addr) << 0 | Key(1, addr) << 1 | Key(2, addr) << 2 | Key(3, addr) << 3 | Key(4, addr) << 4 |
                        Key(5, addr) << 5 | Key(6, addr) << 6 | Key(7, addr) << 7 | Key(8, addr) << 8 | Key(9, addr) << 9 |
                        Key(10, addr) << 10 | a10 << 11 | a11 << 12 | a11 << 13 | a11 << 14 | a11 << 15 | a11 << 16 |
                        Key(7, addr) << 17 | a11 << 18 | Key(6, addr) << 19 | a11 << 20 | Key(5, addr) << 21 | a11 << 22 |
                        Key(4, addr) << 23 | a10 << 24 | Key(3, addr) << 25 | Key(10, addr) << 26 | Key(2, addr) << 27 |
                        Key(9, addr) << 28 | Key(1, addr) << 29 | Key(8, addr) << 30 | Key(0, addr) << 31;
        s1 = CarrySum(s1, add1, 0x3A59, 16) ^ 0x843A;
        s2 = CarrySum(s2, add2, 0x28D49CAC, 32) ^ 0xC8E29F84;
        uint8_t p[6] = {};
        for (int j = 0; j < 8; j++) {
            p[5] |= static_cast<uint8_t>(bit(s1, 2 * j + 1) << j);
            p[4] |= static_cast<uint8_t>(bit(s1, 2 * j + 0) << j);
            p[3] |= static_cast<uint8_t>(bit(s2, 4 * j + 3) << j);
            p[2] |= static_cast<uint8_t>(bit(s2, 4 * j + 2) << j);
            p[1] |= static_cast<uint8_t>(bit(s2, 4 * j + 1) << j);
            p[0] |= static_cast<uint8_t>(bit(s2, 4 * j + 0) << j);
        }
        src[2 * i + 0 * size + 0] = p[5];
        src[2 * i + 0 * size + 1] = p[4];
        src[2 * i + 1 * size + 0] = p[3];
        src[2 * i + 1 * size + 1] = p[2];
        src[2 * i + 2 * size + 0] = p[1];
        src[2 * i + 2 * size + 1] = p[0];
    }
}

} // namespace

void SeibuSpi::Decode() {
    // The text: 4,096 characters of 16 groups of 24 bits; the layers' tiles: 4,096 to a 0xC0000-byte chunk, 64 groups each
    for (size_t i = 0; i < 0x10000; i++) {
        uint8_t *p = &chars[i * 3];
        const uint32_t w = DecryptTile(static_cast<uint32_t>(p[0] << 16 | p[1] << 8 | p[2]), static_cast<uint32_t>(i >> 4), tileKeys);
        p[0] = static_cast<uint8_t>(w >> 16);
        p[1] = static_cast<uint8_t>(w >> 8);
        p[2] = static_cast<uint8_t>(w);
    }
    for (size_t j = 0; j + 0xC0000 <= tiles.size(); j += 0xC0000) {
        for (size_t i = 0; i < 0x40000; i++) {
            uint8_t *p = &tiles[j + i * 3];
            const uint32_t w = DecryptTile(static_cast<uint32_t>(p[0] << 16 | p[1] << 8 | p[2]), static_cast<uint32_t>(i >> 6), tileKeys);
            p[0] = static_cast<uint8_t>(w >> 16);
            p[1] = static_cast<uint8_t>(w >> 8);
            p[2] = static_cast<uint8_t>(w);
        }
    }
    DecryptSprites(sprites.data(), 0x400000);

    // The pixel tables
    m_textPix.assign(4096 * 64, 31);
    for (size_t c = 0; c < 4096; c++) {
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 8; x++) {
                const uint8_t *p = &chars[c * 48 + y * 6 + (x >> 2) * 3];
                const uint32_t w = static_cast<uint32_t>(p[0] << 16 | p[1] << 8 | p[2]);
                const int i = x & 3;
                uint8_t pix = 0;
                for (int pl = 0; pl < 5; pl++) {
                    pix |= static_cast<uint8_t>(((w >> (23 - (4 * (pl + 1) + 3 - i))) & 1) << (4 - pl));
                }
                m_textPix[c * 64 + y * 8 + x] = pix;
            }
        }
    }
    const size_t tileCount = std::min<size_t>(tiles.size() / 192, 32768);
    m_tilePix.assign(32768 * 256, 63);
    for (size_t t = 0; t < tileCount; t++) {
        for (int y = 0; y < 16; y++) {
            for (int x = 0; x < 16; x++) {
                const uint8_t *p = &tiles[t * 192 + y * 12 + (x >> 2) * 3];
                const uint32_t w = static_cast<uint32_t>(p[0] << 16 | p[1] << 8 | p[2]);
                const int i = x & 3;
                uint8_t pix = 0;
                for (int pl = 0; pl < 6; pl++) {
                    pix |= static_cast<uint8_t>(((w >> (23 - (4 * pl + 3 - i))) & 1) << (5 - pl));
                }
                m_tilePix[t * 256 + y * 16 + x] = pix;
            }
        }
    }
    m_spritePix.assign(65536 * 256, 63);
    for (size_t c = 0; c < 65536; c++) {
        for (int y = 0; y < 16; y++) {
            for (int x = 0; x < 16; x++) {
                const size_t base = c * 64 + y * 4 + (x >> 3) * 2;
                const int bit = x & 7;
                uint8_t pix = 0;
                for (int t = 0; t < 3; t++) {
                    const uint8_t a = sprites[t * 0x400000 + base], b = sprites[t * 0x400000 + base + 1];
                    pix |= static_cast<uint8_t>(((a >> bit) & 1) << (5 - 2 * t));
                    pix |= static_cast<uint8_t>(((b >> bit) & 1) << (4 - 2 * t));
                }
                m_spritePix[c * 256 + y * 16 + x] = pix;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------

void SeibuSpi::Picture(uint32_t *out) const {
    for (size_t i = 0; i < m_picture.size(); i++) {
        const uint32_t c = m_picture[i];
        out[i] = 0xFF000000u | ((c >> 16) & 0xFF) | (c & 0xFF00) | ((c & 0xFF) << 16);
    }
}

void SeibuSpi::SpriteSheet(uint32_t first, uint32_t rows, std::vector<uint32_t> &out) const {
    out.assign(static_cast<size_t>(512) * 16 * rows, 0xFF000000u);
    for (uint32_t r = 0; r < rows; r++) {
        for (uint32_t c = 0; c < 32; c++) {
            const uint32_t code = (first + r * 32 + c) & 0xFFFF;
            for (int y = 0; y < 16; y++) {
                for (int x = 0; x < 16; x++) {
                    const uint32_t v = m_spritePix[static_cast<size_t>(code) * 256 + y * 16 + x];
                    out[(static_cast<size_t>(r) * 16 + y) * 512 + c * 16 + x] = 0xFF000000u | (v * 4) * 0x010101u;
                }
            }
        }
    }
}

void SeibuSpi::Blend(uint32_t &dest, uint32_t pen) const {
    const uint32_t colour = m_pens[pen % 6144];
    if (m_alpha[pen & 0x1FFF]) {
        // (127 parts of the colour to 129 of what is there)
        const uint32_t rb = (((colour & 0xFF00FF) * 0x7F + (dest & 0xFF00FF) * 0x81) & 0xFF00FF00u) >> 8;
        const uint32_t g = (((colour & 0x00FF00) * 0x7F + (dest & 0x00FF00) * 0x81) & 0x00FF0000u) >> 8;
        dest = rb | g;
    } else {
        dest = colour;
    }
}

template <bool kSplit>
void SeibuSpi::DrawSprites() {
    std::fill(m_spriteLine.begin(), m_spriteLine.end(), 0xFFFF);
    // (the scene's layer for each sprite priority, numbered as Compose draws them)
    const int layerOf[4] = {2, (m_layerEnable | layersOff) & 4 ? 6 : 4, 7, 9};
    auto word = [&](int k) { return static_cast<uint32_t>((m_spriteRam[k >> 1] >> ((k & 1) * 16)) & 0xFFFF); };
    for (int i = 0x800 - 4; i >= 0; i -= 4) {
        uint32_t code = word(i + 1);
        if (code == 0) {
            continue;
        }
        const uint32_t w0 = word(i);
        const bool flipY = (w0 & 0x8000) != 0, flipX = (w0 & 0x0800) != 0;
        const int sizeY = ((w0 >> 12) & 7) + 1, sizeX = ((w0 >> 8) & 7) + 1;
        const uint32_t pri = (w0 >> 6) & 3, colour = w0 & 0x3F;
        int x = static_cast<int>(word(i + 2) & 0x1FF), y = static_cast<int>(word(i + 3) & 0x1FF);
        if (x >= 0x180) {
            x -= 0x200;
        }
        if (y >= 0x180) {
            y -= 0x200;
        }
        const uint32_t base = (colour << 6) | (pri << 14);
        for (int ax = 0; ax < sizeX; ax++) {
            const int sx = flipX ? x + 16 * (sizeX - ax - 1) : x + 16 * ax;
            for (int ay = 0; ay < sizeY; ay++) {
                const int sy = flipY ? y + 16 * (sizeY - ay - 1) : y + 16 * ay;
                const uint8_t *tile = &m_spritePix[static_cast<size_t>(code++ & 0xFFFF) * 256];
                for (int py = 0; py < 16; py++) {
                    const int yy = sy + py;
                    if (yy < 0 || yy >= kHeight) {
                        continue;
                    }
                    const uint8_t *row = tile + (flipY ? 15 - py : py) * 16;
                    for (int px = 0; px < 16; px++) {
                        const int xx = sx + px;
                        if (xx < 0 || xx >= kWidth) {
                            continue;
                        }
                        const uint8_t pix = row[flipX ? 15 - px : px];
                        if (pix != 63) {
                            const size_t at = static_cast<size_t>(yy) * kWidth + xx;
                            // (the scene keeps what one sprite hides of another whose layer is under it, and nothing of
                            // any whose layer is over it: the line has one sprite a pixel)
                            if constexpr (kSplit) {
                                for (uint32_t over = pri + 1; over < 4 && m_spriteLine[at] != 0xFFFF; over++) {
                                    if (!tap->layers[layerOf[over]].empty()) {
                                        tap->layers[layerOf[over]][at] = 0;
                                    }
                                }
                                tap->Put(layerOf[pri], at, m_pens[((base + pix) & 0x3FFF) % 6144]);
                            }
                            m_spriteLine[at] = static_cast<uint16_t>(base + pix);
                        }
                    }
                }
            }
        }
    }
}

template <bool kSplit>
void SeibuSpi::BlendSprites(int priority) {
    if ((m_layerEnable | layersOff) & 0x10) {
        return;
    }
    const uint32_t want = static_cast<uint32_t>(priority) << 14;
    for (size_t i = 0; i < m_spriteLine.size(); i++) {
        const uint16_t pen = m_spriteLine[i];
        if ((pen & 0xC000u) == want && pen != 0xFFFF) {
            Blend(m_picture[i], pen & ~0xC000u);
            if constexpr (kSplit) {
                tap->Put(m_splitAs, i, m_pens[(pen & ~0xC000u) % 6144]);
            }
        }
    }
}

// layer 0 back, 1 middle, 2 fore, 3 text
template <bool kSplit>
void SeibuSpi::DrawLayer(int layer, bool opaque) {
    if (layer == 3) {
        for (int y = 0; y < kHeight; y++) {
            for (int x = 0; x < kWidth; x++) {
                const uint32_t px = static_cast<uint32_t>(x) & 511, py = static_cast<uint32_t>(y) & 255;
                const uint32_t index = (py >> 3) * 64 + (px >> 3);
                const uint32_t t = (m_tileRam[m_textOffset + (index >> 1)] >> ((index & 1) * 16)) & 0xFFFF;
                const uint8_t pix = m_textPix[(t & 0xFFF) * 64 + (py & 7) * 8 + (px & 7)];
                if (pix != 31) {
                    Blend(m_picture[static_cast<size_t>(y) * kWidth + x], 5632 + ((t >> 12) & 0xF) * 32 + pix);
                    if constexpr (kSplit) {
                        tap->Put(m_splitAs, static_cast<size_t>(y) * kWidth + x, m_pens[(5632 + ((t >> 12) & 0xF) * 32 + pix) % 6144]);
                    }
                }
            }
        }
        return;
    }
    const int sxReg = 0x20 / 2 + (layer == 0 ? 0 : layer == 1 ? 2 : 4);
    const uint32_t sx = m_crtc[sxReg], sy = m_crtc[sxReg + 1];
    const uint32_t offset = layer == 0 ? 0 : layer == 1 ? m_midlOffset : m_foreOffset;
    const uint32_t rowAt = layer == 0 ? 0x200 : layer == 1 ? 0x600 : 0xA00;
    const uint32_t colourBase = layer == 0 ? 0 : layer == 1 ? 16 : 8;
    for (int y = 0; y < kHeight; y++) {
        int32_t rx = static_cast<int32_t>(sx);
        if (m_rowScroll) {
            const uint32_t k = (static_cast<uint32_t>(y) + 19) & 511;
            rx += static_cast<int16_t>((m_tileRam[rowAt + (k >> 1)] >> ((k & 1) * 16)) & 0xFFFF);
        }
        const uint32_t py = (static_cast<uint32_t>(y) + sy) & 511;
        for (int x = 0; x < kWidth; x++) {
            const uint32_t px = static_cast<uint32_t>(x + rx) & 511;
            const uint32_t index = (px >> 4) * 32 + (py >> 4);
            const uint32_t t = (m_tileRam[offset + (index >> 1)] >> ((index & 1) * 16)) & 0xFFFF;
            uint32_t code = t & 0x1FFF;
            if (layer == 0) {
                code |= m_back14;
            } else if (layer == 1) {
                code |= 0x2000 | m_midl14;
            } else {
                code |= 0x4000 | m_fore13 | m_fore14;
            }
            const uint8_t pix = m_tilePix[static_cast<size_t>(code & 0x7FFF) * 256 + (py & 15) * 16 + (px & 15)];
            if (pix != 63 || opaque) {
                Blend(m_picture[static_cast<size_t>(y) * kWidth + x], 4096 + (((t >> 13) & 7) + colourBase) * 64 + pix);
                // (the scene's: a solid draw's clear pen apart, and nothing else of one that is drawn again over the sprites)
                if constexpr (kSplit) {
                    if (pix == 63) {
                        tap->Put(kSplitFill, static_cast<size_t>(y) * kWidth + x,
                                 m_pens[(4096 + (((t >> 13) & 7) + colourBase) * 64 + pix) % 6144]);
                    } else if (m_splitAs != kSplitFill) {
                        tap->Put(m_splitAs, static_cast<size_t>(y) * kWidth + x,
                                 m_pens[(4096 + (((t >> 13) & 7) + colourBase) * 64 + pix) % 6144]);
                    }
                }
            }
        }
    }
}

template <bool kSplit>
void SeibuSpi::Compose() {
    const uint32_t enable = m_layerEnable | layersOff;
    if constexpr (kSplit) {
        tap->Begin(kWidth, kHeight);
        tap->backdrop = 0;
    }
    if (!(enable & 0x10)) {
        DrawSprites<kSplit>();
    }
    // (each draw's number in the tap, m_splitAs, in the order they are made; the back's clear pen apart)
    auto as = [&](int number) {
        if constexpr (kSplit) {
            m_splitAs = number;
        }
    };
    const bool again = (enable & 0x15) == 0;
    if (enable & 1) {
        std::fill(m_picture.begin(), m_picture.end(), 0);
    } else {
        as(again ? kSplitFill : 1);
        DrawLayer<kSplit>(0, true);
    }
    as(2);
    BlendSprites<kSplit>(0);
    // (with the fore layer on, the priority 0 sprites go behind the back layer)
    if (again) {
        as(3);
        DrawLayer<kSplit>(0, false);
    }
    as(4);
    if (!(enable & 4)) {
        BlendSprites<kSplit>(1);
    }
    as(5);
    if (!(enable & 2)) {
        DrawLayer<kSplit>(1, false);
    }
    as(6);
    if (enable & 4) {
        BlendSprites<kSplit>(1);
    }
    as(7);
    BlendSprites<kSplit>(2);
    as(8);
    if (!(enable & 4)) {
        DrawLayer<kSplit>(2, false);
    }
    as(9);
    BlendSprites<kSplit>(3);
    as(10);
    if (!(enable & 8)) {
        DrawLayer<kSplit>(3, false);
    }
}

void SeibuSpi::Draw() {
    tap ? Compose<true>() : Compose<false>();
}

} // namespace spelunk

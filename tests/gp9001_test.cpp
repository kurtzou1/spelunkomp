// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The GP9001's sprite clock budget (machine/gp9001.h): the default 432 * 262 clocks (8 a list entry, 32 an 8 x 8
// piece), the opt-in override, and the counts of what a frame truncates (sprites cut short, pieces not drawn, enabled
// entries never started). Synthetic sprite lists only; no ROM.
//   ninja -C build/<game> gp9001-test && build/<game>/gp9001-test
#include "../machine/gp9001.h"

#include <cstdint>
#include <cstdio>
#include <vector>

using namespace spelunk;

namespace {

// 32 8 x 8 tiles: 0..3 blank (the layers' tile 0 would draw them otherwise), the rest a solid pixel value 1..15 (tile
// 4 is 1, tile 5 is 2, ...), so a piece's pen shows which tile drew it
constexpr uint32_t kTiles = 32;

uint8_t TilePixel(uint32_t tile) {
    return tile < 4 ? 0 : static_cast<uint8_t>((tile - 4) % 15 + 1);
}

struct Sprite {
    bool enabled;
    uint32_t code;
    uint8_t colour;
    int width, height; // (pixels, multiples of 8)
    int x, y;
};

Gp9001 MakeChip() {
    Gp9001 chip;
    chip.pixels.assign(kTiles * 64, 0);
    for (uint32_t tile = 0; tile < kTiles; tile++) {
        for (int i = 0; i < 64; i++) {
            chip.pixels[tile * 64 + i] = TilePixel(tile);
        }
    }
    chip.spriteScroll[0] = 0;
    chip.spriteScroll[1] = 0;
    return chip;
}

// The list written through the chip's own registers, as a game writes it; the entries after it stay blank (disabled)
void WriteSprites(Gp9001 &chip, const std::vector<Sprite> &sprites) {
    chip.Write(0x0, 0x1800, 0xFFFF);
    for (const Sprite &s : sprites) {
        const uint16_t attributes = static_cast<uint16_t>((s.enabled ? 0x8000u : 0u) | ((s.code >> 16) & 3u) |
                                                           (static_cast<uint32_t>(s.colour & 0x3F) << 2));
        const uint16_t word1 = static_cast<uint16_t>(s.code & 0xFFFF);
        const uint16_t word2 = static_cast<uint16_t>(((s.width / 8 - 1) & 0x0F) | ((s.x & 0x1FF) << 7));
        const uint16_t word3 = static_cast<uint16_t>(((s.height / 8 - 1) & 0x0F) | ((s.y & 0x1FF) << 7));
        chip.Write(0x4, attributes, 0xFFFF);
        chip.Write(0x4, word1, 0xFFFF);
        chip.Write(0x4, word2, 0xFFFF);
        chip.Write(0x4, word3, 0xFFFF);
    }
}

struct Counts {
    uint32_t drawn, truncated, notStarted, piecesDropped, clocks;
};

struct PixelCheck {
    int x, y;
    uint16_t pen;
};

uint16_t PenAt(const std::vector<uint16_t> &pens, int x, int y) {
    return pens[static_cast<size_t>(y) * Gp9001::kWidth + x];
}

bool CheckCase(const char *name, Gp9001 &chip, const Counts &want, const std::vector<PixelCheck> &pixels) {
    std::vector<uint16_t> pens(static_cast<size_t>(Gp9001::kWidth) * Gp9001::kHeight, 0);
    chip.LatchSprites();
    chip.DrawPens(pens.data());
    bool ok = true;
    auto eq = [&](const char *field, uint32_t got, uint32_t expected) {
        if (got != expected) {
            printf("FAIL %s: %s = %u (want %u)\n", name, field, got, expected);
            ok = false;
        }
    };
    eq("spritesDrawn", chip.spritesDrawn, want.drawn);
    eq("spritesTruncated", chip.spritesTruncated, want.truncated);
    eq("spritesNotStarted", chip.spritesNotStarted, want.notStarted);
    eq("spritePiecesDropped", chip.spritePiecesDropped, want.piecesDropped);
    eq("spriteClocksUsed", chip.spriteClocksUsed, want.clocks);
    if (chip.spriteClocksUsed > chip.SpriteClockBudget()) {
        printf("FAIL %s: spriteClocksUsed %u over budget %u\n", name, chip.spriteClocksUsed, chip.SpriteClockBudget());
        ok = false;
    }
    for (const PixelCheck &p : pixels) {
        const uint16_t got = PenAt(pens, p.x, p.y);
        if (got != p.pen) {
            printf("FAIL %s: pen (%d,%d) = 0x%03X (want 0x%03X)\n", name, p.x, p.y, got, p.pen);
            ok = false;
        }
    }
    return ok;
}

bool BudgetApi() {
    Gp9001 chip = MakeChip();
    bool ok = true;
    auto eq = [&](const char *field, uint32_t got, uint32_t expected) {
        if (got != expected) {
            printf("FAIL budget API: %s = %u (want %u)\n", field, got, expected);
            ok = false;
        }
    };
    eq("kDefaultSpriteClockBudget", Gp9001::kDefaultSpriteClockBudget, 432u * 262u);
    eq("SpriteClockBudget default", chip.SpriteClockBudget(), Gp9001::kDefaultSpriteClockBudget);
    chip.SetSpriteClockBudget(1234);
    eq("SpriteClockBudget set", chip.SpriteClockBudget(), 1234);
    chip.ResetSpriteClockBudget();
    eq("SpriteClockBudget reset", chip.SpriteClockBudget(), Gp9001::kDefaultSpriteClockBudget);
    chip.SetSpriteClockBudget(0);
    eq("SpriteClockBudget zero", chip.SpriteClockBudget(), 0);
    chip.ResetSpriteClockBudget();
    return ok;
}

bool DefaultBudget() {
    Gp9001 chip = MakeChip();
    const std::vector<Sprite> list = {
        {true, 4, 1, 16, 16, 16, 16},
        {false, 4, 1, 16, 16, 100, 100},
        {true, 4, 1, 16, 16, 40, 24},
        {true, 8, 2, 8, 8, 64, 32},
    };
    WriteSprites(chip, list);
    // All 256 list entries charge 8 clocks (the blank ones disabled) and the three sprites' 9 pieces 32 each:
    // 256 * 8 + 9 * 32 = 2336, well inside 432 * 262
    const Counts want{3, 0, 0, 0, 2336};
    const std::vector<PixelCheck> pixels = {
        {16, 16, 0x11}, {23, 23, 0x11}, {24, 16, 0x12}, {31, 23, 0x12},
        {16, 24, 0x13}, {23, 31, 0x13}, {24, 24, 0x14}, {31, 31, 0x14},
        {40, 24, 0x11}, {55, 39, 0x14},
        {64, 32, 0x25}, {71, 39, 0x25},
        {100, 100, 0},  {0, 0, 0},      {32, 16, 0},    {56, 24, 0},
        {63, 32, 0},    {72, 32, 0},
    };
    return CheckCase("default budget", chip, want, pixels);
}

bool DefaultBudgetTruncates() {
    Gp9001 chip = MakeChip();
    std::vector<Sprite> list(256, Sprite{true, 4, 1, 128, 128, 0, 0});
    list[13].colour = 2;
    WriteSprites(chip, list);
    // Each 128 x 128 sprite charges 8 + 256 * 32 = 8,200 clocks: 13 finish at 106,600; the 14th charges its entry
    // (106,608) and 205 pieces (6,560), reaching 113,168 of the default 432 * 262 = 113,184. Its 206th piece would be
    // 113,200, so 51 pieces of that sprite and the 242 enabled entries after it are left out.
    const Counts want{14, 1, 242, 51, 113168};
    const std::vector<PixelCheck> pixels = {
        // The 14th sprite's last drawn piece (index 204, row 12, column 12; tile (4 + 204) % 32 = 16) is colour 2
        {96, 96, 0x2D}, {103, 103, 0x2D},
        // Its next piece (205, tile 17) is not drawn: the 13th sprite's colour 1 is still there
        {104, 96, 0x1E}, {111, 103, 0x1E},
        // Its first piece was drawn over the earlier sprites too
        {0, 0, 0x21},
    };
    return CheckCase("default budget truncates", chip, want, pixels);
}

bool ListEntryExactBudget() {
    Gp9001 chip = MakeChip();
    const std::vector<Sprite> list = {
        {true, 4, 1, 16, 16, 16, 16},
        {true, 4, 1, 16, 16, 40, 24},
        {false, 4, 1, 16, 16, 100, 100},
        {true, 4, 1, 16, 16, 64, 32},
    };
    WriteSprites(chip, list);
    chip.SetSpriteClockBudget(8 + 4 * 32); // (136: entry 0 exactly, no clock left for entry 1)
    const Counts want{1, 0, 2, 0, 136};
    const std::vector<PixelCheck> pixels = {
        {16, 16, 0x11}, {24, 16, 0x12}, {16, 24, 0x13}, {24, 24, 0x14}, {31, 31, 0x14},
        {40, 24, 0},    {55, 39, 0},    {64, 32, 0},    {100, 100, 0},
    };
    return CheckCase("list entry exact budget", chip, want, pixels);
}

bool OneClockShort() {
    Gp9001 chip = MakeChip();
    const std::vector<Sprite> list = {
        {true, 4, 1, 16, 16, 16, 16},
        {true, 4, 1, 16, 16, 40, 24},
        {false, 4, 1, 16, 16, 100, 100},
        {true, 4, 1, 16, 16, 64, 32},
    };
    WriteSprites(chip, list);
    chip.SetSpriteClockBudget(8 + 4 * 32 - 1); // (135: the fourth piece would be 136)
    const Counts want{1, 1, 2, 1, 104};
    const std::vector<PixelCheck> pixels = {
        {16, 16, 0x11}, {23, 23, 0x11}, {24, 16, 0x12}, {31, 23, 0x12},
        {16, 24, 0x13}, {23, 31, 0x13},
        {24, 24, 0},    {27, 27, 0},    {31, 31, 0},
        {40, 24, 0},    {64, 32, 0},    {100, 100, 0},
    };
    return CheckCase("one clock short", chip, want, pixels);
}

bool PiecesDroppedAcrossRows() {
    Gp9001 chip = MakeChip();
    const std::vector<Sprite> list = {
        {true, 4, 1, 32, 16, 16, 16},
        {true, 4, 1, 8, 8, 100, 100},
    };
    WriteSprites(chip, list);
    chip.SetSpriteClockBudget(8 + 3 * 32); // (104: the entry and 3 of the sprite's 8 pieces)
    const Counts want{1, 1, 1, 5, 104};
    const std::vector<PixelCheck> pixels = {
        {16, 16, 0x11}, {24, 16, 0x12}, {32, 16, 0x13}, {39, 23, 0x13},
        {40, 16, 0},    {47, 23, 0},    {16, 24, 0},    {47, 39, 0},
        {100, 100, 0},
    };
    return CheckCase("pieces dropped across rows", chip, want, pixels);
}

bool BudgetMovesStop() {
    Gp9001 chip = MakeChip();
    const std::vector<Sprite> list = {
        {true, 4, 1, 8, 8, 8, 8},
        {true, 4, 1, 8, 8, 24, 8},
        {false, 4, 1, 8, 8, 100, 100},
        {true, 4, 1, 8, 8, 40, 8},
        {true, 4, 1, 8, 8, 56, 8},
    };
    WriteSprites(chip, list);
    bool ok = true;
    const PixelCheck s0{8, 8, 0x11}, s1{24, 8, 0x11}, s2{40, 8, 0x11}, s3{56, 8, 0x11};
    chip.SetSpriteClockBudget(40);
    ok &= CheckCase("budget 40", chip, {1, 0, 3, 0, 40}, {s0, {24, 8, 0}, {40, 8, 0}, {56, 8, 0}, {100, 100, 0}});
    chip.SetSpriteClockBudget(48);
    ok &= CheckCase("budget 48", chip, {2, 1, 2, 1, 48}, {s0, {24, 8, 0}, {40, 8, 0}, {56, 8, 0}});
    chip.SetSpriteClockBudget(95);
    ok &= CheckCase("budget 95", chip, {2, 0, 2, 0, 88}, {s0, s1, {40, 8, 0}, {56, 8, 0}});
    chip.SetSpriteClockBudget(96);
    ok &= CheckCase("budget 96", chip, {3, 1, 1, 1, 96}, {s0, s1, {40, 8, 0}, {56, 8, 0}});
    chip.SetSpriteClockBudget(135);
    ok &= CheckCase("budget 135", chip, {3, 0, 1, 0, 128}, {s0, s1, s2, {56, 8, 0}});
    chip.SetSpriteClockBudget(136);
    ok &= CheckCase("budget 136", chip, {4, 1, 0, 1, 136}, {s0, s1, s2, {56, 8, 0}});
    chip.SetSpriteClockBudget(168);
    ok &= CheckCase("budget 168", chip, {4, 0, 0, 0, 168}, {s0, s1, s2, s3});
    return ok;
}

bool DisabledEntryStops() {
    Gp9001 chip = MakeChip();
    const std::vector<Sprite> list = {
        {true, 4, 1, 8, 8, 8, 8},
        {false, 4, 1, 8, 8, 100, 100},
        {true, 4, 1, 8, 8, 24, 8},
    };
    WriteSprites(chip, list);
    chip.SetSpriteClockBudget(40); // (entry 0 exactly; entry 1, disabled, would be 8 more)
    const Counts want{1, 0, 1, 0, 40};
    return CheckCase("disabled entry stops", chip, want, {{8, 8, 0x11}, {24, 8, 0}, {100, 100, 0}});
}

bool ZeroBudget() {
    Gp9001 chip = MakeChip();
    const std::vector<Sprite> list = {
        {true, 4, 1, 8, 8, 8, 8},
        {false, 4, 1, 8, 8, 100, 100},
        {true, 4, 1, 8, 8, 24, 8},
    };
    WriteSprites(chip, list);
    chip.SetSpriteClockBudget(0);
    const Counts want{0, 0, 2, 0, 0};
    return CheckCase("budget 0", chip, want, {{8, 8, 0}, {24, 8, 0}, {100, 100, 0}});
}

} // namespace

int main() {
    const struct {
        const char *name;
        bool (*run)();
    } cases[] = {
        {"budget API", BudgetApi},
        {"default budget", DefaultBudget},
        {"default budget truncates", DefaultBudgetTruncates},
        {"list entry exact budget", ListEntryExactBudget},
        {"one clock short", OneClockShort},
        {"pieces dropped across rows", PiecesDroppedAcrossRows},
        {"budget moves stop", BudgetMovesStop},
        {"disabled entry stops", DisabledEntryStops},
        {"zero budget", ZeroBudget},
    };
    unsigned failed = 0;
    for (const auto &c : cases) {
        if (!c.run()) {
            failed++;
        }
    }
    const unsigned total = static_cast<unsigned>(sizeof cases / sizeof cases[0]);
    printf("gp9001-test: %u of %u cases right\n", total - failed, total);
    return failed ? 1 : 0;
}

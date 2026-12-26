#version 450
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The picture of one GP9001 chip (port/gpu_gp9001.cpp): for each screen pixel the three tile layers (each its scroll,
// banked tiles as the board's bank registers fetch them), the sprite buffer over them by priority, and the text layer
// over all (the row chosen for each line, its scroll, its tiles' pixels); the pen out, for the palette's lookup.
// machine/gp9001.cpp DrawPens is the same steps in C++, and the check compares the two.
layout(set = 2, binding = 0) uniform usampler2D ram;         // 256 words a row: vram, textRam, lineSelect, lineScroll
layout(set = 2, binding = 1) uniform usampler2D tiles;       // the chip's tiles, a byte a pixel, 64 a tile, 4096 a row
layout(set = 2, binding = 2) uniform usampler2D sprites;     // the sprite buffer (priority and pen, 0: none)
layout(set = 2, binding = 3) uniform usampler2D textPixels;  // the text layer's tiles, 4096 a row
layout(set = 3, binding = 0) uniform Params {
    ivec4 scroll[3];   // each layer's across and down (its scroll register sign-extended, plus the board's offset)
    ivec4 misc;        // x: the tiles' count (0: none), y: banked, z: the text layer on, w: its tiles' count
    ivec4 textInfo;    // x: where the text layer's first pixel sits against the picture's
    ivec4 banks[2];    // the eight tile banks (objectBank 0-7)
} u;
layout(location = 0) out uint o_pen;

const int kVram = 0, kTextRam = 0x2000, kLines = 0x3000, kLineScroll = 0x3800;

uint Word(int at) {
    return texelFetch(ram, ivec2(at & 255, at >> 8), 0).r;
}

int BankValue(int which) {
    const ivec4 b = u.banks[which >> 2];
    switch (which & 3) {
    case 0: return b.x;
    case 1: return b.y;
    case 2: return b.z;
    default: return b.w;
    }
}

void main() {
    const ivec2 at = ivec2(gl_FragCoord.xy);
    const int tileCount = u.misc.x;
    int pen = 0, pri = 0;
    // The three layers, back to front: a tile's priority is drawn over the same or less
    for (int layer = 0; layer < 3; layer++) {
        if (tileCount == 0) {
            continue;
        }
        const int sx = u.scroll[layer].x, sy = u.scroll[layer].y;
        const int ry = (at.y + sy) & 0x1FF, rx = (at.x + sx) & 0x1FF;
        const int index = kVram + layer * 0x800 + ((ry >> 4) * 32 + (rx >> 4)) * 2;
        const uint attributes = Word(index);
        const uint tile = Word(index + 1);
        uint piece = tile * 4u + uint(((ry >> 3) & 1) * 2 + ((rx >> 3) & 1));
        if (u.misc.y != 0) {
            const uint bank = uint(BankValue(int((piece >> 15) & 7u)));
            piece = (bank << 15) | (piece & 0x7FFFu);
        }
        piece %= uint(tileCount);
        const int i = int(piece) * 64 + (ry & 7) * 8 + (rx & 7);
        const uint pixel = texelFetch(tiles, ivec2(i & 4095, i >> 12), 0).r;
        if ((pixel & 15u) == 0u) {
            continue;
        }
        const int p = int((attributes >> 8) & 0x0Eu);
        if (p >= pri) {
            pen = int(((attributes & 0x7Fu) << 4) | pixel);
            pri = p;
        }
    }
    // The sprites' buffer over the layers: a sprite's priority is drawn over the same or less
    const uint sprite = texelFetch(sprites, at, 0).r;
    if (sprite != 0u) {
        const int spritePriority = int(sprite >> 12) & 15;
        if (spritePriority >= pri) {
            pen = int(sprite & 0xFFFu);
            pri = spritePriority;
        }
    }
    // The text layer, above everything
    if (u.misc.z != 0) {
        const int row = int(Word(kLines + at.y)) & 0xFF;
        const bool mirrored = (int(Word(kLines)) & 0x8000) == 0;
        const int sx = mirrored ? 319 - at.x : at.x;
        const int scrollX = int(Word(kLineScroll + row));
        const int rx = (sx - u.textInfo.x + scrollX) & 0x1FF;
        const uint entry = Word(kTextRam + (row >> 3) * 64 + (rx >> 3));
        const uint tile = entry & 0x3FFu;
        if (tile < uint(u.misc.w)) {
            const int i = int(tile) * 64 + (row & 7) * 8 + (rx & 7);
            const uint pixel = texelFetch(textPixels, ivec2(i & 4095, i >> 12), 0).r;
            if ((pixel & 15u) != 0u) {
                pen = int(0x400u + ((entry >> 10) << 4) + pixel);
            }
        }
    }
    o_pen = uint(pen);
}

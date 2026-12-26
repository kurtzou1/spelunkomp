#version 450
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// A piece of a GP9001's sprite on this screen pixel: its pixel from the chip's tile bytes (its low four bits 0:
// transparent), and the sprite buffer's value: the priority (bits 12-15) and the pen (bits 0-11). A pixel that drew is
// never 0, as its low four bits are not 0; the cleared buffer's 0 is no sprite.
layout(set = 2, binding = 0) uniform usampler2D pixels; // the chip's tiles, a byte a pixel, 64 a tile, 4096 a row
layout(location = 0) flat in ivec4 v_piece; // x y tile packed (bit 0 across, bit 1 down, bits 2-5 priority, bits 6-17 pen base)
layout(location = 0) out uint o_pixel;

void main() {
    const ivec2 at = ivec2(gl_FragCoord.xy);
    const int packed = v_piece.w;
    const bool flipX = (packed & 1) != 0, flipY = (packed & 2) != 0;
    const int dx = at.x - v_piece.x, dy = at.y - v_piece.y;
    const int x = flipX ? 7 - dx : dx, y = flipY ? 7 - dy : dy;
    const int i = v_piece.z * 64 + y * 8 + x;
    const uint pixel = texelFetch(pixels, ivec2(i & 4095, i >> 12), 0).r;
    if ((pixel & 15u) == 0u) {
        discard;
    }
    const uint penBase = uint((packed >> 6) & 0xFFF);
    const uint priority = uint((packed >> 2) & 15);
    o_pixel = (priority << 12) | (penBase | pixel);
}

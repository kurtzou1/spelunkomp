#version 450
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The sprites of a GP9001 (port/gpu_gp9001.cpp): one quad for each 8 x 8 piece the chip's list draws, in the list's
// order. The depth test keeps the highest priority, and the latest piece where priorities are equal, as the chip's
// draw does (machine/gp9001.cpp DrawPens).
layout(set = 0, binding = 0) uniform isampler2D sprites; // each piece in a texel: x y tile packed
layout(set = 1, binding = 0) uniform Params {
    ivec4 screen; // x: the screen's width (320), y: its height (240)
} u;
layout(location = 0) flat out ivec4 v_piece;

void main() {
    const int n = gl_VertexIndex / 6, corner = gl_VertexIndex % 6;
    const ivec4 piece = texelFetch(sprites, ivec2(n & 4095, n >> 12), 0);
    v_piece = piece;
    const int x0 = max(piece.x, 0), y0 = max(piece.y, 0);
    const int x1 = min(piece.x + 8, u.screen.x), y1 = min(piece.y + 8, u.screen.y);
    // (the corners of two triangles; none at all where the piece misses the screen)
    const bool right = corner == 1 || corner == 3 || corner == 4, down = corner == 2 || corner == 4 || corner == 5;
    vec2 p = vec2(right ? x1 : x0, down ? y1 : y0);
    if (x1 <= x0 || y1 <= y0) {
        p = vec2(0.0);
    }
    // (the depth key: the priority above, then the piece's place in the frame; the largest wins. 3,536 pieces at most,
    // so the lower 12 bits hold the place)
    const int priority = (piece.w >> 2) & 15;
    const int key = (priority << 12) | (n + 1);
    const float depth = (float(key) + 0.5) / 65536.0;
    gl_Position = vec4(p.x / (float(u.screen.x) * 0.5) - 1.0, 1.0 - p.y / (float(u.screen.y) * 0.5), depth, 1.0);
}

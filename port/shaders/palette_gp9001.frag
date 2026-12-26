#version 450
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The picture of Toaplan's second board (port/gpu_gp9001.cpp): on a two-chip board the two GP9001s' pens mixed as the
// board mixes them (machine/toaplan2_batsugun.cpp BatsugunDraw), then the palette's colour for the pen (machine/
// gp9001.cpp Colours: the 4,096 colours the board's CPU worked out, with the bullets' tinted half).
layout(set = 2, binding = 0) uniform usampler2D pens;   // the first chip's pen for each pixel
layout(set = 2, binding = 1) uniform usampler2D pens2;  // the second chip's (a two-chip board's)
layout(set = 2, binding = 2) uniform sampler2D palette; // 4,096 RGBA colours, 64 a row
layout(set = 3, binding = 0) uniform Params {
    ivec4 mix; // x: 0 one chip (as V-Five's board), 1 Dogyuun's mix, 2 Batsugun's mix
} u;
layout(location = 0) out vec4 o_colour;

void main() {
    const ivec2 at = ivec2(gl_FragCoord.xy);
    int pen = int(texelFetch(pens, at, 0).r);
    if (u.mix.x != 0) {
        const int second = int(texelFetch(pens2, at, 0).r);
        if (u.mix.x == 1) {
            // (Dogyuun: the first chip's drawn over the second's)
            if ((pen & 0x000F) == 0) {
                pen = second;
            }
        } else {
            // (Batsugun: the second's where it has something, the first has nothing there, or the first's priority
            // bits are higher)
            if ((second & 0x000F) != 0 && ((pen & 0x000F) == 0 || (pen & 0x0780) > (second & 0x0780))) {
                pen = second;
            }
        }
    }
    const int index = pen & 0xFFF;
    o_colour = texelFetch(palette, ivec2(index & 63, index >> 6), 0);
}

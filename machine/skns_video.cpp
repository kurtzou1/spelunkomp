// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// Kaneko Super Nova video (VIEWIII-A tilemaps with ROZ + line/column scroll, palette brightness/alpha, and
// SPCII-A/B Kaneko RLE-compressed scaling sprites). Follows MAME's suprnova_v.cpp and kaneko_rlespr.cpp
// (BSD-3-Clause, David Haywood, Sylvain Glaize, Paul Priest, Olivier Galibert).
#include "skns.h"

#include <algorithm>
#include <cstring>

namespace spelunk {

namespace {
inline int Pal5Bit(uint32_t v) {
    v &= 0x1Fu;
    return static_cast<int>((v << 3) | (v >> 2));
}

inline int32_t Sext19(uint32_t v) {
    v &= 0x7FFFFu;
    if (v & 0x40000u) {
        v |= 0xFFF80000u;
    }
    return static_cast<int32_t>(v);
}

// Zooming sprite blitters (16.16 fixed-point source/dest stepping, matching MAME's kaneko_rlespr.cpp)
template <bool FlipX, bool FlipY>
void BlitZoom(uint16_t *bitmap, const uint8_t *src, int x, int y, int sx, int sy,
              uint16_t zx_m, uint16_t zx_s, uint16_t zy_m, uint16_t zy_s, uint16_t colour) {
    const uint32_t zxs = 0x10000u - zx_m;
    const uint32_t zxd = 0x10000u - zx_s;
    const uint32_t zys = 0x10000u - zy_m;
    const uint32_t zyd = 0x10000u - zy_s;
    const int stepSpr = sx;

    constexpr int kMinX = 0;
    constexpr int kMaxX = Skns::kWidth << 16;
    constexpr int kMinY = 0;
    constexpr int kMaxY = Skns::kHeight << 16;

    const uint32_t sxFixed = static_cast<uint32_t>(sx) << 16;
    const uint32_t syFixed = static_cast<uint32_t>(sy) << 16;
    x <<= 10;
    y <<= 10;

    uint32_t bxs = 0, bys = 0;
    if constexpr (!FlipX) {
        if (x < kMinX) {
            do {
                bxs += zxs;
                x += static_cast<int>(zxd);
            } while (x < kMinX && bxs < sxFixed);
        }
    } else {
        if (x >= kMaxX) {
            do {
                bxs += zxs;
                x -= static_cast<int>(zxd);
            } while (x >= kMaxX && bxs < sxFixed);
        }
    }
    if constexpr (!FlipY) {
        if (y < kMinY) {
            do {
                bys += zys;
                y += static_cast<int>(zyd);
            } while (y < kMinY && bys < syFixed);
            src += (bys >> 16) * stepSpr;
        }
    } else {
        if (y >= kMaxY) {
            do {
                bys += zys;
                y -= static_cast<int>(zyd);
            } while (y >= kMaxY && bys < syFixed);
            src += (bys >> 16) * stepSpr;
        }
    }

    uint32_t ys = bys;
    int yd = y;
    while (ys < syFixed && (FlipY ? (yd >= kMinY) : (yd < kMaxY))) {
        const int py = yd >> 16;
        uint16_t *dstRow = (py >= 0 && py < Skns::kHeight) ? &bitmap[py * 512] : nullptr;
        uint32_t xs = bxs;
        int xd = x;
        while (xs < sxFixed && (FlipX ? (xd >= kMinX) : (xd < kMaxX))) {
            if (dstRow) {
                const uint8_t val = src[(xs >> 16) & 0x3Fu];
                if (val) {
                    const int px = xd >> 16;
                    if (px >= 0 && px < Skns::kWidth) {
                        dstRow[px] = static_cast<uint16_t>(val + colour);
                    }
                }
            }
            const int old = xd;
            do {
                xs += zxs;
                if constexpr (!FlipX) {
                    xd += static_cast<int>(zxd);
                } else {
                    xd -= static_cast<int>(zxd);
                }
            } while (!((xd ^ old) & ~0xFFFF));
        }
        const int oldY = yd;
        uint32_t oldYs = ys;
        do {
            ys += zys;
            if constexpr (!FlipY) {
                yd += static_cast<int>(zyd);
            } else {
                yd -= static_cast<int>(zyd);
            }
        } while (!((yd ^ oldY) & ~0xFFFF));
        while ((ys ^ oldYs) & ~0xFFFFu) {
            src += stepSpr;
            oldYs += 0x10000u;
        }
    }
}
} // namespace

// ---------------------------------------------------------------------------------------------------------
// Palette & brightness

void Skns::PalRegsWrite(uint32_t offset, uint32_t data) {
    m_paletteUpdated = true;
    switch (offset) {
    case 0: // RWRA0 (sprites)
        if (m_useSpcBright != ((data & 1u) != 0)) {
            m_useSpcBright = (data & 1u) != 0;
            m_spcChanged = true;
        }
        m_altEnableSprites = (data & 0x100u) != 0;
        break;
    case 1: // RWRA1
        if (m_brightSpcG != (data & 0xFFu)) {
            m_brightSpcG = static_cast<uint8_t>(data & 0xFFu);
            m_spcChanged = true;
        }
        m_brightSpcGTrans = static_cast<uint8_t>((data >> 8) & 0xFFu);
        break;
    case 2: // RWRA2
        if (m_brightSpcR != (data & 0xFFu)) {
            m_brightSpcR = static_cast<uint8_t>(data & 0xFFu);
            m_spcChanged = true;
        }
        m_brightSpcRTrans = static_cast<uint8_t>((data >> 8) & 0xFFu);
        break;
    case 3: // RWRA3
        if (m_brightSpcB != (data & 0xFFu)) {
            m_brightSpcB = static_cast<uint8_t>(data & 0xFFu);
            m_spcChanged = true;
        }
        m_brightSpcBTrans = static_cast<uint8_t>((data >> 8) & 0xFFu);
        break;
    case 4: // RWRB0 (background)
        if (m_useV3Bright != ((data & 1u) != 0)) {
            m_useV3Bright = (data & 1u) != 0;
            m_v3Changed = true;
        }
        m_altEnableBg = (data & 0x100u) != 0;
        break;
    case 5: // RWRB1
        if (m_brightV3G != (data & 0xFFu)) {
            m_brightV3G = static_cast<uint8_t>(data & 0xFFu);
            m_v3Changed = true;
        }
        m_brightV3GTrans = static_cast<uint8_t>((data >> 8) & 0xFFu);
        break;
    case 6: // RWRB2
        if (m_brightV3R != (data & 0xFFu)) {
            m_brightV3R = static_cast<uint8_t>(data & 0xFFu);
            m_v3Changed = true;
        }
        m_brightV3RTrans = static_cast<uint8_t>((data >> 8) & 0xFFu);
        break;
    case 7: // RWRB3
        if (m_brightV3B != (data & 0xFFu)) {
            m_brightV3B = static_cast<uint8_t>(data & 0xFFu);
            m_v3Changed = true;
        }
        m_brightV3BTrans = static_cast<uint8_t>((data >> 8) & 0xFFu);
        break;
    default:
        break;
    }
}

void Skns::PaletteSetBrightness(uint32_t offset) {
    const uint32_t raw = paletteRam[offset];
    int b = Pal5Bit(raw >> 0);
    int g = Pal5Bit(raw >> 5);
    int r = Pal5Bit(raw >> 10);
    const uint32_t alphaBit = (raw & 0x8000u) ? 0x80000000u : 0u;

    const bool isSpc = offset < (0x40u * 256u);
    const bool useBright = isSpc ? m_useSpcBright : m_useV3Bright;
    if (useBright) {
        const int brB = isSpc ? m_brightSpcB : m_brightV3B;
        const int brG = isSpc ? m_brightSpcG : m_brightV3G;
        const int brR = isSpc ? m_brightSpcR : m_brightV3R;
        b = brB ? ((b * (brB + 1)) >> 8) : 0;
        g = brG ? ((g * (brG + 1)) >> 8) : 0;
        r = brR ? ((r * (brR + 1)) >> 8) : 0;
    }
    // Red in the low byte (matches Picture() / SDL ABGR8888); bit 31 holds the hardware alpha flag
    m_clut[offset] = alphaBit | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
}

void Skns::PaletteUpdate() {
    if (!m_paletteUpdated) {
        return;
    }
    if (m_spcChanged) {
        for (uint32_t i = 0; i < 0x4000u; i++) {
            PaletteSetBrightness(i);
        }
        m_spcChanged = false;
    }
    if (m_v3Changed) {
        for (uint32_t i = 0x4000u; i < 0x8000u; i++) {
            PaletteSetBrightness(i);
        }
        m_v3Changed = false;
    }
    m_paletteUpdated = false;
}

void Skns::RebuildPalette() {
    for (uint32_t i = 0; i < 0x8000u; i++) {
        PaletteSetBrightness(i);
    }
    m_spcChanged = m_v3Changed = m_paletteUpdated = false;
}

// ---------------------------------------------------------------------------------------------------------
// Kaneko RLE Compressed Sprite Engine (SPCII-A/B)

int Skns::RleDecode(int romoffset, int size) {
    if (spriteRom.empty()) {
        std::memset(m_decodeBuf.data(), 0, static_cast<size_t>(std::min(size, 0x10000)));
        return romoffset;
    }
    const size_t romMask = spriteRom.size() - 1;
    int decodeOffset = 0;
    while (size > 0) {
        uint8_t code = spriteRom[(romoffset++) & romMask];
        size -= (code & 0x7F) + 1;
        if (code & 0x80) {
            code &= 0x7F;
            do {
                m_decodeBuf[(decodeOffset++) & 0xFFFF] = spriteRom[(romoffset++) & romMask];
                code--;
            } while (code != 0xFF);
        } else {
            const uint8_t val = spriteRom[(romoffset++) & romMask];
            do {
                m_decodeBuf[(decodeOffset++) & 0xFFFF] = val;
                code--;
            } while (code != 0xFF);
        }
    }
    return static_cast<int>(romoffset & romMask);
}

void Skns::DrawSprites() {
    m_spriteBuf ^= 1;
    uint16_t *bmp = m_spriteBitmap[m_spriteBuf].data();

    const bool clearBitmap = (spcRegs[1] & 4u) == 0; // ~BIT(RWR1, 2)
    const bool disabled = (spcRegs[1] & 8u) != 0;    // BIT(RWR1, 3)

    if (clearBitmap) {
        for (int y = 0; y < kHeight; y++) {
            std::memset(&bmp[y * 512], 0, kWidth * sizeof(uint16_t));
        }
    }
    if (disabled) {
        return;
    }

    const bool groupEnable = (spcRegs[0] & 0x40u) != 0; // BIT(RWR0, 6)
    const uint8_t spriteFlip = static_cast<uint8_t>(spcRegs[1] & 3u);

    int16_t spriteYScroll = static_cast<int16_t>((spcRegs[2] & 0x7FFFu) << 1) >> 1;
    int16_t spriteXScroll = static_cast<int16_t>((spcRegs[4] & 0x7FFFu) << 1) >> 1;

    const int16_t groupX[4] = {
        static_cast<int16_t>(spcRegs[6] & 0xFFFFu),
        static_cast<int16_t>(spcRegs[8] & 0xFFFFu),
        static_cast<int16_t>(spcRegs[10] & 0xFFFFu),
        static_cast<int16_t>(spcRegs[12] & 0xFFFFu),
    };
    const int16_t groupY[4] = {
        static_cast<int16_t>(spcRegs[7] & 0xFFFFu),
        static_cast<int16_t>(spcRegs[9] & 0xFFFFu),
        static_cast<int16_t>(spcRegs[11] & 0xFFFFu),
        static_cast<int16_t>(spcRegs[13] & 0xFFFFu),
    };

    spriteXScroll = static_cast<int16_t>(spriteXScroll + (spriteKludgeX << 6));
    spriteYScroll = static_cast<int16_t>(spriteYScroll + (spriteKludgeY << 6));

    int pri = 0, colour = 0, endRomOffs = 0;
    int16_t xpos = 0, ypos = 0;

    const uint32_t *source = spriteram.data();
    const uint32_t *finish = source + spriteram.size();

    while (source < finish) {
        const uint32_t w0 = source[0];
        const uint32_t w1 = source[1];
        const uint32_t w2 = source[2];
        const uint32_t w3 = source[3];

        uint8_t xflip = (w0 >> 9) & 1u;
        uint8_t yflip = (w0 >> 8) & 1u;

        const int ysize = (static_cast<int>((w0 & 0x30000000u) >> 28) + 1) * 16;
        const int xsize = (static_cast<int>((w0 & 0x03000000u) >> 24) + 1) * 16;
        const int size = xsize * ysize;

        const uint8_t joint = static_cast<uint8_t>((w0 & 0x0000E000u) >> 13);
        if ((joint & 1u) == 0) {
            xpos = static_cast<int16_t>(w2 & 0xFFFFu);
            ypos = static_cast<int16_t>(w3 & 0xFFFFu);
            xpos = static_cast<int16_t>(xpos + spriteXScroll);
            ypos = static_cast<int16_t>(ypos + spriteYScroll);
            if (groupEnable) {
                const uint8_t grp = static_cast<uint8_t>((w0 & 0x00001800u) >> 11);
                xpos = static_cast<int16_t>(xpos + groupX[grp]);
                ypos = static_cast<int16_t>(ypos + groupY[grp]);
            }
        } else {
            xpos = static_cast<int16_t>(xpos + static_cast<int16_t>(w2 & 0xFFFFu));
            ypos = static_cast<int16_t>(ypos + static_cast<int16_t>(w3 & 0xFFFFu));
        }

        int sx = xpos;
        int sy = ypos;
        if (spriteFlip & 2u) {
            xflip ^= 1u;
            sx = (kWidth << 6) - sx;
        }
        if (spriteFlip & 1u) {
            yflip ^= 1u;
            sy = (kHeight << 6) - sy;
        }

        if ((joint & 2u) == 0) {
            colour = static_cast<int>(w0 & 0x3Fu);
        }

        int romoffset;
        if ((joint & 4u) == 0) {
            romoffset = static_cast<int>(w1 & 0x07FFFFFFu);
            pri = static_cast<int>((w0 & 0xC0u) >> 6);
        } else {
            romoffset = endRomOffs;
        }

        const bool grow = (w0 & 0x00800000u) != 0;
        uint16_t zoomx_m, zoomx_s, zoomy_m, zoomy_s;
        if (!grow) {
            zoomx_m = static_cast<uint16_t>((w2 & 0xFF000000u) >> 16);
            zoomx_s = static_cast<uint16_t>((w2 & 0x00FF0000u) >> 8);
            zoomy_m = static_cast<uint16_t>((w3 & 0xFF000000u) >> 16);
            zoomy_s = static_cast<uint16_t>((w3 & 0x00FF0000u) >> 8);
        } else {
            zoomx_m = 0;
            zoomx_s = static_cast<uint16_t>((w2 & 0xFFFF0000u) >> 16);
            zoomy_m = 0;
            zoomy_s = static_cast<uint16_t>((w3 & 0xFFFF0000u) >> 16);
        }

        endRomOffs = RleDecode(romoffset, size);

        const uint16_t outColour = static_cast<uint16_t>((colour << 8) | (pri << 14));
        if (zoomx_m || zoomx_s || zoomy_m || zoomy_s) {
            switch ((xflip << 1) | yflip) {
            case 0: BlitZoom<false, false>(bmp, m_decodeBuf.data(), sx, sy, xsize, ysize, zoomx_m, zoomx_s, zoomy_m, zoomy_s, outColour); break;
            case 1: BlitZoom<false, true>(bmp, m_decodeBuf.data(), sx, sy, xsize, ysize, zoomx_m, zoomx_s, zoomy_m, zoomy_s, outColour); break;
            case 2: BlitZoom<true, false>(bmp, m_decodeBuf.data(), sx, sy, xsize, ysize, zoomx_m, zoomx_s, zoomy_m, zoomy_s, outColour); break;
            case 3: BlitZoom<true, true>(bmp, m_decodeBuf.data(), sx, sy, xsize, ysize, zoomx_m, zoomx_s, zoomy_m, zoomy_s, outColour); break;
            }
        } else {
            sx >>= 6;
            sy >>= 6;
            const int startx = xflip ? (xsize - 1) : 0;
            const int incx = xflip ? -1 : 1;
            const int starty = yflip ? (ysize - 1) : 0;
            const int incy = yflip ? -1 : 1;
            if (xflip) sx -= xsize;
            if (yflip) sy -= ysize;

            for (int yy = 0, drawy = starty; yy < ysize; yy++, drawy += incy) {
                const int py = sy + drawy;
                if (py >= 0 && py < kHeight) {
                    uint16_t *dst = &bmp[py * 512];
                    const uint8_t *row = &m_decodeBuf[xsize * yy];
                    for (int xx = 0, drawx = startx; xx < xsize; xx++, drawx += incx) {
                        const int px = sx + drawx;
                        if (px >= 0 && px < kWidth) {
                            const uint8_t pix = row[xx];
                            if (pix) {
                                dst[px] = static_cast<uint16_t>(pix + outColour);
                            }
                        }
                    }
                }
            }
        }
        source += 4;
    }
}

// ---------------------------------------------------------------------------------------------------------
// VIEWIII-A Tilemaps (ROZ + row/column scroll) and final composition

void Skns::DrawTilemap(std::vector<uint16_t> &bmp, std::vector<uint8_t> &flags, int which) {
    const uint32_t regOffs = (which ? 0x34u : 0x10u) / 4u;
    if ((v3Regs[regOffs] & 1u) == 0) {
        return;
    }
    const bool wraparound = (v3Regs[regOffs] & 4u) == 0;
    const bool depth4 = ((v3Regs[3] >> (which ? 8 : 0)) & 1u) != 0;
    const bool columnScroll = ((v3Regs[3] >> (which ? 9 : 1)) & 1u) != 0;

    uint32_t startx = v3Regs[regOffs + 3] << 8;
    uint32_t starty = v3Regs[regOffs + 4] << 8;
    const int32_t incxx = Sext19(v3Regs[regOffs + 5]) << 8;
    const int32_t incxy = static_cast<int32_t>(v3Regs[regOffs + 6]) << 8;
    const int32_t incyx = static_cast<int32_t>(v3Regs[regOffs + 7]) << 8;
    const int32_t incyy = Sext19(v3Regs[regOffs + 8]) << 8;

    const uint32_t *tmap = tilemapRam[which].data();
    const uint32_t *scrollRam = &v3slcRam[which << 10];
    const std::vector<uint8_t> &tileData = which ? tiles1 : tiles0;
    if (tileData.empty()) {
        return;
    }
    const uint32_t tileBytes = depth4 ? 128u : 256u;
    const uint32_t tileCount = static_cast<uint32_t>(tileData.size() / tileBytes);
    if (tileCount == 0) {
        return;
    }

    constexpr uint32_t kMapMask = 1023u;
    constexpr uint32_t kSizeShifted = 1024u << 16;

    for (int y = 0; y < kHeight; y++) {
        uint32_t cx = startx;
        uint32_t cy = starty;
        uint16_t *dst = &bmp[y * kWidth];
        uint8_t *dstFlags = &flags[y * kWidth];

        for (int x = 0; x < kWidth; x++) {
            if (wraparound || (cx < kSizeShifted && cy < kSizeShifted)) {
                const uint32_t srcx = cx >> 16;
                const uint32_t srcy = cy >> 16;
                uint32_t mx, my;
                if (columnScroll) {
                    mx = srcx & kMapMask;
                    my = (srcy - scrollRam[srcx & 0x3FFu]) & kMapMask;
                } else {
                    mx = (srcx - scrollRam[srcy & 0x3FFu]) & kMapMask;
                    my = srcy & kMapMask;
                }
                const uint32_t tileIdx = ((my >> 4) << 6) | (mx >> 4);
                const uint32_t entry = tmap[tileIdx];
                const uint32_t code = (entry & 0x001FFFFFu) % tileCount;
                const uint32_t colr = (entry & 0x3F000000u) >> 24;
                const uint8_t pri = static_cast<uint8_t>((entry & 0x00E00000u) >> 21);
                uint32_t tx = mx & 15u;
                uint32_t ty = my & 15u;
                if (entry & 0x40000000u) tx ^= 15u; // FLIPX
                if (entry & 0x80000000u) ty ^= 15u; // FLIPY

                uint8_t pix;
                if (depth4) {
                    const uint8_t b = tileData[code * 128u + ty * 8u + (tx >> 1)];
                    pix = (tx & 1u) ? (b >> 4) : (b & 0x0Fu);
                } else {
                    pix = tileData[code * 256u + ty * 16u + tx];
                }
                dst[x] = static_cast<uint16_t>(0x4000u + (colr << 8) + pix);
                dstFlags[x] = pri;
            }
            cx += static_cast<uint32_t>(incxx);
            cy += static_cast<uint32_t>(incxy);
        }
        startx += static_cast<uint32_t>(incyx);
        starty += static_cast<uint32_t>(incyy);
    }
}

template <bool kSplit>
void Skns::Compose() {
    PaletteUpdate();

    std::fill(m_bgLower.begin(), m_bgLower.end(), 0);
    std::fill(m_bgFlagsLower.begin(), m_bgFlagsLower.end(), 0);
    std::fill(m_bgHigher.begin(), m_bgHigher.end(), 0);
    std::fill(m_bgFlagsHigher.begin(), m_bgFlagsHigher.end(), 0);

    const uint16_t tilemapPriA = static_cast<uint16_t>((v3Regs[4] >> 1) & 1u);
    const uint16_t tilemapPriB = static_cast<uint16_t>((v3Regs[13] >> 1) & 1u);

    if (m_altEnableBg) {
        DrawTilemap(m_bgLower, m_bgFlagsLower, 1);
        DrawTilemap(m_bgHigher, m_bgFlagsHigher, 0);
    }

    const uint32_t *clut = m_clut.data();
    const uint16_t *sprBmp = m_spriteBitmap[m_spriteBuf].data();

    if constexpr (kSplit) {
        tap->Begin(kWidth, kHeight);
        tap->backdrop = m_clut[0] & 0x00FFFFFFu;
    }
    for (int y = 0; y < kHeight; y++) {
        const uint16_t *src = &m_bgLower[y * kWidth];
        const uint8_t *srcFlags = &m_bgFlagsLower[y * kWidth];
        const uint16_t *src2 = &m_bgHigher[y * kWidth];
        const uint8_t *src2Flags = &m_bgFlagsHigher[y * kWidth];
        const uint16_t *src3 = &sprBmp[y * 512];
        uint32_t *dst = &m_picture[y * kWidth];

        for (int x = 0; x < kWidth; x++) {
            const uint16_t pendata = src[x] & 0x7FFFu;
            const uint16_t pendata2 = src2[x] & 0x7FFFu;
            const uint16_t pendata3 = m_altEnableSprites ? (src3[x] & 0x3FFFu) : 0u;

            const uint16_t pri = static_cast<uint16_t>(((srcFlags[x] & 7u) << 1) | tilemapPriB);
            const uint16_t pri2 = static_cast<uint16_t>(((src2Flags[x] & 7u) << 1) | tilemapPriA);
            const uint16_t pri3 = static_cast<uint16_t>(((src3[x] & 0xC000u) >> 12) + 3u);

            const bool penDraw = (pendata & 0xFFu) != 0;
            const bool pen2Draw = (pendata2 & 0xFFu) != 0;
            const bool pen3Draw = (pendata3 & 0xFFu) != 0;
            // (the scene's numbers, back to front: three times the priority, the sprites' level there before the tiles,
            // and of two tiles of one priority the higher map over the lower)
            if constexpr (kSplit) {
                const size_t at = static_cast<size_t>(y) * kWidth + x;
                if (penDraw) {
                    tap->Put(pri * 3 + 1, at, clut[pendata] & 0x00FFFFFFu);
                }
                if (pen2Draw) {
                    tap->Put(pri2 * 3 + 2, at, clut[pendata2] & 0x00FFFFFFu);
                }
                if (pen3Draw) {
                    tap->Put(pri3 * 3, at, clut[pendata3] & 0x00FFFFFFu);
                }
            }

            uint16_t bgPen = 0;
            uint16_t bgPri = 0;
            if (pri <= pri2) {
                if (pen2Draw) {
                    bgPen = pendata2;
                    bgPri = pri2;
                } else if (penDraw) {
                    bgPen = pendata;
                    bgPri = pri;
                } else {
                    bgPen = pendata2;
                    bgPri = 0;
                }
            } else {
                if (penDraw) {
                    bgPen = pendata;
                    bgPri = pri;
                } else if (pen2Draw) {
                    bgPen = pendata2;
                    bgPri = pri2;
                } else {
                    bgPen = 0;
                    bgPri = 0;
                }
            }

            uint32_t coldat = 0;
            if (pri3 > bgPri && pen3Draw) {
                coldat = clut[pendata3];
                if (coldat & 0x80000000u) {
                    const uint32_t srcCol = clut[bgPen & 0x7FFFu];
                    const uint32_t dstCol = coldat;
                    int r = static_cast<int>(srcCol & 0xFFu);
                    int g = static_cast<int>((srcCol >> 8) & 0xFFu);
                    int b = static_cast<int>((srcCol >> 16) & 0xFFu);
                    int r2 = static_cast<int>(dstCol & 0xFFu);
                    int g2 = static_cast<int>((dstCol >> 8) & 0xFFu);
                    int b2 = static_cast<int>((dstCol >> 16) & 0xFFu);
                    r2 = (r2 * m_brightSpcRTrans) >> 8;
                    g2 = (g2 * m_brightSpcGTrans) >> 8;
                    b2 = (b2 * m_brightSpcBTrans) >> 8;
                    r = std::min(r + r2, 255);
                    g = std::min(g + g2, 255);
                    b = std::min(b + b2, 255);
                    coldat = static_cast<uint32_t>(r | (g << 8) | (b << 16));
                }
            } else {
                coldat = clut[bgPen];
            }
            dst[x] = (coldat & 0x00FFFFFFu) | 0xFF000000u;
        }
    }
}

void Skns::Draw() {
    tap ? Compose<true>() : Compose<false>();
}

} // namespace spelunk

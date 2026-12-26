// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The native renderer of Toaplan's second board (docs/TOAPLAN2.md): the GP9001 video chip's state at the vertical blank
// (its memory, scroll registers, the sprite list copied at the last blank, the text layer and the palette) drawn by
// the GPU. Each chip's sprites go as quads in the list's order into a sprite buffer of priority and pen
// (port/shaders/sprites_gp9001.*), the depth test keeping the highest priority and the latest piece; then for each
// screen pixel the three tile layers, the sprite buffer and the text layer (compose_gp9001.frag); and the palette,
// with a two-chip board's mix before its lookup (palette_gp9001.frag). The software model (machine/gp9001.cpp) stays
// as the reference the check compares with.
#pragma once

#include "../machine/toaplan2.h"
#include "gpu_base.h"

#include <vector>

namespace spelunk {

class GpuGp9001 : public GpuBase {
public:
    ~GpuGp9001();
    // The board's tiles (from its set: they never change) go to the GPU here: the first chip's, and the second's on a
    // two-chip board
    bool Init(SDL_Window *window, const Toaplan2 &board);
    void Shutdown();

    // The picture of the board's chips as they are now (their memory and registers, the sprites on show)
    void Render(const Toaplan2 &board);

    // Shows the picture turned `turn` quarter turns clockwise in the rectangle given, in the window's real pixels, with
    // the overlay over it; or into pixels here, `width` x `height`
    void PresentScreen(int turn, const SDL_FRect &to);
    void ScreenToPixels(int turn, int width, int height, std::vector<uint32_t> &out);
    // The picture's 320 x 240 pixels, 32 bits each, red in the low byte
    void ReadScreen(uint32_t *out);
    // The same without waiting (the input lag readout's looks): started, and ended a frame on (GpuBase::StartRead)
    void StartScreenRead(int which);
    bool EndScreenRead(int which, uint32_t *out);

    // What the last Render drew (the checks): both chips' sprites added on a two-chip board
    uint32_t spritesDrawn = 0;

private:
    struct Chip {
        SDL_GPUTexture *tiles = nullptr;      // (static: the chip's tile bytes, a byte a pixel, 4096 a row)
        SDL_GPUTexture *textPixels = nullptr; // (the text layer's tiles: sent each frame, as RAM ones change)
        SDL_GPUTexture *ram = nullptr;        // 256 words a row: vram, textRam, lineSelect, lineScroll
        SDL_GPUTexture *spriteData = nullptr; // each 8 x 8 piece in a texel: x y tile packed
        SDL_GPUTexture *spriteBuffer = nullptr; // 320 x 240: priority (bits 12-15) and pen (bits 0-11)
        SDL_GPUTexture *pen = nullptr;        // 320 x 240: the composed pen
        int32_t tileCount = 0, textRows = 0;
        const uint8_t *tileSource = nullptr; // (the tile bytes `tiles` holds: a new board's are sent again)
        size_t tileBytes = 0;
        std::vector<int32_t> pieces; // the CPU's pieces of this frame, four ints each
        std::vector<uint16_t> ramWords; // the chip's memory and text registers, packed for the upload
        std::vector<uint8_t> textBytes; // the text layer's tiles, padded to whole rows for the upload
    };
    Chip m_chip[2];
    SDL_GPUTexture *m_palette = nullptr, *m_picture = nullptr, *m_depth = nullptr;
    SDL_GPUGraphicsPipeline *m_spritePipeline = nullptr, *m_composePipeline = nullptr, *m_palettePipeline = nullptr;
    SDL_GPUTextureFormat m_depthFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    std::vector<uint32_t> m_paletteColours;

    // A byte-a-pixel texture 4096 wide holding `bytes`, sent once; false (and nothing kept) if it would not make
    SDL_GPUTexture *MakePixels(const std::vector<uint8_t> &bytes, int &rows);
    // The chip's tile texture and tile count from `pixels` (made in Init, and again when another board's are put in)
    bool SetTiles(Chip &chip, const std::vector<uint8_t> &pixels, bool force);
    // The text layer's texture made for `bytes` (1 row when empty); true if it is there
    bool EnsureTextTexture(Chip &chip, size_t bytes);
    // The chip's drawn sprites as 8 x 8 pieces (x, y, tile, packed flags, priority and pen base), as DrawPens'
    // loop runs them; `drawn`: how many list entries the chip drew
    static void BuildPieces(const Gp9001 &chip, std::vector<int32_t> &out, uint32_t &drawn);
    // The chip's vram, textRam, lineSelect and lineScroll as the ram texture's rows
    static void PackRam(const Gp9001 &chip, uint16_t *out);
    SDL_GPUGraphicsPipeline *MakeSpritePipeline(SDL_GPUShader *vertex, SDL_GPUShader *fragment);
};

} // namespace spelunk

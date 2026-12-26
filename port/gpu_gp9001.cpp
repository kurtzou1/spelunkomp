// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
#include "gpu_gp9001.h"

#include "shaders.inc"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace spelunk {

namespace {
    constexpr int kW = Gp9001::kWidth, kH = Gp9001::kHeight;
    constexpr int kPixelsRow = 4096;              // the tile and text pixel textures' width
    constexpr int kRamWidth = 256, kRamRows = 57; // vram 32 rows, textRam 16, lineSelect 8, lineScroll 1
    constexpr int kRamWords = kRamWidth * kRamRows;
    constexpr int kPiecesRow = 4096;              // one texel a sprite piece: at most 3,536 a frame
    // (the offsets every Toaplan game's board adds to the scroll registers: as machine/gp9001.cpp)
    constexpr int kLayerDx[3] = {-0x1D6, -0x1D8, -0x1DA};
    constexpr int kLayerDy = -0x1EF;

    // The compose shader's uniforms (port/shaders/compose_gp9001.frag, std140: each row an ivec4)
    struct ComposeParams {
        int32_t scroll[3][4];
        int32_t misc[4];
        int32_t textInfo[4];
        int32_t banks[2][4];
    };
} // namespace

GpuGp9001::~GpuGp9001() {
    Shutdown();
}

void GpuGp9001::Shutdown() {
    if (!m_device) {
        return;
    }
    SDL_WaitForGPUIdle(m_device);
    for (Chip &chip : m_chip) {
        for (SDL_GPUTexture *t : {chip.tiles, chip.textPixels, chip.ram, chip.spriteData, chip.spriteBuffer, chip.pen}) {
            if (t) {
                SDL_ReleaseGPUTexture(m_device, t);
            }
        }
        chip.tiles = chip.textPixels = chip.ram = chip.spriteData = chip.spriteBuffer = chip.pen = nullptr;
        chip.tileCount = 0;
        chip.textRows = 0;
        chip.tileSource = nullptr;
        chip.tileBytes = 0;
        chip.pieces.clear();
        chip.ramWords.clear();
        chip.textBytes.clear();
    }
    for (SDL_GPUTexture *t : {m_palette, m_picture, m_depth}) {
        if (t) {
            SDL_ReleaseGPUTexture(m_device, t);
        }
    }
    for (SDL_GPUGraphicsPipeline *p : {m_spritePipeline, m_composePipeline, m_palettePipeline}) {
        if (p) {
            SDL_ReleaseGPUGraphicsPipeline(m_device, p);
        }
    }
    m_palette = m_picture = m_depth = nullptr;
    m_spritePipeline = m_composePipeline = m_palettePipeline = nullptr;
    m_depthFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_paletteColours.clear();
    Close();
}

SDL_GPUTexture *GpuGp9001::MakePixels(const std::vector<uint8_t> &bytes, int &rows) {
    rows = std::max(1, static_cast<int>((bytes.size() + kPixelsRow - 1) / kPixelsRow));
    SDL_GPUTexture *texture = MakeTexture(SDL_GPU_TEXTUREFORMAT_R8_UINT, kPixelsRow, rows, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (!texture) {
        return nullptr;
    }
    // (a slice of rows at a time through a transfer buffer of its own: the sprites' tiles are many megabytes)
    constexpr int kSliceRows = 256;
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = static_cast<uint32_t>(kSliceRows * kPixelsRow);
    SDL_GPUTransferBuffer *slice = SDL_CreateGPUTransferBuffer(m_device, &info);
    if (!slice) {
        SDL_ReleaseGPUTexture(m_device, texture);
        return nullptr;
    }
    for (int row = 0; row < rows; row += kSliceRows) {
        const int count = std::min(kSliceRows, rows - row);
        const size_t from = static_cast<size_t>(row) * kPixelsRow, want = static_cast<size_t>(count) * kPixelsRow;
        const size_t have = from < bytes.size() ? std::min(want, bytes.size() - from) : 0;
        uint8_t *to = static_cast<uint8_t *>(SDL_MapGPUTransferBuffer(m_device, slice, true));
        if (!to) {
            SDL_ReleaseGPUTransferBuffer(m_device, slice);
            SDL_ReleaseGPUTexture(m_device, texture);
            return nullptr;
        }
        if (have) {
            std::memcpy(to, bytes.data() + from, have);
        }
        std::memset(to + have, 0, want - have);
        SDL_UnmapGPUTransferBuffer(m_device, slice);
        SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureTransferInfo source{};
        source.transfer_buffer = slice;
        source.pixels_per_row = kPixelsRow;
        source.rows_per_layer = static_cast<Uint32>(count);
        SDL_GPUTextureRegion region{};
        region.texture = texture;
        region.y = static_cast<Uint32>(row);
        region.w = kPixelsRow;
        region.h = static_cast<Uint32>(count);
        region.d = 1;
        SDL_UploadToGPUTexture(copy, &source, &region, false);
        SDL_EndGPUCopyPass(copy);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    SDL_ReleaseGPUTransferBuffer(m_device, slice);
    return texture;
}

bool GpuGp9001::SetTiles(Chip &chip, const std::vector<uint8_t> &pixels, bool force) {
    chip.tileCount = static_cast<int32_t>(pixels.size() / 64);
    const uint8_t *source = pixels.empty() ? nullptr : pixels.data();
    if (!force && chip.tiles && chip.tileSource == source && chip.tileBytes == pixels.size()) {
        return true;
    }
    if (chip.tiles) {
        SDL_WaitForGPUIdle(m_device); // (another board's tiles: a reset, not each frame)
        SDL_ReleaseGPUTexture(m_device, chip.tiles);
        chip.tiles = nullptr;
    }
    int rows = 0;
    chip.tiles = MakePixels(pixels, rows);
    chip.tileSource = source;
    chip.tileBytes = pixels.size();
    if (!chip.tiles) {
        fprintf(stderr, "gpu: tile texture: %s\n", SDL_GetError());
        return false;
    }
    return true;
}

bool GpuGp9001::EnsureTextTexture(Chip &chip, size_t bytes) {
    const int rows = std::max(1, static_cast<int>((bytes + kPixelsRow - 1) / kPixelsRow));
    if (chip.textPixels && chip.textRows == rows) {
        return true;
    }
    if (chip.textPixels) {
        SDL_WaitForGPUIdle(m_device); // (the RAM text tiles' size changed: not each frame)
        SDL_ReleaseGPUTexture(m_device, chip.textPixels);
        chip.textPixels = nullptr;
    }
    chip.textRows = rows;
    chip.textPixels = MakeTexture(SDL_GPU_TEXTUREFORMAT_R8_UINT, kPixelsRow, rows, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (!chip.textPixels) {
        fprintf(stderr, "gpu: text texture: %s\n", SDL_GetError());
        return false;
    }
    return true;
}

SDL_GPUGraphicsPipeline *GpuGp9001::MakeSpritePipeline(SDL_GPUShader *vertex, SDL_GPUShader *fragment) {
    SDL_GPUColorTargetDescription target{};
    target.format = SDL_GPU_TEXTUREFORMAT_R16_UINT;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertex;
    info.fragment_shader = fragment;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.rasterizer_state.enable_depth_clip = true;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = m_depthFormat;
    info.target_info.has_depth_stencil_target = true;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = true;
    info.depth_stencil_state.enable_stencil_test = false;
    info.depth_stencil_state.compare_mask = 0xFF;
    info.depth_stencil_state.write_mask = 0xFF;
    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(m_device, &info);
    if (!pipeline) {
        fprintf(stderr, "gpu: pipeline: %s\n", SDL_GetError());
    }
    return pipeline;
}

bool GpuGp9001::Init(SDL_Window *window, const Toaplan2 &board) {
    if (!Open(window)) {
        return false;
    }
    // (the depth test's target: 32-bit float when there, else 24 or 16 bits, all of which hold the depth keys apart)
    const SDL_GPUTextureFormat depthFormats[3] = {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
                                                  SDL_GPU_TEXTUREFORMAT_D16_UNORM};
    for (int n = 0; n < 3 && m_depthFormat == SDL_GPU_TEXTUREFORMAT_INVALID; n++) {
        if (SDL_GPUTextureSupportsFormat(m_device, depthFormats[n], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
            m_depthFormat = depthFormats[n];
        }
    }
    const Gp9001 *chips[2] = {&board.video, &board.video2};
    for (int c = 0; c < 2; c++) {
        m_chip[c].ramWords.assign(kRamWords, 0);
        SetTiles(m_chip[c], chips[c]->pixels, true);
    }
    const SDL_GPUTextureUsageFlags sampled = SDL_GPU_TEXTUREUSAGE_SAMPLER, target = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    for (int c = 0; c < 2; c++) {
        Chip &chip = m_chip[c];
        chip.ram = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kRamWidth, kRamRows, sampled);
        chip.spriteData = MakeTexture(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT, kPiecesRow, 1, sampled);
        chip.spriteBuffer = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kW, kH, sampled | target);
        chip.pen = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kW, kH, sampled | target);
        EnsureTextTexture(chip, chips[c]->textPixels.size());
    }
    m_palette = MakeTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 64, 64, sampled);
    m_picture = MakeTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, kW, kH, sampled | target);
    if (m_depthFormat != SDL_GPU_TEXTUREFORMAT_INVALID) {
        m_depth = MakeTexture(m_depthFormat, kW, kH, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
    }
    m_paletteColours.assign(0x1000, 0);

    SDL_GPUShader *spriteVertex = MakeShader(k_sprites_gp9001_vert_spirv, sizeof k_sprites_gp9001_vert_spirv, k_sprites_gp9001_vert_msl, false, 1, 1);
    SDL_GPUShader *sprite = MakeShader(k_sprites_gp9001_frag_spirv, sizeof k_sprites_gp9001_frag_spirv, k_sprites_gp9001_frag_msl, true, 1, 0);
    SDL_GPUShader *compose = MakeShader(k_compose_gp9001_frag_spirv, sizeof k_compose_gp9001_frag_spirv, k_compose_gp9001_frag_msl, true, 4, 1);
    SDL_GPUShader *palette = MakeShader(k_palette_gp9001_frag_spirv, sizeof k_palette_gp9001_frag_spirv, k_palette_gp9001_frag_msl, true, 3, 1);
    SDL_GPUShader *screen = MakeShader(k_screen_tp2_frag_spirv, sizeof k_screen_tp2_frag_spirv, k_screen_tp2_frag_msl, true, 1, 1);
    bool ok = m_depthFormat != SDL_GPU_TEXTUREFORMAT_INVALID && m_chip[0].tiles && m_chip[1].tiles && m_chip[0].ram && m_chip[1].ram &&
              m_chip[0].spriteData && m_chip[1].spriteData && m_chip[0].spriteBuffer && m_chip[1].spriteBuffer && m_chip[0].pen &&
              m_chip[1].pen && m_chip[0].textPixels && m_chip[1].textPixels && m_palette && m_picture && m_depth && spriteVertex && sprite &&
              compose && palette && screen;
    if (ok) {
        m_spritePipeline = MakeSpritePipeline(spriteVertex, sprite);
        m_composePipeline = MakePipeline(m_fullVertex, compose, SDL_GPU_TEXTUREFORMAT_R16_UINT);
        m_palettePipeline = MakePipeline(m_fullVertex, palette, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
        // (the base keeps the screen's shader: the window's pipeline, made again for another window)
        const bool screenOk = SetScreenShader(screen);
        screen = nullptr;
        ok = m_spritePipeline && m_composePipeline && m_palettePipeline && screenOk;
    }
    for (SDL_GPUShader *s : {spriteVertex, sprite, compose, palette, screen}) {
        if (s) {
            SDL_ReleaseGPUShader(m_device, s);
        }
    }
    if (!ok) {
        fprintf(stderr, "gpu: could not be set up: %s\n", SDL_GetError());
        Shutdown();
        return false;
    }
    return true;
}

void GpuGp9001::BuildPieces(const Gp9001 &chip, std::vector<int32_t> &out, uint32_t &drawnOut) {
    out.clear();
    const uint32_t tiles = static_cast<uint32_t>(chip.pixels.size() / 64);
    uint64_t clocks = 0;
    const uint64_t budget = chip.SpriteClockBudget();
    const uint16_t *list = chip.spriteBuffer.data();
    int oldX = -static_cast<int>(chip.spriteScroll[0]) & 0x1FF, oldY = -static_cast<int>(chip.spriteScroll[1]) & 0x1FF;
    uint32_t drawn = 0;
    for (unsigned offs = 0; offs < 0x400; offs += 4) {
        if (clocks + 8 > budget) {
            break;
        }
        clocks += 8;
        const uint16_t attributes = list[offs];
        if (!(attributes & 0x8000)) {
            continue;
        }
        drawn++;
        // (Sorcer Striker's board: each sprite a priority higher, 15 wrapping to 0)
        const uint8_t priority = static_cast<uint8_t>(((attributes >> 8) + (chip.spritePriorityUp ? 1 : 0)) & 0x0F);
        uint32_t code = (static_cast<uint32_t>(attributes & 3) << 16) | list[offs + 1];
        const uint32_t colour = (attributes >> 2) & 0x3F;
        const uint16_t bullet = chip.bulletTint && code < chip.bulletTiles.size() && chip.bulletTiles[code] ? 0x800 : 0;
        const int width = ((list[offs + 2] & 0x0F) + 1) * 8, height = ((list[offs + 3] & 0x0F) + 1) * 8;
        int bx, by;
        if (!(attributes & 0x4000)) {
            bx = ((list[offs + 2] >> 7) - chip.spriteScroll[0]) & 0x1FF;
            by = ((list[offs + 3] >> 7) - chip.spriteScroll[1]) & 0x1FF;
        } else {
            // (a sprite placed from the one before it)
            bx = (oldX + (list[offs + 2] >> 7)) & 0x1FF;
            by = (oldY + (list[offs + 3] >> 7)) & 0x1FF;
        }
        oldX = bx;
        oldY = by;
        bool flipX = attributes & 0x1000, flipY = attributes & 0x2000;
        if (flipX) {
            bx -= 7;
            if (bx >= 0x1C0) {
                bx -= 0x200;
            }
        } else if (bx >= 0x180) {
            bx -= 0x200;
        }
        if (flipY) {
            by -= 7;
            if (by >= 0x1C0) {
                by -= 0x200;
            }
        } else if (by >= 0x180) {
            by -= 0x200;
        }
        if (chip.flip[3] & 1) {
            bx = 320 - bx;
        }
        if (chip.flip[3] & 2) {
            by = 240 - by;
        }
        flipX ^= (chip.flip[3] & 1) != 0;
        flipY ^= (chip.flip[3] & 2) != 0;
        bool over = false;
        for (int dy = 0; dy < height && !over; dy += 8) {
            const int py = flipY ? by - dy : by + dy;
            for (int dx = 0; dx < width; dx += 8) {
                if (clocks + 32 > budget) {
                    over = true;
                    break;
                }
                clocks += 32;
                const int px = flipX ? bx - dx : bx + dx;
                if (tiles) {
                    // (the chip's banks fetch a piece where the board's registers say, at the time drawn)
                    const uint32_t piece = chip.banked ? (static_cast<uint32_t>(chip.objectBank[(code >> 15) & 7]) << 15) | (code & 0x7FFF) : code;
                    const int32_t tile = static_cast<int32_t>(piece % tiles);
                    const int32_t penBase = static_cast<int32_t>(bullet | (colour << 4));
                    const int32_t packed = (flipX ? 1 : 0) | (flipY ? 2 : 0) | (static_cast<int32_t>(priority) << 2) | (penBase << 6);
                    out.push_back(px);
                    out.push_back(py);
                    out.push_back(tile);
                    out.push_back(packed);
                    code++;
                }
            }
        }
        if (over) {
            break;
        }
    }
    drawnOut = drawn;
}

void GpuGp9001::PackRam(const Gp9001 &chip, uint16_t *out) {
    std::memset(out, 0, static_cast<size_t>(kRamWords) * 2);
    auto copy = [&](size_t at, const std::vector<uint16_t> &words, size_t most) {
        const size_t count = std::min(words.size(), most);
        if (count) {
            std::memcpy(out + at, words.data(), count * 2);
        }
    };
    copy(0x0000, chip.vram, 0x2000);
    copy(0x2000, chip.textRam, 0x1000);
    copy(0x3000, chip.lineSelect, 0x800);
    copy(0x3800, chip.lineScroll, 0x100);
}

void GpuGp9001::Render(const Toaplan2 &board) {
    if (!m_device) {
        return;
    }
    const int used = board.VideoChips() == 2 ? 2 : 1;
    const bool twoChips = used == 2;
    const Gp9001 *chips[2] = {&board.video, &board.video2};
    // (a board made anew at a reset has its own tile bytes: sent again when they are not the ones the GPU holds)
    for (int c = 0; c < used; c++) {
        if (!SetTiles(m_chip[c], chips[c]->pixels, false)) {
            return;
        }
    }
    uint32_t drawn[2] = {0, 0};
    BuildPieces(board.video, m_chip[0].pieces, drawn[0]);
    if (twoChips) {
        BuildPieces(board.video2, m_chip[1].pieces, drawn[1]);
    } else {
        m_chip[1].pieces.clear();
    }
    spritesDrawn = drawn[0] + (twoChips ? drawn[1] : 0u);

    for (int c = 0; c < used; c++) {
        Chip &chip = m_chip[c];
        PackRam(*chips[c], chip.ramWords.data());
        // (the text layer's tiles can change: RAM tiles on Batrider's, Truxton II's and FixEight's boards; sent each frame)
        const size_t textSize = chips[c]->textPixels.size();
        if (!EnsureTextTexture(chip, textSize)) {
            return;
        }
        chip.textBytes.assign(static_cast<size_t>(chip.textRows) * kPixelsRow, 0);
        if (textSize) {
            std::memcpy(chip.textBytes.data(), chips[c]->textPixels.data(), std::min(textSize, chip.textBytes.size()));
        }
    }
    // (the palette and the bullets' tint are the first chip's, on a two-chip board too: machine/toaplan2_batsugun.cpp)
    uint16_t palette[0x800] = {};
    if (!board.video.palette.empty()) {
        std::memcpy(palette, board.video.palette.data(), std::min<size_t>(board.video.palette.size(), 0x800) * 2);
    }
    Gp9001::PaletteColours(palette, m_paletteColours.data(), board.video.bulletTint);

    auto align512 = [](uint32_t bytes) { return (bytes + 511u) & ~511u; };
    uint32_t pieceOff[2] = {}, ramOff[2] = {}, textOff[2] = {};
    uint32_t total = 0;
    for (int c = 0; c < used; c++) {
        pieceOff[c] = total;
        total = align512(total + static_cast<uint32_t>(m_chip[c].pieces.size() * sizeof(int32_t)));
        ramOff[c] = total;
        total = align512(total + static_cast<uint32_t>(kRamWords) * 2);
        textOff[c] = total;
        total = align512(total + static_cast<uint32_t>(m_chip[c].textBytes.size()));
    }
    const uint32_t paletteOff = total;
    total = align512(total + 0x1000 * 4u);
    uint8_t *data = static_cast<uint8_t *>(MapUpload(total));
    if (!data) {
        fprintf(stderr, "gpu: upload: %s\n", SDL_GetError());
        return;
    }
    for (int c = 0; c < used; c++) {
        const Chip &chip = m_chip[c];
        if (!chip.pieces.empty()) {
            std::memcpy(data + pieceOff[c], chip.pieces.data(), chip.pieces.size() * sizeof(int32_t));
        }
        std::memcpy(data + ramOff[c], chip.ramWords.data(), static_cast<size_t>(kRamWords) * 2);
        std::memcpy(data + textOff[c], chip.textBytes.data(), chip.textBytes.size());
    }
    std::memcpy(data + paletteOff, m_paletteColours.data(), 0x1000 * 4u);
    SDL_UnmapGPUTransferBuffer(m_device, m_upload);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    for (int c = 0; c < used; c++) {
        Chip &chip = m_chip[c];
        const int pieces = static_cast<int>(chip.pieces.size() / 4);
        if (pieces > 0) {
            UploadRows(copy, chip.spriteData, 0, 0, pieces, 1, pieceOff[c]);
        }
        UploadRows(copy, chip.ram, 0, 0, kRamWidth, kRamRows, ramOff[c]);
        UploadRows(copy, chip.textPixels, 0, 0, kPixelsRow, chip.textRows, textOff[c]);
    }
    UploadRows(copy, m_palette, 0, 0, 64, 64, paletteOff);
    SDL_EndGPUCopyPass(copy);

    for (int c = 0; c < used; c++) {
        Chip &chip = m_chip[c];
        const int pieces = static_cast<int>(chip.pieces.size() / 4);
        // The sprite buffer: cleared (0: no sprite), the depth cleared to 0; each piece in the list's order, the
        // depth test keeping the highest priority and the latest piece
        SDL_GPUColorTargetInfo bufferInfo{};
        bufferInfo.texture = chip.spriteBuffer;
        bufferInfo.load_op = SDL_GPU_LOADOP_CLEAR;
        bufferInfo.store_op = SDL_GPU_STOREOP_STORE;
        bufferInfo.clear_color = {0, 0, 0, 0};
        SDL_GPUDepthStencilTargetInfo depthInfo{};
        depthInfo.texture = m_depth;
        depthInfo.clear_depth = 0.0f;
        depthInfo.load_op = SDL_GPU_LOADOP_CLEAR;
        depthInfo.store_op = SDL_GPU_STOREOP_STORE;
        depthInfo.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        depthInfo.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &bufferInfo, 1, &depthInfo);
        if (pieces > 0) {
            SDL_BindGPUGraphicsPipeline(pass, m_spritePipeline);
            const SDL_GPUTextureSamplerBinding dataBinding{chip.spriteData, m_nearest};
            const SDL_GPUTextureSamplerBinding pixelsBinding{chip.tiles, m_nearest};
            SDL_BindGPUVertexSamplers(pass, 0, &dataBinding, 1);
            SDL_BindGPUFragmentSamplers(pass, 0, &pixelsBinding, 1);
            const int32_t screen[4] = {kW, kH, 0, 0};
            SDL_PushGPUVertexUniformData(cmd, 0, screen, sizeof screen);
            SDL_DrawGPUPrimitives(pass, static_cast<uint32_t>(pieces) * 6, 1, 0, 0);
        }
        SDL_EndGPURenderPass(pass);

        // The chip's pen for each pixel: the three layers, the sprite buffer, the text layer
        ComposeParams p{};
        for (int layer = 0; layer < 3; layer++) {
            p.scroll[layer][0] = static_cast<int>(static_cast<int16_t>(chips[c]->scroll[layer][0])) + kLayerDx[layer];
            p.scroll[layer][1] = static_cast<int>(static_cast<int16_t>(chips[c]->scroll[layer][1])) + kLayerDy;
        }
        p.misc[0] = chip.tileCount;
        p.misc[1] = chips[c]->banked ? 1 : 0;
        p.misc[2] = chips[c]->hasText ? 1 : 0;
        p.misc[3] = static_cast<int32_t>(chips[c]->textPixels.size() / 64);
        p.textInfo[0] = chips[c]->textDx;
        for (int i = 0; i < 8; i++) {
            p.banks[i / 4][i % 4] = chips[c]->objectBank[i];
        }
        SDL_GPUColorTargetInfo penInfo{};
        penInfo.texture = chip.pen;
        penInfo.load_op = SDL_GPU_LOADOP_DONT_CARE;
        penInfo.store_op = SDL_GPU_STOREOP_STORE;
        pass = SDL_BeginGPURenderPass(cmd, &penInfo, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, m_composePipeline);
        const SDL_GPUTextureSamplerBinding composeBindings[4] = {
            {chip.ram, m_nearest}, {chip.tiles, m_nearest}, {chip.spriteBuffer, m_nearest}, {chip.textPixels, m_nearest}};
        SDL_BindGPUFragmentSamplers(pass, 0, composeBindings, 4);
        SDL_PushGPUFragmentUniformData(cmd, 0, &p, sizeof p);
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
    }

    // The palette: the two chips mixed on a two-chip board before the lookup
    const int32_t mix[4] = {board.VideoMix(), 0, 0, 0};
    SDL_GPUColorTargetInfo pictureInfo{};
    pictureInfo.texture = m_picture;
    pictureInfo.load_op = SDL_GPU_LOADOP_DONT_CARE;
    pictureInfo.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &pictureInfo, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, m_palettePipeline);
    const SDL_GPUTextureSamplerBinding paletteBindings[3] = {{m_chip[0].pen, m_nearest}, {m_chip[1].pen, m_nearest}, {m_palette, m_nearest}};
    SDL_BindGPUFragmentSamplers(pass, 0, paletteBindings, 3);
    SDL_PushGPUFragmentUniformData(cmd, 0, mix, sizeof mix);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    SubmitWork(cmd);
}

void GpuGp9001::PresentScreen(int turn, const SDL_FRect &to) {
    const int32_t params[4] = {turn, 0, 0, 0};
    Present(m_screenPipeline, m_picture, params, to, true);
}

void GpuGp9001::ScreenToPixels(int turn, int width, int height, std::vector<uint32_t> &out) {
    const int32_t params[4] = {turn, 0, 0, 0};
    PresentToPixels(m_screenPipeline, m_picture, params, width, height, out);
}

void GpuGp9001::ReadScreen(uint32_t *out) {
    Download(m_picture, 0, 0, kW, kH, out, kW * kH * 4);
}

void GpuGp9001::StartScreenRead(int which) {
    StartRead(which, m_picture, 0, 0, kW, kH, kW * kH * 4);
}

bool GpuGp9001::EndScreenRead(int which, uint32_t *out) {
    return EndRead(which, out, kW * kH * 4);
}

} // namespace spelunk

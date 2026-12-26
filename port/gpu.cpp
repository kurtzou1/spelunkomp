// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
#include "gpu.h"

#include "shaders.inc"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace spelunk {

namespace {
    constexpr int kW = Blitter::kVramWidth, kH = Blitter::kVramHeight;
    constexpr int kDataSize = 2048; // the draws' and the lists' textures are this wide and tall
    constexpr int kTileRows = 512; // the tiles' texture: kDataSize wide, this tall (a frame's passes' tiles one after another)
    constexpr int32_t kFromRoom = 1 << 11; // (beside NativeDraw's flags: a draw that reads Schedule's room, under VRAM)

} // namespace

Gpu::~Gpu() {
    Shutdown();
}

void Gpu::Shutdown() {
    if (!m_device) {
        return;
    }
    SDL_WaitForGPUIdle(m_device);
    DropVramAside();
    for (SDL_GPUTexture *&t : m_scratch) {
        if (t) {
            SDL_ReleaseGPUTexture(m_device, t);
            t = nullptr;
        }
    }
    for (SDL_GPUTexture *t : {m_vram, m_work, m_draws, m_tiles, m_lists}) {
        if (t) {
            SDL_ReleaseGPUTexture(m_device, t);
        }
    }
    for (SDL_GPUTexture *&t : m_backup) {
        if (t) {
            SDL_ReleaseGPUTexture(m_device, t);
            t = nullptr;
        }
    }
    for (SDL_GPUGraphicsPipeline *p : {m_listPipeline}) {
        if (p) {
            SDL_ReleaseGPUGraphicsPipeline(m_device, p);
        }
    }
    m_vram = m_work = m_draws = m_tiles = m_lists = nullptr;
    m_listPipeline = nullptr;
    Close();
}

bool Gpu::Init(SDL_Window *window) {
    if (!Open(window)) {
        return false;
    }
    const SDL_GPUTextureUsageFlags sampled = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    // (VRAM and the work texture take turns: both drawn into, both read)
    m_vram = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kW, kAllRows, sampled | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    m_work = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kW, kAllRows, sampled | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    m_draws = MakeTexture(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT, kDataSize, kDataSize, sampled);
    m_lists = MakeTexture(SDL_GPU_TEXTUREFORMAT_R32_INT, kDataSize, kDataSize, sampled);
    m_tiles = MakeTexture(SDL_GPU_TEXTUREFORMAT_R32G32_INT, kDataSize, kTileRows, sampled);
    SDL_GPUShader *list = MakeShader(k_list_frag_spirv, sizeof k_list_frag_spirv, k_list_frag_msl, true, 4, 1);
    SDL_GPUShader *screen = MakeShader(k_screen_frag_spirv, sizeof k_screen_frag_spirv, k_screen_frag_msl, true, 1, 1);
    bool ok = m_vram && m_work && m_draws && m_lists && m_tiles && list && screen;
    if (ok) {
        m_listPipeline = MakePipeline(m_fullVertex, list, SDL_GPU_TEXTUREFORMAT_R16_UINT);
        // (the base keeps the screen's shader: the window's pipeline, made again for another window)
        const bool screenOk = SetScreenShader(screen);
        screen = nullptr;
        ok = m_listPipeline && screenOk;
    }
    for (SDL_GPUShader *s : {list, screen}) {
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

namespace {
    // Sends `rows` rows of `width` texels (each `texel` bytes) from the transfer buffer to a texture
    void UploadFrom(SDL_GPUCopyPass *copy, SDL_GPUTransferBuffer *from, SDL_GPUTexture *to, int x, int y, int width, int rows, uint32_t offset = 0) {
        SDL_GPUTextureTransferInfo source{};
        source.transfer_buffer = from;
        source.offset = offset;
        source.pixels_per_row = static_cast<Uint32>(width);
        source.rows_per_layer = static_cast<Uint32>(rows);
        SDL_GPUTextureRegion region{};
        region.texture = to;
        region.x = static_cast<Uint32>(x);
        region.y = static_cast<Uint32>(y);
        region.w = static_cast<Uint32>(width);
        region.h = static_cast<Uint32>(rows);
        region.d = 1;
        // (never "cycled": that would throw the rest of the texture away, and VRAM keeps what is not written)
        SDL_UploadToGPUTexture(copy, &source, &region, false);
    }
    void CopyArea(SDL_GPUCopyPass *copy, SDL_GPUTexture *from, SDL_GPUTexture *to, int x, int y, int w, int h) {
        SDL_GPUTextureLocation a{}, b{};
        a.texture = from;
        b.texture = to;
        a.x = b.x = static_cast<Uint32>(x);
        a.y = b.y = static_cast<Uint32>(y);
        SDL_CopyGPUTextureToTexture(copy, &a, &b, static_cast<Uint32>(w), static_cast<Uint32>(h), 1, false);
    }
} // namespace

void Gpu::SetVram(const std::vector<uint16_t> &vram) {
    // (a transfer buffer of its own, let go afterwards: it is 64 MB, and the one for the frames' data stays small)
    const uint32_t bytes = static_cast<uint32_t>(vram.size() * 2);
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = bytes;
    SDL_GPUTransferBuffer *whole = SDL_CreateGPUTransferBuffer(m_device, &info);
    std::memcpy(SDL_MapGPUTransferBuffer(m_device, whole, false), vram.data(), bytes);
    SDL_UnmapGPUTransferBuffer(m_device, whole);
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    UploadFrom(copy, whole, m_vram, 0, 0, kW, kH);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(m_device, whole);
    m_staleAll = true; // (all of VRAM new: the work texture behind in all of it)
    for (int j = 0; j < kJournals; j++) {
        m_kept[j].clear();
        m_journal[j] = false;
    }
}

void Gpu::ReadAreas(const std::vector<VramArea> &areas, uint16_t *pixels) {
    uint32_t bytes = 0;
    for (const VramArea &a : areas) {
        bytes += static_cast<uint32_t>(a.w) * a.h * 2;
    }
    if (!bytes) {
        return;
    }
    if (bytes > m_downloadSize) {
        if (m_download) {
            SDL_ReleaseGPUTransferBuffer(m_device, m_download);
        }
        m_downloadSize = bytes;
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        info.size = bytes;
        m_download = SDL_CreateGPUTransferBuffer(m_device, &info);
    }
    // (all of them in one go: one wait for the GPU)
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    uint32_t at = 0;
    for (const VramArea &a : areas) {
        SDL_GPUTextureRegion region{};
        region.texture = m_vram;
        region.x = static_cast<Uint32>(a.x);
        region.y = static_cast<Uint32>(a.y);
        region.w = static_cast<Uint32>(a.w);
        region.h = static_cast<Uint32>(a.h);
        region.d = 1;
        SDL_GPUTextureTransferInfo to{};
        to.transfer_buffer = m_download;
        to.offset = at;
        to.pixels_per_row = static_cast<Uint32>(a.w);
        to.rows_per_layer = static_cast<Uint32>(a.h);
        SDL_DownloadFromGPUTexture(copy, &region, &to);
        at += static_cast<uint32_t>(a.w) * a.h * 2;
    }
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(m_device, true, &fence, 1);
    SDL_ReleaseGPUFence(m_device, fence);
    std::memcpy(pixels, SDL_MapGPUTransferBuffer(m_device, m_download, false), bytes);
    SDL_UnmapGPUTransferBuffer(m_device, m_download);
}

void Gpu::WriteAreas(const std::vector<VramArea> &areas, const uint16_t *pixels) {
    uint32_t bytes = 0;
    for (const VramArea &a : areas) {
        bytes += static_cast<uint32_t>(a.w) * a.h * 2;
    }
    if (!bytes) {
        return;
    }
    std::memcpy(MapUpload(bytes), pixels, bytes);
    SDL_UnmapGPUTransferBuffer(m_device, m_upload);
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    uint32_t at = 0;
    for (const VramArea &a : areas) {
        UploadRows(copy, m_vram, a.x, a.y, a.w, a.h, at);
        at += static_cast<uint32_t>(a.w) * a.h * 2;
        Stale({a.x, a.y, a.x + a.w - 1, a.y + a.h - 1});
    }
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
}

void Gpu::GetVram(std::vector<uint16_t> &vram) {
    vram.resize(static_cast<size_t>(kW) * kH);
    Download(m_vram, 0, 0, kW, kH, vram.data(), static_cast<uint32_t>(vram.size() * 2));
    // (64 MB that would otherwise stay: with rewind on, beside the timeline's own copy of VRAM, uncounted)
    ShrinkDownload(0);
}

void Gpu::ReadScreen(uint32_t scrollX, uint32_t scrollY, uint32_t *out) {
    // (the window's rows where they lie in VRAM; one that runs off an edge wraps, a column at a time)
    const int w = Blitter::kScreenWidth, h = Blitter::kScreenHeight;
    const int x = static_cast<int>(scrollX & (kW - 1)), y = static_cast<int>(scrollY & (kH - 1));
    std::vector<uint16_t> pixels(static_cast<size_t>(w) * h, 0);
    const int gotW = std::min(w, kW - x), gotH = std::min(h, kH - y);
    std::vector<uint16_t> part(static_cast<size_t>(gotW) * gotH);
    Download(m_vram, x, y, gotW, gotH, part.data(), static_cast<uint32_t>(part.size() * 2));
    for (int row = 0; row < gotH; row++) {
        std::memcpy(&pixels[static_cast<size_t>(row) * w], &part[static_cast<size_t>(row) * gotW], static_cast<size_t>(gotW) * 2);
    }
    for (size_t i = 0; i < pixels.size(); i++) {
        const uint16_t p = pixels[i];
        const uint32_t r = (p >> 10) & 0x1F, g = (p >> 5) & 0x1F, b = p & 0x1F;
        out[i] = 0xFF000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2);
    }
}

void Gpu::StartScreenRead(int which, uint32_t scrollX, uint32_t scrollY) {
    // (as ReadScreen reads it)
    const int x = static_cast<int>(scrollX & (kW - 1)), y = static_cast<int>(scrollY & (kH - 1));
    m_readW[which] = std::min(static_cast<int>(Blitter::kScreenWidth), kW - x);
    m_readH[which] = std::min(static_cast<int>(Blitter::kScreenHeight), kH - y);
    StartRead(which, m_vram, x, y, m_readW[which], m_readH[which], static_cast<uint32_t>(m_readW[which] * m_readH[which] * 2));
}

bool Gpu::EndScreenRead(int which, uint32_t *out) {
    const int w = Blitter::kScreenWidth, h = Blitter::kScreenHeight, gotW = m_readW[which], gotH = m_readH[which];
    std::vector<uint16_t> &part = m_readParts[which];
    part.resize(static_cast<size_t>(gotW) * gotH);
    if (!EndRead(which, part.data(), static_cast<uint32_t>(part.size() * 2))) {
        return false;
    }
    std::vector<uint16_t> pixels(static_cast<size_t>(w) * h, 0);
    for (int row = 0; row < gotH; row++) {
        std::memcpy(&pixels[static_cast<size_t>(row) * w], &part[static_cast<size_t>(row) * gotW], static_cast<size_t>(gotW) * 2);
    }
    for (size_t i = 0; i < pixels.size(); i++) {
        const uint16_t p = pixels[i];
        const uint32_t r = (p >> 10) & 0x1F, g = (p >> 5) & 0x1F, b = p & 0x1F;
        out[i] = 0xFF000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2);
    }
    return true;
}

// Run-ahead: an area about to be written is copied to the backup texture first (each journal's own). Only the part
// of it not kept already is copied: the first copy of a pixel holds what was there when the journal began, a second
// would not
void Gpu::Keep(SDL_GPUCommandBuffer *cmd, const Rect &written) {
    const Rect area{written.x0, written.y0, written.x1, std::min(written.y1, kH - 1)}; // (Schedule's room is no part of VRAM)
    for (int j = 0; j < kJournals; j++) {
        if (!m_journal[j] || area.y1 < area.y0) {
            continue;
        }
        // (what of the area is not inside an area already kept: split by the kept areas, simply)
        std::vector<Rect> left{area};
        for (const Rect &k : m_kept[j]) {
            std::vector<Rect> next;
            for (const Rect &r : left) {
                Without(r, k, next);
            }
            left.swap(next);
        }
        if (left.empty()) {
            continue;
        }
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        for (const Rect &r : left) {
            CopyArea(copy, m_vram, m_backup[j], r.x0, r.y0, r.x1 - r.x0 + 1, r.y1 - r.y0 + 1);
            m_kept[j].push_back(r);
        }
        SDL_EndGPUCopyPass(copy);
    }
}

void Gpu::BeginJournal(int which) {
    SDL_GPUTexture *&backup = m_backup[which];
    if (!backup) {
        backup = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kW, kH, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    }
    m_kept[which].clear();
    m_journal[which] = true;
}

void Gpu::EndJournal(int which) {
    m_kept[which].clear();
    m_journal[which] = false;
}

void Gpu::Rollback(int which) {
    if (!m_kept[which].empty()) {
        SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        for (const Rect &r : m_kept[which]) {
            CopyArea(copy, m_backup[which], m_vram, r.x0, r.y0, r.x1 - r.x0 + 1, r.y1 - r.y0 + 1);
            Stale(r);
        }
        SDL_EndGPUCopyPass(copy);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    EndJournal(which);
}

void Gpu::SetVramAside(int which) {
    const SDL_GPUTextureUsageFlags usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET; // (as m_vram's)
    if (!m_aside[which]) {
        m_aside[which] = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kW, kAllRows, usage);
        m_asideWork[which] = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kW, kAllRows, usage);
    }
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    CopyArea(copy, m_vram, m_aside[which], 0, 0, kW, kH);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    m_asideStale[which].clear();
    m_asideStaleAll[which] = true; // (its work texture brought whole at its first pass)
}

void Gpu::TradeVram(int which) {
    std::swap(m_vram, m_aside[which]);
    std::swap(m_work, m_asideWork[which]);
    std::swap(m_stale, m_asideStale[which]);
    std::swap(m_staleAll, m_asideStaleAll[which]);
}

void Gpu::DropVramAside() {
    if (!m_device) {
        return;
    }
    for (int i = 0; i < kAsides; i++) {
        for (SDL_GPUTexture **t : {&m_aside[i], &m_asideWork[i]}) {
            if (*t) {
                SDL_ReleaseGPUTexture(m_device, *t);
                *t = nullptr;
            }
        }
    }
}

// The data textures' room for a batch of passes (SPELUNK_GPU_SMALL_BATCHES: a few passes' worth, so a frame takes
// many batches: the check of Flush's way between them)
namespace {
    struct Room {
        size_t draws, lists, tiles;
    };
    const Room &BatchRoom() {
        static const Room room = getenv("SPELUNK_GPU_SMALL_BATCHES")
                                     ? Room{64, 4096, 512}
                                     : Room{static_cast<size_t>(kDataSize) * kDataSize / 2, static_cast<size_t>(kDataSize) * kDataSize,
                                            static_cast<size_t>(kDataSize) * kTileRows};
        return room;
    }
} // namespace

void Gpu::Stale(const Rect &area) {
    if (m_staleAll) {
        return;
    }
    // (a few areas, else the one around them all)
    if (m_stale.size() >= kAreasMost) {
        Rect all = area;
        for (const Rect &r : m_stale) {
            all = {std::min(all.x0, r.x0), std::min(all.y0, r.y0), std::max(all.x1, r.x1), std::max(all.y1, r.y1)};
        }
        m_stale.assign(1, all);
        return;
    }
    m_stale.push_back(area);
}

// A run of draws none of which reads what another of them writes: binned into tiles over the area they cover, the
// pass that draws them planned (Flush records it)
void Gpu::PlanDraws(const NativeDraw *draws, uint32_t count, bool join) {
    Rect area{kW, kAllRows, -1, -1};
    for (uint32_t i = 0; i < count; i++) {
        area.x0 = std::min(area.x0, draws[i].x0);
        area.y0 = std::min(area.y0, draws[i].y0);
        area.x1 = std::max(area.x1, draws[i].x1);
        area.y1 = std::max(area.y1, draws[i].y1);
    }
    area.x0 = std::max(area.x0, 0) & ~15; // (tiles start on the area's corner: whole tiles keep the sums simple)
    area.y0 = std::max(area.y0, 0) & ~15;
    area.x1 = std::min(area.x1, kW - 1);
    area.y1 = std::min(area.y1, kAllRows - 1);
    if (area.x1 < area.x0 || area.y1 < area.y0) {
        return;
    }
    const int tilesW = (area.x1 - area.x0) / 16 + 1, tilesH = (area.y1 - area.y0) / 16 + 1;
    const size_t tiles = static_cast<size_t>(tilesW) * tilesH;
    // Each tile's draws, in order: counted, then placed
    m_counts.assign(tiles, 0);
    auto each = [&](const NativeDraw &d, auto &&fn) {
        const int tx0 = (std::max(d.x0, area.x0) - area.x0) / 16, tx1 = (std::min(d.x1, area.x1) - area.x0) / 16;
        const int ty0 = (std::max(d.y0, area.y0) - area.y0) / 16, ty1 = (std::min(d.y1, area.y1) - area.y0) / 16;
        for (int ty = ty0; ty <= ty1; ty++) {
            for (int tx = tx0; tx <= tx1; tx++) {
                fn(static_cast<size_t>(ty) * tilesW + tx);
            }
        }
    };
    for (uint32_t i = 0; i < count; i++) {
        each(draws[i], [&](size_t tile) { m_counts[tile]++; });
    }
    size_t total = 0;
    for (uint32_t c : m_counts) {
        longestTile = std::max(longestTile, c);
        total += c;
    }
    const Room most{static_cast<size_t>(kDataSize) * kDataSize / 2, static_cast<size_t>(kDataSize) * kDataSize,
                    static_cast<size_t>(kDataSize) * kTileRows};
    if (m_planDraws.size() + count > most.draws || m_planLists.size() + total > most.lists || m_planTiles.size() / 2 + tiles > most.tiles) {
        fprintf(stderr, "gpu: a pass of %u draws is more than the renderer holds\n", count);
        return;
    }
    const size_t drawAt = m_planDraws.size(), listAt = m_planLists.size(), tileAt = m_planTiles.size() / 2;
    m_planDraws.insert(m_planDraws.end(), draws, draws + count);
    m_planTiles.resize((tileAt + tiles) * 2);
    size_t run = listAt;
    for (size_t t = 0; t < tiles; t++) {
        m_planTiles[(tileAt + t) * 2] = static_cast<int32_t>(run);
        m_planTiles[(tileAt + t) * 2 + 1] = static_cast<int32_t>(m_counts[t]);
        run += m_counts[t];
        m_counts[t] = 0;
    }
    m_planLists.resize(listAt + total);
    for (uint32_t i = 0; i < count; i++) {
        each(draws[i], [&](size_t tile) {
            m_planLists[static_cast<size_t>(m_planTiles[(tileAt + tile) * 2]) + m_counts[tile]++] = static_cast<int32_t>(drawAt + i);
        });
    }
    m_steps.push_back({false, area, tilesW, static_cast<uint32_t>(tileAt), 0, join});
    passes += join ? 0 : 1;
    drawsRun += count;
}

// The passes planned so far: their data sent in one copy pass, then each run, each into the texture that is not VRAM,
// which then is
void Gpu::Flush(SDL_GPUCommandBuffer *cmd) {
    if (m_steps.empty()) {
        return;
    }
    // (whole rows of each data texture, but of a first and only row just what is used; each part 512 bytes on, as
    // MapUpload's)
    auto part = [](size_t texels, size_t texel, int &width, int &rows) {
        rows = static_cast<int>((texels + kDataSize - 1) / kDataSize);
        width = rows == 1 ? static_cast<int>(texels) : kDataSize;
        return (static_cast<uint32_t>(width) * rows * texel + 511) / 512 * 512;
    };
    int drawW = 0, drawRows = 0, listW = 0, listRows = 0, tileW = 0, tileRows = 0;
    const uint32_t drawBytes = part(m_planDraws.size() * 2, 16, drawW, drawRows);
    const uint32_t listBytes = part(m_planLists.size(), 4, listW, listRows);
    const uint32_t tileBytes = part(m_planTiles.size() / 2, 8, tileW, tileRows);
    const uint32_t pixelBytes = static_cast<uint32_t>(m_pixels.size() * 2);
    uint8_t *data = static_cast<uint8_t *>(MapUpload(drawBytes + listBytes + tileBytes + pixelBytes));
    std::memcpy(data, m_planDraws.data(), m_planDraws.size() * sizeof(NativeDraw));
    std::memcpy(data + drawBytes, m_planLists.data(), m_planLists.size() * 4);
    std::memcpy(data + drawBytes + listBytes, m_planTiles.data(), m_planTiles.size() * 4);
    std::memcpy(data + drawBytes + listBytes + tileBytes, m_pixels.data(), pixelBytes);
    SDL_UnmapGPUTransferBuffer(m_device, m_upload);
    const uint32_t pixelsAt = drawBytes + listBytes + tileBytes;
    if (drawRows || listRows || tileRows) {
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        if (drawRows) {
            UploadRows(copy, m_draws, 0, 0, drawW, drawRows, 0);
        }
        if (listRows) {
            UploadRows(copy, m_lists, 0, 0, listW, listRows, drawBytes);
        }
        if (tileRows) {
            UploadRows(copy, m_tiles, 0, 0, tileW, tileRows, drawBytes + listBytes);
        }
        SDL_EndGPUCopyPass(copy);
    }
    for (size_t s = 0; s < m_steps.size(); s++) {
        const Step &step = m_steps[s];
        const Rect &a = step.area;
        const int w = a.x1 - a.x0 + 1, h = a.y1 - a.y0 + 1;
        if (step.upload) {
            Keep(cmd, a);
            SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
            UploadRows(copy, m_vram, a.x0, a.y0, w, h, pixelsAt + step.pixelsAt * 2);
            SDL_EndGPUCopyPass(copy);
            Stale(a);
            continue;
        }
        // (the pass's areas: this step's and those joined to it)
        size_t end = s + 1;
        while (end < m_steps.size() && !m_steps[end].upload && m_steps[end].join) {
            end++;
        }
        for (size_t k = s; k < end; k++) {
            Keep(cmd, m_steps[k].area);
        }
        // A pass over small areas (that go side by side in a scratch texture): drawn into the scratch texture and
        // copied into VRAM. A phone's GPU goes over the whole of a pass's target, each of its tiles,
        // however little is drawn: VRAM's 8192 x 4096 a pass cost Muchi Muchi Pork's 50 to 150 passes a frame most
        // of a phone's frame (2026-12-09, Pixel 9: 42 to 58 frames a second; the CV1000's other games, 1 to 4 passes)
        // (each area's corner there: along a row while they fit, then on a row under it)
        auto fits = [&](int size) {
            int x = 0, y = 0, tall = 0;
            m_spots.clear();
            for (size_t k = s; k < end; k++) {
                const Rect &r = m_steps[k].area;
                const int rw = r.x1 - r.x0 + 1, rh = r.y1 - r.y0 + 1;
                if (x + rw > size) {
                    y += tall;
                    x = tall = 0;
                }
                if (rw > size || y + rh > size) {
                    return false;
                }
                m_spots.push_back({x, y});
                x += rw;
                tall = std::max(tall, rh);
            }
            return true;
        };
        int scratch = 0;
        while (scratch < kScratches && !fits(kScratchSize[scratch])) {
            scratch++;
        }
        static const bool noScratch = getenv("SPELUNK_GPU_NO_SCRATCH") != nullptr; // (the measure of the difference)
        if (noScratch) {
            scratch = kScratches;
        }
        if (scratch < kScratches && !m_scratch[scratch]) {
            m_scratch[scratch] = MakeTexture(SDL_GPU_TEXTUREFORMAT_R16_UINT, kScratchSize[scratch], kScratchSize[scratch],
                                             SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
            if (!m_scratch[scratch]) {
                scratch = kScratches; // (none: as a large pass)
            }
        }
        const bool small = scratch < kScratches;
        if (!small && m_staleAll) {
            // (the other texture behind VRAM in more than a few areas: all of it brought at once)
            SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
            CopyArea(copy, m_vram, m_work, 0, 0, kW, kAllRows);
            SDL_EndGPUCopyPass(copy);
            m_staleAll = false;
            m_stale.clear();
        }
        SDL_assert(m_work != m_vram);
        SDL_GPUColorTargetInfo target{};
        target.texture = small ? m_scratch[scratch] : m_work;
        // (the other VRAM texture becomes VRAM: all of it kept, not only the area; a scratch texture's areas are all
        // drawn, and nothing else of it is used)
        target.load_op = small ? SDL_GPU_LOADOP_DONT_CARE : SDL_GPU_LOADOP_LOAD;
        target.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, m_listPipeline);
        // (VRAM read, another written: never the texture drawn into, SDL_assert above)
        const SDL_GPUTextureSamplerBinding bindings[4] = {{m_vram, m_nearest}, {m_draws, m_nearest}, {m_tiles, m_nearest}, {m_lists, m_nearest}};
        SDL_BindGPUFragmentSamplers(pass, 0, bindings, 4);
        auto draw = [&](const Rect &r, const SDL_Point &at, int32_t tileAt, int32_t tilesW) {
            const int rw = r.x1 - r.x0 + 1, rh = r.y1 - r.y0 + 1;
            const SDL_GPUViewport viewport{static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(rw), static_cast<float>(rh), 0, 1};
            SDL_SetGPUViewport(pass, &viewport);
            const SDL_Rect scissor{at.x, at.y, rw, rh};
            SDL_SetGPUScissor(pass, &scissor);
            const int32_t params[8] = {r.x0, r.y0, tileAt, tilesW, r.x0 - at.x, r.y0 - at.y, 0, 0};
            SDL_PushGPUFragmentUniformData(cmd, 0, params, sizeof params);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        };
        if (!small) {
            // (first what the other texture has not had yet, VRAM as it is; then the pass's draws over it)
            for (const Rect &r : m_stale) {
                draw(r, {r.x0, r.y0}, 0, 0);
            }
        }
        for (size_t k = s; k < end; k++) {
            const Rect &r = m_steps[k].area;
            draw(r, small ? m_spots[k - s] : SDL_Point{r.x0, r.y0}, static_cast<int32_t>(m_steps[k].tileAt), m_steps[k].tilesW);
        }
        SDL_EndGPURenderPass(pass);
        if (small) {
            // (the areas into VRAM, where they are; the other texture behind by them, as after an upload)
            SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
            for (size_t k = s; k < end; k++) {
                const Rect &r = m_steps[k].area;
                SDL_GPUTextureLocation from{}, to{};
                from.texture = m_scratch[scratch];
                from.x = static_cast<Uint32>(m_spots[k - s].x);
                from.y = static_cast<Uint32>(m_spots[k - s].y);
                to.texture = m_vram;
                to.x = static_cast<Uint32>(r.x0);
                to.y = static_cast<Uint32>(r.y0);
                SDL_CopyGPUTextureToTexture(copy, &from, &to, static_cast<Uint32>(r.x1 - r.x0 + 1), static_cast<Uint32>(r.y1 - r.y0 + 1), 1,
                                            false);
            }
            SDL_EndGPUCopyPass(copy);
            for (size_t k = s; k < end; k++) {
                Stale(m_steps[k].area);
            }
        } else {
            std::swap(m_vram, m_work);
            m_stale.clear(); // (now the one behind: by this pass's areas)
            for (size_t k = s; k < end; k++) {
                Stale(m_steps[k].area);
            }
        }
        s = end - 1;
    }
    m_steps.clear();
    m_planDraws.clear();
    m_planLists.clear();
    m_planTiles.clear();
    m_pixels.clear();
}

// A draw's source in VRAM (where it reads), as rows and columns: a source that wraps round VRAM's height reads any
// row, one past its width any column
static void SourceOf(const NativeDraw &d, int &sa, int &sb, int &ta, int &tb) {
    constexpr int kW = Blitter::kVramWidth, kH = Blitter::kVramHeight;
    const bool fx = d.flags & NativeDraw::kFlipX, fy = d.flags & NativeDraw::kFlipY;
    sa = fx ? d.sx - d.x1 : d.sx + d.x0;
    sb = fx ? d.sx - d.x0 : d.sx + d.x1;
    ta = fy ? d.sy - d.y1 : d.sy + d.y0;
    tb = fy ? d.sy - d.y0 : d.sy + d.y1;
    if ((ta & ~(kH - 1)) != (tb & ~(kH - 1))) {
        ta = 0;
        tb = kH - 1;
    } else {
        ta &= kH - 1;
        tb &= kH - 1;
    }
    if (sa < 0 || sb >= kW) {
        sa = 0;
        sb = kW - 1;
    }
}

// The room under VRAM (kRoomRows): places apart for a list's draws (Schedule). A page of it holds one pass's places, side
// by side, so that the pass draws them as one area; it is taken again when nothing kept is in it and the passes that
// drew or read there are no later than the new one (a pass reads what was there before it)
bool Gpu::PlaceApart(uint32_t level, Part &part) {
    const int w = (part.area.x1 - part.area.x0 + 16) & ~15, h = (part.area.y1 - part.area.y0 + 16) & ~15; // (whole cells)
    if (w > kPage || h > kPage) {
        return false;
    }
    auto take = [&](int p) {
        Page &page = m_pages[p];
        if (page.x + w > kPage) {
            page.y += page.tall;
            page.x = page.tall = 0;
        }
        if (page.y + h > kPage) {
            return false;
        }
        part.dx = p % (kW / kPage) * kPage + page.x - part.area.x0;
        part.dy = kH + p / (kW / kPage) * kPage + page.y - part.area.y0;
        part.page = p;
        page.x += w;
        page.tall = std::max(page.tall, h);
        return true;
    };
    int free = -1;
    for (int p = 0; p < kPages; p++) {
        if (m_pages[p].pass == level + 1) {
            if (take(p)) {
                return true;
            }
        } else if (free < 0 && m_pages[p].kept == 0 && m_pages[p].last <= level) {
            free = p;
        }
    }
    if (free < 0) {
        return false;
    }
    m_pages[free] = Page{level + 1, level, 0, 0, 0, 0};
    return take(free);
}

// The parts of an area by where their pixels are now: those kept in the room, and the rest in VRAM itself
void Gpu::Parts(const Rect &area, std::vector<Part> &out) {
    out.clear();
    m_rest.assign(1, area);
    for (size_t i = 0; i < m_places.size() && !m_rest.empty(); i++) {
        const Part &p = m_places[i];
        if (!Meet(area, p.area)) {
            continue;
        }
        m_next.clear();
        for (const Rect &r : m_rest) {
            if (Meet(r, p.area)) {
                out.push_back({{std::max(r.x0, p.area.x0), std::max(r.y0, p.area.y0), std::min(r.x1, p.area.x1), std::min(r.y1, p.area.y1)},
                               p.dx, p.dy, p.page});
            }
            Without(r, p.area, m_next);
        }
        m_rest.swap(m_next);
    }
    for (const Rect &r : m_rest) {
        out.push_back({r, 0, 0, -1});
    }
}

// `r` but what of it is in `cut`, as up to four areas
void Gpu::Without(const Rect &r, const Rect &cut, std::vector<Rect> &out) {
    if (!Meet(r, cut)) {
        out.push_back(r);
        return;
    }
    if (r.y0 < cut.y0) {
        out.push_back({r.x0, r.y0, r.x1, cut.y0 - 1});
    }
    if (r.y1 > cut.y1) {
        out.push_back({r.x0, cut.y1 + 1, r.x1, r.y1});
    }
    const int y0 = std::max(r.y0, cut.y0), y1 = std::min(r.y1, cut.y1);
    if (r.x0 < cut.x0) {
        out.push_back({r.x0, y0, cut.x0 - 1, y1});
    }
    if (r.x1 > cut.x1) {
        out.push_back({cut.x1 + 1, y0, r.x1, y1});
    }
}

// A list's draws put into passes. A pass reads VRAM as it was before it, so a draw that reads what an earlier draw
// writes goes in a later pass than that one; a draw that writes where an earlier one writes or reads goes in the
// same pass or a later one (the order of blends on a pixel, and the earlier's reading what was there before). Each
// draw takes the earliest pass those allow: the passes are as many as the longest such chain, not as many as the
// times the list turns to read what it has just drawn.
// Muchi Muchi Pork makes each of its zoomed pictures in the same few places of VRAM, one after another, up to a
// hundred and more a frame: each only waits for the place, not for what the one before drew there. So a draw that
// covers all that is under it (no blend, nothing left through) and would wait only because its place is still in use
// is given another, in the room under VRAM (PlaceApart), and the draws after it read it there; what is still kept there at
// the end goes to its own place in VRAM. Its slowdown's frames, 171 passes on average and up to 505, which phones' GPUs
// could not keep up with, are then 14 and up to 102; Deathsmiles', up to 674 as its first boss comes, 5.
// The pixels each pass covers are told by cells of 16 x 16 (a cell written and another part of it read is taken as a
// read of the write: never too few passes). In a pass the draws keep the list's order, and its draws far apart are
// drawn as separate areas (one area round them all would run the shader over everything between).
// SPELUNK_GPU_NO_ROOM: every draw in its own place; SPELUNK_GPU_IN_ORDER: the list's own order too, a pass ended at
// each read of something drawn (the measures of the difference)
void Gpu::Schedule(SDL_GPUCommandBuffer *cmd, const NativeDraw *list, uint32_t listed) {
    constexpr int kCell = 16, kCellsW = kW / kCell, kCellsH = kAllRows / kCell;
    static const bool inOrder = getenv("SPELUNK_GPU_IN_ORDER") != nullptr;
    static const bool noRoom = inOrder || getenv("SPELUNK_GPU_NO_ROOM") != nullptr;
    if (m_cellWrite.empty()) {
        m_cellWrite.assign(static_cast<size_t>(kCellsW) * kCellsH, 0);
        m_cellRead.assign(m_cellWrite.size(), 0);
    }
    auto cells = [&](const Part &p, auto &&fn) {
        const int x0 = std::clamp(p.area.x0 + p.dx, 0, kW - 1) / kCell, x1 = std::clamp(p.area.x1 + p.dx, 0, kW - 1) / kCell;
        const int y0 = std::clamp(p.area.y0 + p.dy, 0, kAllRows - 1) / kCell, y1 = std::clamp(p.area.y1 + p.dy, 0, kAllRows - 1) / kCell;
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                fn(static_cast<size_t>(y) * kCellsW + x);
            }
        }
    };
    // (each cell's latest pass that wrote it and that read it, plus one: 0 none)
    auto toRead = [&](const Part &p, uint32_t level) {
        cells(p, [&](size_t c) { level = std::max<uint32_t>(level, m_cellWrite[c]); });
        return level;
    };
    auto toWrite = [&](const Part &p, uint32_t level) {
        cells(p, [&](size_t c) {
            const uint32_t last = std::max(m_cellWrite[c], m_cellRead[c]);
            level = std::max(level, last ? last - 1 : 0);
        });
        return level;
    };
    auto mark = [&](std::vector<uint16_t> &which, const Part &p, uint32_t level) {
        cells(p, [&](size_t c) {
            if (!m_cellWrite[c] && !m_cellRead[c]) {
                m_touched.push_back(static_cast<uint32_t>(c));
            }
            which[c] = static_cast<uint16_t>(std::max<uint32_t>(which[c], level + 1));
        });
        if (p.page >= 0) {
            m_pages[p.page].last = std::max(m_pages[p.page].last, level);
        }
    };
    m_placed.clear();
    m_level.clear();
    uint32_t most = 0, floor = 0;
    auto place = [&](const NativeDraw &d, uint32_t level) {
        m_placed.push_back(d);
        m_level.push_back(level);
        most = std::max(most, level);
    };
    constexpr uint32_t kLast = 0xFFFE; // (more passes than a cell counts: the rest in the last, a list no game makes)
    // What is kept in the room, to its own place in VRAM
    auto home = [&] {
        for (const Part &p : m_places) {
            const Part own{p.area, 0, 0, -1};
            const uint32_t level = std::min(toWrite(own, toRead(p, floor)), kLast);
            place({p.area.x0, p.area.y0, p.area.x1, p.area.y1, p.dx, p.dy, 64 | kFromRoom, 0}, level);
            mark(m_cellRead, p, level);
            mark(m_cellWrite, own, level);
            m_pages[p.page].kept--;
        }
        m_places.clear();
    };
    for (uint32_t i = 0; i < listed; i++) {
        const NativeDraw &d = list[i];
        const bool fx = d.flags & NativeDraw::kFlipX, fy = d.flags & NativeDraw::kFlipY;
        const Part own{{d.x0, d.y0, d.x1, d.y1}, 0, 0, -1};
        Rect source;
        SourceOf(d, source.x0, source.x1, source.y0, source.y1);
        const bool wraps = source.x1 - source.x0 != d.x1 - d.x0 || source.y1 - source.y0 != d.y1 - d.y0;
        if (wraps) {
            home(); // (its source any row or column: all of it in VRAM)
        }
        Parts(source, m_from);
        uint32_t level = floor;
        for (const Part &p : m_from) {
            level = toRead(p, level);
        }
        if ((d.flags & (0x7F | NativeDraw::kTransparent)) == 64) {
            Part to = own;
            const uint32_t there = toWrite(own, level);
            if (there == level || noRoom || !PlaceApart(level, to)) {
                level = there;
            }
            // (what was kept of what it covers: covered)
            for (size_t k = m_places.size(); k-- > 0;) {
                if (!Meet(m_places[k].area, own.area)) {
                    continue;
                }
                const Part p = m_places[k];
                m_next.clear();
                Without(p.area, own.area, m_next);
                m_places[k] = m_places.back();
                m_places.pop_back();
                for (const Rect &r : m_next) {
                    m_places.push_back({r, p.dx, p.dy, p.page});
                }
                m_pages[p.page].kept += static_cast<int>(m_next.size()) - 1;
            }
            if (to.page >= 0) {
                m_places.push_back(to);
                m_pages[to.page].kept++;
            }
            m_to.assign(1, to);
        } else {
            Parts(own.area, m_to);
            for (const Part &p : m_to) {
                level = toWrite(p, level);
            }
        }
        if (inOrder && level > floor) {
            floor = level = most + 1; // (the list's order: every later draw after this pass too)
        }
        level = std::min(level, kLast);
        // (the draw, a part for each place it reads from and draws to; all in one pass: none reads another's)
        const int sy = wraps ? d.sy : d.sy + source.y0 - (fy ? d.sy - d.y1 : d.sy + d.y0); // (with no turn round VRAM's height)
        for (const Part &to : m_to) {
            for (const Part &from : m_from) {
                Rect r = to.area;
                if (!wraps) {
                    r.x0 = std::max(r.x0, fx ? d.sx - from.area.x1 : from.area.x0 - d.sx);
                    r.x1 = std::min(r.x1, fx ? d.sx - from.area.x0 : from.area.x1 - d.sx);
                    r.y0 = std::max(r.y0, fy ? sy - from.area.y1 : from.area.y0 - sy);
                    r.y1 = std::min(r.y1, fy ? sy - from.area.y0 : from.area.y1 - sy);
                }
                if (r.x0 <= r.x1 && r.y0 <= r.y1) {
                    place({r.x0 + to.dx, r.y0 + to.dy, r.x1 + to.dx, r.y1 + to.dy, d.sx + from.dx + (fx ? to.dx : -to.dx),
                           sy + from.dy + (fy ? to.dy : -to.dy), d.flags | (from.page >= 0 ? kFromRoom : 0), d.colours},
                          level);
                }
            }
        }
        for (const Part &p : m_to) {
            mark(m_cellWrite, p, level);
        }
        for (const Part &p : m_from) {
            mark(m_cellRead, p, level);
        }
    }
    home();
    for (uint32_t c : m_touched) {
        m_cellWrite[c] = m_cellRead[c] = 0;
    }
    m_touched.clear();
    m_pages.fill({});
    const NativeDraw *draws = m_placed.data();
    const uint32_t count = static_cast<uint32_t>(m_placed.size());
    // Each pass's draws in the list's order (a count of each, then placed), split into areas apart
    m_passStart.assign(most + 2, 0);
    for (uint32_t i = 0; i < count; i++) {
        m_passStart[m_level[i] + 1]++;
    }
    for (uint32_t l = 1; l <= most + 1; l++) {
        m_passStart[l] += m_passStart[l - 1];
    }
    m_byPass.resize(count);
    {
        std::vector<uint32_t> &at = m_passAt;
        at.assign(m_passStart.begin(), m_passStart.end() - 1);
        for (uint32_t i = 0; i < count; i++) {
            m_byPass[at[m_level[i]]++] = draws[i];
        }
    }
    for (uint32_t l = 0; l <= most; l++) {
        const NativeDraw *first = m_byPass.data() + m_passStart[l];
        const uint32_t n = m_passStart[l + 1] - m_passStart[l];
        if (n == 0) {
            continue;
        }
        // (areas: each draw joined to the first area within a cell of it, then areas that came to meet joined)
        m_areas.clear();
        m_areaOf.resize(n);
        auto near = [](const Rect &a, const Rect &b) {
            return !(b.x0 > a.x1 + kCell || b.x1 < a.x0 - kCell || b.y0 > a.y1 + kCell || b.y1 < a.y0 - kCell);
        };
        for (uint32_t i = 0; i < n; i++) {
            const Rect r{first[i].x0, first[i].y0, first[i].x1, first[i].y1};
            size_t k = 0;
            while (k < m_areas.size() && !near(m_areas[k], r)) {
                k++;
            }
            if (k == m_areas.size() || m_areas.size() >= kAreasMost) {
                if (k == m_areas.size() && m_areas.size() >= kAreasMost) {
                    k = 0; // (past kAreasMost: into the first)
                } else if (k == m_areas.size()) {
                    m_areas.push_back(r);
                }
            }
            Rect &a = m_areas[k];
            a = {std::min(a.x0, r.x0), std::min(a.y0, r.y0), std::max(a.x1, r.x1), std::max(a.y1, r.y1)};
            m_areaOf[i] = static_cast<uint32_t>(k);
        }
        // (areas that grew into each other: one)
        std::vector<uint32_t> &into = m_areaInto;
        into.resize(m_areas.size());
        for (size_t k = 0; k < m_areas.size(); k++) {
            into[k] = static_cast<uint32_t>(k);
        }
        for (bool joined = true; joined;) {
            joined = false;
            for (size_t a = 0; a < m_areas.size(); a++) {
                for (size_t b = a + 1; b < m_areas.size(); b++) {
                    if (into[a] == a && into[b] == b && near(m_areas[a], m_areas[b])) {
                        Rect &r = m_areas[a];
                        const Rect &o = m_areas[b];
                        r = {std::min(r.x0, o.x0), std::min(r.y0, o.y0), std::max(r.x1, o.x1), std::max(r.y1, o.y1)};
                        into[b] = static_cast<uint32_t>(a);
                        joined = true;
                    }
                }
            }
        }
        // (no room left in this batch: the passes so far recorded, and a batch begun anew. Before the pass, never within it:
        // its draws read what was there before all of them)
        const Room &room = BatchRoom();
        auto tilesOf = [](int x0, int y0, int x1, int y1) {
            return static_cast<size_t>(x1 / 16 - std::max(x0, 0) / 16 + 1) * static_cast<size_t>(y1 / 16 - std::max(y0, 0) / 16 + 1);
        };
        size_t lists = 0, tiles = 0;
        for (uint32_t i = 0; i < n; i++) {
            lists += tilesOf(first[i].x0, first[i].y0, first[i].x1, first[i].y1);
        }
        for (size_t k = 0; k < m_areas.size(); k++) {
            tiles += into[k] == k ? tilesOf(m_areas[k].x0, m_areas[k].y0, m_areas[k].x1, m_areas[k].y1) : 0;
        }
        if (m_planDraws.size() + n > room.draws || m_planLists.size() + lists > room.lists || m_planTiles.size() / 2 + tiles > room.tiles) {
            Flush(cmd);
        }
        // (each area's draws, in order, planned as one part of the pass)
        bool firstPart = true;
        for (size_t k = 0; k < m_areas.size(); k++) {
            if (into[k] != k) {
                continue;
            }
            m_part.clear();
            for (uint32_t i = 0; i < n; i++) {
                uint32_t a = m_areaOf[i];
                while (into[a] != a) {
                    a = into[a];
                }
                if (a == k) {
                    m_part.push_back(first[i]);
                }
            }
            PlanDraws(m_part.data(), static_cast<uint32_t>(m_part.size()), !firstPart);
            firstPart = false;
        }
    }
}

void Gpu::Run(const NativeList &list) {
    passes = drawsRun = uploadsRun = longestTile = 0;
    if (list.steps.empty()) {
        return;
    }
    // (one command buffer for the frame, its passes planned and then recorded in one go or a few: Flush)
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(m_device);
    for (const NativeList::Step &step : list.steps) {
        if (step.upload) {
            const NativeUpload &u = list.uploads[step.first];
            if (u.width > 0 && u.height > 0) {
                m_steps.push_back({true, {u.x, u.y, u.x + u.width - 1, u.y + u.height - 1}, 0, 0, static_cast<uint32_t>(m_pixels.size()), false});
                m_pixels.insert(m_pixels.end(), &list.pixels[u.pixels], &list.pixels[u.pixels] + static_cast<size_t>(u.width) * u.height);
                uploadsRun++;
            }
        } else if (step.count > 0) {
            Schedule(cmd, &list.draws[step.first], step.count);
        }
    }
    Flush(cmd);
    SubmitWork(cmd);
}

void Gpu::PresentScreen(uint32_t scrollX, uint32_t scrollY, int turn, const SDL_FRect &to) {
    const int32_t params[4] = {static_cast<int32_t>(scrollX & (kW - 1)), static_cast<int32_t>(scrollY & (kH - 1)), turn, 0};
    Present(m_screenPipeline, m_vram, params, to, true);
}

void Gpu::ScreenToPixels(uint32_t scrollX, uint32_t scrollY, int turn, int width, int height, std::vector<uint32_t> &out) {
    const int32_t params[4] = {static_cast<int32_t>(scrollX & (kW - 1)), static_cast<int32_t>(scrollY & (kH - 1)), turn, 0};
    PresentToPixels(m_screenPipeline, m_vram, params, width, height, out);
}

} // namespace spelunk

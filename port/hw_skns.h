// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// What the game program (port/main.cpp) does in the way of Kaneko Super Nova (SKNS) boards: the 320 x 240 picture
// (port/gpu_toaplan2.h), the training tools' memory of the game (runtime/moments.h), the 8 KB NVRAM as the board's
// save, and the YMZ280B's samples.
#pragma once

#include "../machine/skns.h"
#include "../runtime/board_settings.h"
#include "../runtime/game.h"
#include "../runtime/moments.h"
#include "../runtime/state.h"
#include "gpu_toaplan2.h"
#include "hud.h"
#include "png_write.h"
#include "scene.h"
#include "scene_split.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace port {

using namespace spelunk;

struct Hw {
    static constexpr int kWidth = Skns::kWidth, kHeight = Skns::kHeight;
    static constexpr uint64_t kPictureLag = 0;
    static constexpr bool kHasOneFrameLess = false;
    void SetOneFrameLess(bool) {}
    bool OneFrameLess() const { return false; }
    // The board's frame: 59.5971 Hz (measured by Guru in MAME's suprnova.cpp)
    static constexpr std::chrono::nanoseconds kFrameTime{16779340};
    static constexpr int kNetMostAhead = 8;
    static constexpr const char *kStateHeader = "spelunkomp skns state 1 ";

    std::unique_ptr<Skns> &board;
    GpuToaplan2 gpu{Skns::kWidth, Skns::kHeight};
    bool useGpu = false, checkVideo = false;
    uint64_t renderedFrame = ~0ull;

    explicit Hw(std::unique_ptr<Skns> &board)
        : board(board) {}

    static void StartCpu(Skns &b) {
        b.cpu.mode = SH3::Mode::Native;
        b.cpu.InstallTranslations();
        if (ThisGame().start) {
            ThisGame().start(b);
        }
    }
    SettingsStore Store() {
        SettingsStore store;
        store.bytes = board->nvram.data();
        store.byteCount = board->nvram.size();
        return store;
    }
    uint8_t *Saved(size_t &size) {
        size = board->nvram.size();
        return board->nvram.data();
    }
    bool &SavedChanged() {
        return board->nvramChanged;
    }
    void CarryOver(Skns &fresh) {
        fresh.nvram = board->nvram;
        fresh.nvramChanged = board->nvramChanged;
    }
    static constexpr const char *kFlashFile = nullptr;
    std::vector<uint8_t> Flash() const {
        return {};
    }
    bool PutFlash(const std::vector<uint8_t> &) {
        return false;
    }
    uint8_t *ScoreRam(uint32_t &) {
        return nullptr;
    }
    uint32_t SampleRate() const {
        return Skns::kSoundHz;
    }
    std::vector<int16_t> &Sound() {
        return board->SoundOut();
    }
    void SetTiming(int choice) {
        board->cpu.SetTiming(choice != 1);
    }

    bool Init(SDL_Window *window, bool softwareOnly, bool check) {
        checkVideo = check;
        useGpu = !softwareOnly && gpu.Init(window);
        return useGpu;
    }
    void Attach() {
        renderedFrame = ~0ull;
        if (useGpu) {
            board->Redraw();
            Render(true);
        }
    }
    void SelfTest() {}
    bool SetWindow(SDL_Window *window) {
        return !useGpu || gpu.SetWindow(window);
    }
    void OutputSize(int &width, int &height) const {
        gpu.OutputSize(width, height);
    }
    void PresentPicture(const uint32_t *pixels, int width, int height, const SDL_FRect &to) {
        gpu.PresentPicture(pixels, width, height, to);
    }
    bool VramArt(const std::string &, int, std::vector<uint32_t> &, int &, int &) {
        return false;
    }
    bool LayerArt(const std::string &, std::vector<uint32_t> &) {
        return false;
    }
    void ReadScreen(uint32_t *out) {
        board->Picture(out);
    }
    void StartShadeRead() {
        gpu.StartScreenRead(gpu.kShadeRead);
    }
    bool EndShadeRead(uint32_t *out) {
        return gpu.EndScreenRead(gpu.kShadeRead, out);
    }
    void Render(bool always = false) {
        if (!useGpu || (!always && (board->noPicture || board->frame == renderedFrame))) {
            return;
        }
        renderedFrame = board->frame;
        m_pixels.resize(static_cast<size_t>(kWidth) * kHeight);
        board->Picture(m_pixels.data());
        gpu.Render(m_pixels.data());
    }
    // ---- The scene export (port/scene.h): run only when a scene is asked for (port/scene_split.h). Back to front, by
    // the tiles' priorities (the two maps apart) with the sprites' four among them
    void WantScene(bool on) { // (a clip begun or ended)
        m_scene.Want(board->tap, on);
    }
    bool TakeScene(Scene &scene, int) {
        scene.width = kWidth;
        scene.height = kHeight;
        scene.frame = board->frame;
        scene.picture.resize(static_cast<size_t>(kWidth) * kHeight);
        const SceneTap &tap = m_scene.Take<false>(*board, scene.picture.data());
        SplitScene(
            scene, tap,
            [](int n) {
                const int level = n / 3, map = n % 3;
                if (map == 0) {
                    const int priority = (level - 3) / 4;
                    return SplitLayer{"sprites-p" + std::to_string(priority), "objects", 16,
                                      "\"priority\": " + std::to_string(priority)};
                }
                return SplitLayer{"layer" + std::to_string(map) + "-p" + std::to_string(level >> 1), "scroll", 16,
                                  "\"priority\": " + std::to_string(level >> 1)};
            },
            [](uint32_t c) { return c; });
        return true;
    }

    void MakeTools() {}
    void PointSet() {
        Keep(m_point);
        m_pointSet = true;
    }
    void PointBack() {
        Put(m_point);
        moments.Clear();
    }
    void ToolsLost() {
        moments.Clear();
    }
    void TimelineKeep() {
        Keep(m_now);
        moments.Keep(m_now);
    }
    bool TimelineStepBack() {
        const std::vector<uint8_t> *then = moments.StepBack();
        if (then) {
            m_now = *then;
            Put(m_now);
        }
        return then != nullptr;
    }
    struct PointView {
        Hw &hw;
        bool IsSet() const { return hw.m_pointSet; }
        void Clear() { hw.m_pointSet = false; }
    } point{*this};
    struct TimelineView {
        Hw &hw;
        bool Begun() const { return hw.moments.Begun(); }
        void Clear() { hw.moments.Clear(); }
        uint32_t Frames() const { return hw.moments.Frames(); }
        size_t Moments() const { return hw.moments.Count(); }
        size_t Bytes() const { return hw.moments.Bytes(); }
    } timeline{*this};
    Moments moments;

    void BeforeSave() {}
    void AfterLoad() {
        board->Redraw();
        Render(true);
    }

    void BeforeFrame() {
        picturesBefore = board->pictures;
    }
    bool AfterFrame(bool rewindOn) {
        if (rewindOn) {
            moments.Note();
        }
        Render();
        return board->pictures == picturesBefore;
    }
    void CheckFrame(uint64_t) {}
    void SetOverlay(const Hud &hud) {
        if (useGpu) {
            gpu.SetOverlay(hud.Any() ? hud.pixels.data() : nullptr, hud.width, hud.height);
        }
    }
    static constexpr int kAheadSlot = 2, kEarlySlot = 3;
    void BeginAhead() {
        board->KeepNow(false, kAheadSlot);
        if (useGpu) {
            gpu.AheadWork(true);
        }
    }
    void AheadFrame() {
        board->RunFrame();
        Render();
    }
    void EndAhead() {
        if (useGpu) {
            gpu.AheadWork(false);
        }
        board->PutBack(kAheadSlot);
    }
    void EarlyKeep() {
        board->KeepNow(true, kEarlySlot);
    }
    void EarlyBack() {
        board->PutBack(kEarlySlot);
        renderedFrame = ~0ull;
    }
    void EarlyDrop() {}
    void LookKeep() {
        board->SetAside(m_looks[0]);
        m_lookCopy = true;
    }
    void LookIn(int which) {
        if (m_lookCopy) {
            m_looks[1] = m_looks[0];
            m_lookCopy = false;
        }
        board->Trade(m_looks[which], true);
    }
    void LookFrame(int read) {
        board->RunFrame();
        Render(true);
        LookRead(read);
    }
    bool LookReady(int read) {
        return !useGpu || gpu.ReadDone(read);
    }
    bool LookScreen(int read, uint32_t *out) {
        if (useGpu) {
            return gpu.EndScreenRead(read, out);
        }
        std::memcpy(out, m_lookScreens[read].data(), m_lookScreens[read].size() * 4);
        return true;
    }
    std::vector<uint32_t> m_lookScreens[2];
    void LookRead(int read) {
        if (useGpu) {
            gpu.StartScreenRead(read);
        } else {
            m_lookScreens[read].resize(static_cast<size_t>(kWidth) * kHeight);
            board->Picture(m_lookScreens[read].data());
        }
    }
    void LookOut(int which) {
        board->Trade(m_looks[which], false);
        Render(true);
    }
    void LookDrop() {
        m_looks[0] = {};
        m_looks[1] = {};
    }
    Skns::Aside m_looks[2];
    bool m_lookCopy = false;
    void NetKeep(int which) {
        board->KeepNow(true, which);
    }
    void NetDrop(int) {}
    void NetBack(int which) {
        board->PutBack(which);
    }
    void NetFrame() {
        board->noPicture = true;
        board->RunFrame();
        board->noPicture = false;
    }
    void WindowShot(const std::string &path, int degrees, int w, int h) {
        std::vector<uint32_t> out;
        gpu.ScreenToPixels(degrees / 90, w, h, out);
        WritePng(path.c_str(), out.data(), static_cast<uint32_t>(w), static_cast<uint32_t>(h));
    }
    void PresentScreen(int degrees, const SDL_FRect &to) {
        gpu.PresentScreen(degrees / 90, to);
    }
    int Report() {
        if (getenv("SPELUNK_REPORT_STATE")) {
            fprintf(stderr, "state: frame %llu hash %016llx vram %016llx\n", static_cast<unsigned long long>(board->frame),
                    static_cast<unsigned long long>(board->StateHash()), 0ull);
        }
        return 0;
    }

private:
    SceneCapture m_scene;
    uint32_t picturesBefore = 0;
    bool m_pointSet = false;
    std::vector<uint8_t> m_point, m_now;
    std::vector<uint32_t> m_pixels;
    void Keep(std::vector<uint8_t> &into) {
        into.clear();
        Archive ar(into, true);
        board->Serialize(ar);
    }
    void Put(std::vector<uint8_t> &from) {
        Archive ar(from, false);
        board->Serialize(ar);
        board->Redraw();
        Render(true);
        board->SoundOut().clear();
    }
};

} // namespace port

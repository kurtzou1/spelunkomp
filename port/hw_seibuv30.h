// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// What the game program (port/main.cpp) does in the way of Seibu's V30 boards (the two-V30 one, and the one
// with the COP): the picture (the software model's, shown
// by the GPU as Toaplan 2's is: port/gpu_toaplan2.h), the training tools' memory of the game (runtime/moments.h: the
// whole board), and the DIP switches as the board's settings.
#pragma once

#include "../machine/board.h"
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
#ifdef SPELUNK_SEIBUCOP
    static constexpr bool kIsTwoV30 = false;
#else
    static constexpr bool kIsTwoV30 = true;
#endif
    static constexpr int kWidth = Board::kWidth, kHeight = Board::kHeight;
    // How many frames after its code ran a frame's picture is shown (the sprites a frame wrote are copied as
    // the next begins): hit boxes are drawn that late
    static constexpr uint64_t kPictureLag = 1;
    // (One frame less: the sprites as the frame leaves them)
    static constexpr bool kHasOneFrameLess = kIsTwoV30;
    void SetOneFrameLess(bool on) {
        board->oneFrameLess = on;
    }
    bool OneFrameLess() const {
        return board->oneFrameLess;
    }
    // The board's frame: 59.637 Hz (the COP one: 55.4875)
    static constexpr std::chrono::nanoseconds kFrameTime{Board::kFrameNanoseconds};
    static constexpr int kNetMostAhead = 8;
    static constexpr const char *kStateHeader = kIsTwoV30 ? "spelunkomp seibuv30 state 1 " : "spelunkomp seibucop state 1 ";

    std::unique_ptr<Board> &board; // (the program's: made anew at a reset)
    GpuToaplan2 gpu{Board::kWidth, Board::kHeight};
    bool useGpu = false, checkVideo = false;
    uint64_t renderedFrame = ~0ull;

    explicit Hw(std::unique_ptr<Board> &board)
        : board(board) {}

    static void StartCpu(Board &b) {
        // (the V30s are interpreted: there is no translated code for this board yet)
        if (ThisGame().start) {
            ThisGame().start(b);
        }
    }
    // Where the game's settings are: the DIP switches (runtime/board_settings.h: "dip B:low-high", as the ports read
    // them)
    SettingsStore Store() {
        SettingsStore store;
        store.words = board->dips;
        store.wordCount = 1;
        return store;
    }
    // The DIP switches, kept in the saves folder (the board keeps nothing else the game writes)
    uint8_t *Saved(size_t &size) {
        size = sizeof board->dips;
        return reinterpret_cast<uint8_t *>(board->dips);
    }
    bool &SavedChanged() {
        return m_changed;
    }
    void CarryOver(Board &fresh) {
        std::memcpy(fresh.dips, board->dips, sizeof fresh.dips);
    }
    // (the board keeps nothing the game writes)
    static constexpr const char *kFlashFile = nullptr;
    std::vector<uint8_t> Flash() const {
        return {};
    }
    bool PutFlash(const std::vector<uint8_t> &) {
        return false;
    }
    // Work RAM, at the V30's own addresses: the rankings are there, and lost at power off (runtime/score_table.h)
    uint8_t *ScoreRam(uint32_t &base) {
        base = 0;
        return board->ram.data();
    }
    uint32_t SampleRate() const {
        return board->sound.SampleRate();
    }
    std::vector<int16_t> &Sound() {
        return board->SoundOut();
    }
    // (the board's speed is the V30s' own: nothing to choose)
    void SetTiming(int) {}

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
    // Side art's pictures of some of the board's layers alone (port/side_art.h: "layers back+front"), named as the scene
    // export names them, back to front over the backdrop's colour; false: a name that is none of them
    bool LayerArt(const std::string &names, std::vector<uint32_t> &out) {
        std::vector<bool> want(kLayers, false);
        for (size_t from = 0; from <= names.size();) {
            const size_t to = std::min(names.find('+', from), names.size());
            const std::string name = names.substr(from, to - from);
            int which = 0;
            while (which < kLayers && Layer(which).name != name) {
                which++;
            }
            if (which == kLayers) {
                fprintf(stderr, "side art: no layer \"%s\"\n", name.c_str());
                return false;
            }
            want[which] = true;
            from = to + 1;
        }
        const size_t size = static_cast<size_t>(kWidth) * kHeight;
        std::vector<uint32_t> picture(size);
        const SceneTap &tap = m_scene.Take<false>(*board, picture.data());
        out.assign(size, tap.backdrop | 0xFF000000u);
        for (int n = 0; n < kLayers; n++) {
            for (size_t at = 0; want[n] && tap.layers[n].size() == size && at < size; at++) {
                if (tap.layers[n][at]) {
                    out[at] = tap.layers[n][at] | 0xFF000000u;
                }
            }
        }
        return true;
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
    // The board's picture to the GPU (once a frame; not for frames run unseen)
    void Render(bool always = false) {
        if (!useGpu || (!always && (board->noPicture || board->frame == renderedFrame))) {
            return;
        }
        renderedFrame = board->frame;
        m_pixels.resize(static_cast<size_t>(kWidth) * kHeight);
        board->Picture(m_pixels.data());
        gpu.Render(m_pixels.data());
    }
    // ---- The scene export (port/scene.h): run only when a scene is asked for (port/scene_split.h). Back to front.
    // The two-V30 board: the back layer, the sprites under the front one, the front one, the sprites over it, the
    // text. The COP board: the sprites of each priority among its three layers, the text
    static constexpr int kLayers = kIsTwoV30 ? 5 : 8;
    static const SplitLayer &Layer(int n) {
        if constexpr (kIsTwoV30) {
            static const SplitLayer kNames[] = {
                {"back", "scroll", 16, ""}, {"sprites-behind", "objects", 16, ""}, {"front", "scroll", 16, ""},
                {"sprites", "objects", 16, ""}, {"text", "scroll", 8, ""},
            };
            return kNames[n];
        } else {
            static const SplitLayer kNames[] = {
                {"sprites-p0", "objects", 16, ""}, {"back", "scroll", 16, ""}, {"sprites-p1", "objects", 16, ""},
                {"middle", "scroll", 16, ""}, {"sprites-p2", "objects", 16, ""}, {"front", "scroll", 16, ""},
                {"sprites-p3", "objects", 16, ""}, {"text", "scroll", 8, ""},
            };
            return kNames[n];
        }
    }
    void WantScene(bool on) { // (a clip begun or ended)
        m_scene.Want(board->tap, on);
    }
    bool TakeScene(Scene &scene, int) {
        scene.width = kWidth;
        scene.height = kHeight;
        scene.frame = board->frame;
        scene.picture.resize(static_cast<size_t>(kWidth) * kHeight);
        const SceneTap &tap = m_scene.Take<false>(*board, scene.picture.data());
        SplitScene(scene, tap, Layer, [](uint32_t c) { return c; });
        return true;
    }

    // ---- The training tools: the practice point and rewind, each moment the whole board ----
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

    // ---- A frame ----
    void BeforeFrame() {
        picturesBefore = board->pictures;
    }
    // True: the game wrote no new sprite list this frame (it was late)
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
    // The input lag readout's looks (port/main.cpp): as the PGM's (port/hw_pgm.h)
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
    Board::Aside m_looks[2];
    bool m_lookCopy = false;
    // Online play's rollback (port/netplay.h)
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
    bool m_pointSet = false, m_changed = false;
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

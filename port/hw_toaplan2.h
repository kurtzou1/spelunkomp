// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// What the game program (port/main.cpp) does in the way of Toaplan's second board: the picture (the native renderer,
// port/gpu_gp9001.h, drawing the GP9001 video chips as the blank leaves them; or the software model's), the training
// tools' memory of the game (runtime/moments.h: the whole board), the DIP switches as the board's settings, and the
// sound side's samples.
#pragma once

#include "../machine/toaplan2.h"
#include "../runtime/board_settings.h"
#include "../runtime/game.h"
#include "../runtime/moments.h"
#include "../runtime/state.h"
#include "gpu_gp9001.h"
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
    static constexpr int kWidth = Gp9001::kWidth, kHeight = Gp9001::kHeight;
    // How many frames after its code ran a frame's picture is shown (the video chip draws the list a frame wrote at the
    // next blank): hit boxes are drawn that late
    static constexpr uint64_t kPictureLag = 1;
    static constexpr bool kHasOneFrameLess = true;
    void SetOneFrameLess(bool on) { board->oneFrameLess = on; }
    bool OneFrameLess() const { return board->oneFrameLess; }
    // The board's frame: 262 lines of 64 microseconds (59.64 Hz)
    static constexpr std::chrono::nanoseconds kFrameTime{Toaplan2::kFrameNanoseconds};
    static constexpr int kNetMostAhead = 8;
    static constexpr const char *kStateHeader = "spelunkomp toaplan2 state 1 ";

    std::unique_ptr<Toaplan2> &board; // (the program's: made anew at a reset)
    GpuGp9001 gpu;
    bool useGpu = false, checkVideo = false;
    uint64_t renderedFrame = ~0ull, checkedFrames = 0, wrongFrames = 0;
    uint32_t maxSprites = 0;
    std::string checkShots = getenv("SPELUNK_CHECK_SHOTS") ? getenv("SPELUNK_CHECK_SHOTS") : "";

    explicit Hw(std::unique_ptr<Toaplan2> &board)
        : board(board) {}

    static void StartCpu(Toaplan2 &b) {
        b.mode = M68K::Mode::Native;
        b.z80.z80Mode = Z80::Mode::Native; // (its translated code where there is some)
        if (ThisGame().start) {
            ThisGame().start(b);
        }
    }
    // Where the game's settings are: the DIP switches (runtime/board_settings.h: "dip B:low-high")
    SettingsStore Store() {
        SettingsStore store;
        store.words = board->dips;
        store.wordCount = 3;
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
    void CarryOver(Toaplan2 &fresh) {
        std::memcpy(fresh.dips, board->dips, sizeof fresh.dips);
        std::memcpy(fresh.eeprom.words, board->eeprom.words, board->eeprom.Size());
    }
    // (Battle Bakraid's EEPROM, its settings and high scores, kept in the saves folder; the other boards keep nothing)
    static constexpr const char *kFlashFile = "eeprom.bin";
    std::vector<uint8_t> Flash() const {
        if (!board->HasEeprom()) {
            return {};
        }
        const uint8_t *bytes = reinterpret_cast<const uint8_t *>(board->eeprom.words);
        return std::vector<uint8_t>(bytes, bytes + board->eeprom.Size());
    }
    bool PutFlash(const std::vector<uint8_t> &kept) {
        if (!board->HasEeprom() || kept.size() != board->eeprom.Size()) {
            return false;
        }
        std::memcpy(board->eeprom.words, kept.data(), kept.size());
        return true;
    }
    // Work RAM, at 100000 (Batrider's board: 200000): the game's score table is there, and lost at power off
    // (runtime/score_table.h)
    uint8_t *ScoreRam(uint32_t &base) {
        base = board->cpu.ramBase;
        return board->ram.data();
    }
    uint32_t SampleRate() const {
        return CaveZ80::sampleRate;
    }
    std::vector<int16_t> &Sound() {
        return board->SoundOut();
    }
    void SetTiming(int) {}

    bool Init(SDL_Window *window, bool softwareOnly, bool check) {
        checkVideo = check;
        useGpu = !softwareOnly && gpu.Init(window, *board);
        board->rasterize = !useGpu || checkVideo;
        return useGpu;
    }
    void Attach() {
        board->rasterize = !useGpu || checkVideo;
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
        if (useGpu) {
            gpu.ReadScreen(out);
        } else {
            board->Picture(out);
        }
    }
    void StartShadeRead() {
        gpu.StartScreenRead(gpu.kShadeRead);
    }
    bool EndShadeRead(uint32_t *out) {
        return gpu.EndScreenRead(gpu.kShadeRead, out);
    }
    // The GP9001s as the last blank left them, drawn by the GPU (once a frame; not for frames run unseen)
    void Render(bool always = false) {
        if (!useGpu || (!always && (board->noPicture || board->frame == renderedFrame))) {
            return;
        }
        renderedFrame = board->frame;
        gpu.Render(*board);
        maxSprites = std::max(maxSprites, gpu.spritesDrawn);
    }
    // ---- The scene export (port/scene.h): run only when a scene is asked for (port/scene_split.h). Back to front,
    // for each priority: the chip's three layers, then its sprites; the text layer over all (the boards with two
    // chips: each chip's apart, "chip1-" and "chip2-")
    void WantScene(bool on) { // (a clip begun or ended)
        m_scene.Want(board->tap, on);
    }
    bool TakeScene(Scene &scene, int) {
        scene.width = kWidth;
        scene.height = kHeight;
        scene.frame = board->frame;
        scene.picture.resize(static_cast<size_t>(kWidth) * kHeight);
        const SceneTap &tap = m_scene.Take<true>(*board, scene.picture.data());
        // (the tap keeps palette entries: made colours by the palette they were drawn with)
        std::vector<uint16_t> pens(scene.picture.size());
        for (size_t n = 0; n < pens.size(); n++) {
            pens[n] = static_cast<uint16_t>(n & 0xFFF);
        }
        std::vector<uint32_t> colours(pens.size());
        Gp9001::Colours(pens.data(), tap.palette.data(), colours.data(), board->video.bulletTint);
        const int chips = board->SplitChips();
        SplitScene(
            scene, tap,
            [chips](int n) {
                if (n == Gp9001::kSplitText) {
                    return SplitLayer{"text", "scroll", 8, ""};
                }
                std::string chip;
                int number = n;
                if (chips == 2) { // (Dogyuun's: the first chip's numbers from 64)
                    chip = n >= 64 ? "chip1-" : "chip2-";
                    number = n % 64;
                } else if (chips == 3) { // (Batsugun's: the first chip's odd)
                    chip = n & 1 ? "chip1-" : "chip2-";
                    number = n / 2;
                }
                const int priority = number / 4, which = number % 4;
                const std::string at = "-p" + std::to_string(priority), extra = "\"priority\": " + std::to_string(priority);
                if (which == 3) {
                    return SplitLayer{chip + "sprites" + at, "objects", 16, extra};
                }
                return SplitLayer{chip + "layer" + std::to_string(which + 1) + at, "scroll", 16, extra};
            },
            [&](uint32_t pen) { return colours[pen & 0xFFF]; });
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
    // --check-video: the GPU's picture against the software model's, pixel for pixel
    void CheckFrame(uint64_t frameCount) {
        if (!checkVideo || !useGpu) {
            return;
        }
        std::vector<uint32_t> soft(static_cast<size_t>(kWidth) * kHeight), hard(soft.size());
        board->Picture(soft.data());
        gpu.ReadScreen(hard.data());
        size_t wrong = 0;
        for (size_t i = 0; i < soft.size(); i++) {
            wrong += soft[i] != hard[i];
        }
        checkedFrames++;
        if (wrong) {
            wrongFrames++;
            if (wrongFrames <= 5) {
                fprintf(stderr, "check-video: frame %llu: %zu pixels differ (%u sprites)\n", static_cast<unsigned long long>(frameCount + 1), wrong,
                        gpu.spritesDrawn);
                if (!checkShots.empty()) {
                    WritePng((checkShots + "-" + std::to_string(frameCount + 1) + "-soft.png").c_str(), soft.data(), kWidth, kHeight);
                    WritePng((checkShots + "-" + std::to_string(frameCount + 1) + "-gpu.png").c_str(), hard.data(), kWidth, kHeight);
                }
            }
        }
    }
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
    Toaplan2::Aside m_looks[2];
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
        if (checkVideo && useGpu) {
            fprintf(stderr, "check-video: %llu of %llu frames differed; most sprites in a frame: %u\n", static_cast<unsigned long long>(wrongFrames),
                    static_cast<unsigned long long>(checkedFrames), maxSprites);
        }
        if (getenv("SPELUNK_REPORT_STATE")) {
            fprintf(stderr, "state: frame %llu hash %016llx vram %016llx\n", static_cast<unsigned long long>(board->frame),
                    static_cast<unsigned long long>(board->StateHash()), 0ull);
        }
        return checkVideo && wrongFrames ? 1 : 0;
    }

private:
    SceneCapture m_scene;
    uint32_t picturesBefore = 0;
    bool m_pointSet = false, m_changed = false;
    std::vector<uint8_t> m_point, m_now;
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

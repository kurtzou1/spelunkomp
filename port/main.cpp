// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The game in a window: the board's picture each frame, the keyboard and gamepads as the cabinet's controls.
// What is the board's own way (its picture, its training tools' memory, its EEPROM and sound) is in port/hw_cv1000.h
// and port/hw_cave68k.h. A CV1000's picture is the native renderer's (port/gpu.h: the game's draw lists run on the
// GPU); --software shows the software blitter's through SDL's renderer instead.
//
//   <game> --roms SET.zip|SET.7z|FOLDER [--settings settings.ini] [--saves FOLDER] [--fullscreen]
// (the launcher starts it so; game.cfg is built in)
//
// Keys: arrows and Z X C V (player 1's stick and buttons), Enter start, 5 coin (player 2: I K J L, Q W E A, 2, 6), F2 the board's test switch, F3 or 9
// service, Esc or F1 the in-game menu (save states, speed, features, coin, reset, quit; Tab too if no control has
// it), F5 / F9 save and load a state, F6 / F7 the slot before and after, P pause, O a frame on while paused (as do
// Tab and a gamepad's right trigger, fast forward's, while paused), - and = slower and faster, F11 or Alt+Enter full
// screen, F12 a screenshot (the saves folder's screenshots/). A key a control has been given (the launcher's
// Controllers page) does only that. Gamepads: the Controllers page says which is which player's (or Not used), the rest
// go, in the order they were connected, to the players without one; Guide or Start and Select together
// opens the menu and closes it (the launcher's Menu button can add the left stick's click, or leave only Start and
// Select: recomp-common/menu_buttons.h). The menu's own controls and the mouse: recomp-common/menu_sdl.h.
//
// Input lag (docs/LAG.md): the host's devices are read when the game reads its ports (once a frame, in its vertical
// sync interrupt), not at the top of the host's loop, and each frame is shown as soon as it is done.
#include "../recomp-common/start_launcher.h"
#include "auto_ahead.h"
#include "early_frame.h"
#include "ghost_files.h"
#include "ghost_keeper.h"
#include "ghost_shown.h"
#include "keep_awake.h"
#include "../machine/read_file.h"
#include "../machine/board.h"
#include "../recomp-common/arcade_screen.h"
#include "../recomp-common/borderless.h"
#include "../recomp-common/button_panel.h"
#include "../recomp-common/crt_picture.h"
#include "../recomp-common/gamepads.h"
#include "../recomp-common/hotkey.h"
#include "../recomp-common/idle_cursor.h"
#include "../recomp-common/menu.h"
#include "../recomp-common/menu_layout.h"
#include "../recomp-common/menu_sdl.h"
#include "../recomp-common/menu_theme_file.h"
#include "../recomp-common/preview_frames.h"
#include "../recomp-common/menu_turn.h"
#include "../recomp-common/own_shaders.h"
#include "../recomp-common/state_slots.h"
#include "../assets/icon/icon_png.h"
#include "../runtime/board_settings.h"
#include "../runtime/dodge.h"
#include "../runtime/game.h"
#include "../runtime/hit_boxes.h"
#include "../runtime/romset.h"
#include "../runtime/score_table.h"
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_INTERPRETED_ONLY)
#include "../runtime/todays_ranking.h"
#endif
#include "../runtime/state.h"
#include "bfi.h"
#include "bindings.h"
#include "build_note.h"
#include "crash_log.h"
#include "host_time.h"
#include "hud.h"
#include "i18n.h"
#include "online.h"
#include "png_write.h"
#include "replay_file.h"
#include "replay_marks.h"
#include "shading.h"
#include "sound_filter.h"
#include "state_file.h"
#include "state_saver.h"
#include "window_geometry.h"
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_SH2) && !defined(SPELUNK_INTERPRETED_ONLY)
#include "soundtrack.h"
#endif
#include "gadgets.h"
#include "loading.h"
#include "../runtime/dodge_custom.h"
#include "backdrop.h"
#include "side_art.h"
#include "touch.h"
#ifdef __ANDROID__
#include "android.h"
#endif
#if defined(SPELUNK_SSV)
#include "hw_ssv.h"
#elif defined(SPELUNK_SEIBUV30) || defined(SPELUNK_SEIBUCOP)
#include "hw_seibuv30.h"
#elif defined(SPELUNK_SEIBUSPI)
#include "hw_seibuspi.h"
#elif defined(SPELUNK_PSIKYOSH)
#include "hw_psikyosh.h"
#elif defined(SPELUNK_SKNS)
#include "hw_skns.h"
#elif defined(SPELUNK_PGM)
#include "hw_pgm.h"
#define SPELUNK_VOICE_VOLUMES // (Music and Effects volume by the sound chip's voices: the board's SetVolumes)
#elif defined(SPELUNK_TOAPLAN2)
#include "hw_toaplan2.h"
#elif defined(SPELUNK_PSIKYO)
#include "hw_psikyo.h"
#elif defined(SPELUNK_TAITOF2)
#include "hw_taitof2.h"
#elif defined(SPELUNK_SETA)
#include "hw_seta.h"
#elif defined(SPELUNK_LINDA)
#include "hw_linda.h"
#elif defined(SPELUNK_CAVE68K)
#include "hw_cave68k.h"
#define SPELUNK_VOICE_VOLUMES
#else
#include "hw_cv1000.h"
#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // (on Android the game is a library: its main is called by its activity, port/android.cpp)

#include <algorithm>
#include <deque>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <sstream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <zlib.h>

using namespace spelunk;

namespace {
// The window's icon: assets/icon's picture (icon_png.h, without its tile). recomp-common's icon.h does this once this
// repository's copy of it is synced past recomp-common #109
void SetWindowIcon(SDL_Window *window) {
    SDL_Surface *loaded = window ? SDL_LoadPNG_IO(SDL_IOFromConstMem(kIconPng, kIconPngSize), true) : nullptr;
    if (!loaded) {
        return;
    }
    if (SDL_Surface *icon = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32)) {
        SDL_SetWindowIcon(window, icon);
        SDL_DestroySurface(icon);
    }
    SDL_DestroySurface(loaded);
}

// A player's controls as the board's input is made from them: its stick and buttons, and Rapid shot (made into
// presses of button 1 / button 2 by Autofire, never given to the board as itself)
constexpr uint32_t kBoardBits = 0xFFu | port::kRapidBit | port::kRapid2Bit;
static_assert(port::kRapidBit == kInRapidShot, "Rapid shot's bit, the same in the port and in Autofire");
static_assert(port::kRapid2Bit == kInRapidShot2, "Second rapid shot's bit, the same in the port and in Autofire");

// The Alternative modes' Attract mode page (its Start: the port's own, every game's)
constexpr const char *kAttractPage = "Attract mode";
// (the Game page's Scene export page: port/scene.h; its Clip length is a toolkit feature, runtime/features.cpp)
constexpr const char *kScenePage = "Scene export";
constexpr const char *kReplaysPage = "Replays";

using port::Hw;

// The features the launcher has and the in-game menu leaves out, so that the menu is what a player changes while
// playing (the user's playtest of cps2recomp, 2026-11-29): the settings that are set once. --list-features marks them
// for the launcher's Settings page (the board's own settings are the card on a game's page, the match's readouts the
// Online page's; the autofire is the Controllers page's too, and kept in the menu)
constexpr const char *kInLauncher[] = {
    "renderer",                                                                          // how the picture is drawn
    "crt_output", "crt_display",                                                         // the arcade monitor's mode
    "online_ping", "online_delay", "online_hide_names",                                  // how a match shows
    "online_side",                                                                       // set before hosting or joining
    "menu_orientation",                                                                  // how the monitor stands
    "boot", "keep_awake",                                                                // how the game starts and runs
    "scene_clip_length",                                                                 // export sizes
    "display_borderless",                                                                // how full screen is made
};
// ... and those both have: the shader, chosen in the menu while playing and on the launcher's Settings page, where
// Your own's preset is chosen from the shaders folder it opens (a tester, 2026-12-07: "impossible to find" there); and
// the slowdown, which takes effect on the next frame (setTiming, before each one), so a slow device can try Light or
// Lighter in a busy scene (the user, 2026-12-09). Online it is the host's, and fixed for the match
// (fixedForMatch). And the scanline direction, beside the shader it turns (the user, 2026-12-16: "that option should
// be in the in game menu"); read as each frame is shown, so a change shows at once
constexpr const char *kInBoth[] = {"screen", "shader", "scanline_direction", "slowdown"};
bool InGameMenu(const recomp::FeatureInfo &feature) {
    const std::string name = feature.name, category = feature.category;
    if (category == recomp::layout::kBoard || category == "Arcade monitor") {
        return false; // (the board's operator settings: the launcher's Board card; the CRT: its Settings)
    }
    return std::none_of(std::begin(kInLauncher), std::end(kInLauncher), [&name](const char *one) { return name == one; });
}
// The order a page's rows come in: those most often changed first (the rest after them, as the game lists them)
int MenuRank(const std::string &name) {
    static const char *const kOrder[] = {
        "free_play", "slowdown", "run_ahead", "early_frame", "one_frame_less",                      // Game
        "autofire_1", "autofire_2", "autofire_3", "autofire_4", "autofire_5", "autofire_6",
        "shader", "screen", "aspect", "scaling", "display_vsync", "black_frame_insertion", "overlay_opacity", "overlay_text", "overlay_font", "fps_counter", "input_lag", // Display
        "sound_filter",                                                                              // Sound
        "start_stage", "to_boss", "out_of_harm", "endless_ships", "endless_bombs", "practice_point", "rewind", "rewind_countdown", "fast_forward",
        "input_display", "speed_readout", "readouts", "hit_boxes",                                   // Training
        "gadgets", "side_art", "side_art_picture", "side_art_size", "side_art_blur",                 // Gadgets, Side art
    };
    // (each gadget's own feature, runtime/game.h's GadgetFeatures: in their own order, where "gadgets" is)
    const std::string ranked = name.rfind("gadget_", 0) == 0 ? "gadgets" : name;
    for (size_t i = 0; i < std::size(kOrder); i++) {
        if (ranked == kOrder[i]) {
            return static_cast<int>(i);
        }
    }
    return static_cast<int>(std::size(kOrder));
}

// The board's picture for an arcade monitor (recomp-common/arcade_sdl.h and arcade_screen.h): its columns and lines as
// it sends them, a game made for a monitor on its side too (the monitor is turned as the cabinet's was), and its frame
// rate. CV1000 320 x 240 at 60.02 Hz; Cave's 68000 board 320 x 240 (Mazinger Z 384) at 57.44 Hz; the PGM 448 x 224 at
// 59.19 Hz
const recomp::sdl::ArcadeBoard kArcadeBoard{Hw::kWidth, Hw::kHeight, 1e9 / static_cast<double>(Hw::kFrameTime.count())};

// The Arcade monitor page, the game program's own features (runtime/game.h: AddProgramFeatures), as cps2recomp has
// it: two, set on the launcher (kFeatureLauncherOnly) so that a mode the monitor may not take is never chosen in the menu
// while playing. CRT output (off, a TV or an arcade monitor) and CRT screen (Auto finds the CRT by its desktop); the rest
// follows: full screen on that screen, a super resolution of the game's own lines at its exact rate made by Switchres on
// Windows (nothing to install; else a mode the system lists, else the desktop's own), the frames synced to the screen with
// the frame delay, the menu compact. The board's numbers are each game's own (kArcadeBoard)
std::vector<recomp::FeatureInfo> ArcadeFeatures() {
    using namespace recomp::sdl;
    static const std::string output = CrtOutputDescription(kArcadeBoard);
    std::vector<recomp::FeatureInfo> list;
    list.push_back({"crt_output", "Arcade monitor", "CRT output", output.c_str(), kFeatureLauncherOnly,
                    std::vector<std::string>(std::begin(kCrtOutputNames), std::end(kCrtOutputNames))});
    list.push_back({"crt_display", "Arcade monitor", "CRT screen", kCrtScreenDescription, kFeatureLauncherOnly,
                    std::vector<std::string>(std::begin(kCrtScreenNames), std::end(kCrtScreenNames))});
#ifndef __ANDROID__
    // (the Display page's Full screen as: recomp-common/borderless.h; set on the launcher (kInLauncher), not on a phone)
    static const std::string borderless = BorderlessDescription("F11 and Alt+Enter", true);
    list.push_back({kBorderlessFeature, "Display", kBorderlessName, borderless.c_str(), 0,
                    std::vector<std::string>(std::begin(kBorderlessChoices), std::end(kBorderlessChoices))});
#endif
    return list;
}

// The board's picture turned `degrees` clockwise and drawn `outW` x `outH` (each pixel the nearest board pixel's: the
// Aspect feature's shape can make the two directions' scales unlike)
void TurnTo(const uint32_t *in, int degrees, int outW, int outH, std::vector<uint32_t> &out) {
    const int w = Hw::kWidth, h = Hw::kHeight;
    const int tw = degrees % 180 ? h : w, th = degrees % 180 ? w : h;
    out.resize(static_cast<size_t>(outW) * outH);
    for (int oy = 0; oy < outH; oy++) {
        for (int ox = 0; ox < outW; ox++) {
            const int tx = static_cast<int>(static_cast<int64_t>(ox) * tw / outW), ty = static_cast<int>(static_cast<int64_t>(oy) * th / outH);
            int x = tx, y = ty;
            switch (degrees) {
            case 90: x = ty; y = h - 1 - tx; break;
            case 180: x = w - 1 - tx; y = h - 1 - ty; break;
            case 270: x = w - 1 - ty; y = tx; break;
            default: break;
            }
            out[static_cast<size_t>(oy) * outW + ox] = in[static_cast<size_t>(y) * w + x];
        }
    }
}

// ... at `scale` times its size in both directions
void Turn(const uint32_t *in, int degrees, int scale, std::vector<uint32_t> &out, int &outW, int &outH) {
    outW = (degrees % 180 ? Hw::kHeight : Hw::kWidth) * scale;
    outH = (degrees % 180 ? Hw::kWidth : Hw::kHeight) * scale;
    TurnTo(in, degrees, outW, outH, out);
}

// The boxes of the frame on show: the board shows a frame's picture some frames after the code that made it ran
// (Hw::kPictureLag: a CV1000's draw list is drawn the frame after it is made and shown the frame after that), so the
// boxes are kept by the board's frame and those of the frame the picture is from given (a frame not kept, after a
// rewind or a state loaded: the boxes as they are now)
uint64_t PictureLagNow([[maybe_unused]] const Board &board) {
#if defined(SPELUNK_SH2) || defined(SPELUNK_INTERPRETED_ONLY)
    return Hw::kPictureLag;
#elif defined(SPELUNK_PGM)
    return Hw::kPictureLag; // (One frame less rests while the boxes are shown: beforeFrame)
#elif defined(SPELUNK_CAVE68K)
    return board.oneFrameLess ? 0 : Hw::kPictureLag;
#else
    return Hw::kPictureLag - (board.blitter.oneFrameLess ? 1 : 0);
#endif
}
const std::vector<HitBox> &ShownHitBoxes(const Board &board) {
    struct Kept {
        uint64_t frame = ~0ull;
        std::vector<HitBox> boxes;
    };
    static Kept kept[8];
    Kept &now = kept[board.frame % 8];
    now.frame = board.frame;
    now.boxes.clear();
    ThisGame().hitBoxes(board, now.boxes);
    const uint64_t picLag = PictureLagNow(board);
    const Kept &then = kept[(board.frame - picLag) % 8];
    return then.frame == board.frame - picLag ? then.boxes : now.boxes;
}

// The game's hit boxes (Game::hitBoxes) drawn on the tools' picture: turned as the picture is, at its scale, each kind
// in the colour the Hit boxes page gives it (runtime/hit_boxes.h)
void MarkHitBoxes(port::Hud &hud, const Board &board, int degrees, const std::vector<int> &features) {
    const std::vector<HitBox> &boxes = ShownHitBoxes(board);
    const float w = Hw::kWidth, h = Hw::kHeight;
    // (the tools' picture is the picture's shape as shown: its scale across and down may differ, the Aspect feature)
    const float sx = hud.width / (degrees % 180 ? h : w), sy = hud.height / (degrees % 180 ? w : h);
    uint32_t fill[HitBox::kKinds], edge[HitBox::kKinds];
    bool shown[HitBox::kKinds];
    for (int k = 0; k < HitBox::kKinds; k++) {
        const size_t at = FeatureIndex(hitboxes::Kind(static_cast<HitBox::Kind>(k)).name);
        shown[k] = hitboxes::Style(static_cast<HitBox::Kind>(k), at < features.size() ? features[at] : 0, fill[k], edge[k]);
    }
    for (const HitBox &b : boxes) {
        if (b.kind >= HitBox::kKinds || !shown[b.kind]) {
            continue;
        }
        // (the box's corners where Turn puts the board's pixels)
        float x0 = b.x0, y0 = b.y0, x1 = b.x1, y1 = b.y1;
        switch (degrees) {
        case 90: x0 = h - b.y1; x1 = h - b.y0; y0 = b.x0; y1 = b.x1; break;
        case 180: x0 = w - b.x1; x1 = w - b.x0; y0 = h - b.y1; y1 = h - b.y0; break;
        case 270: x0 = b.y0; x1 = b.y1; y0 = w - b.x1; y1 = w - b.x0; break;
        default: break;
        }
        int px0 = static_cast<int>(std::floor(x0 * sx)), py0 = static_cast<int>(std::floor(y0 * sy));
        int px1 = std::max(px0 + 1, static_cast<int>(std::ceil(x1 * sx))), py1 = std::max(py0 + 1, static_cast<int>(std::ceil(y1 * sy)));
        if (px1 - px0 < 3 && py1 - py0 < 3) {
            // (a point: a dot a board pixel across about it, to be seen over the bullet)
            px0 = (px0 + px1) / 2 - 1;
            py0 = (py0 + py1) / 2 - 1;
            px1 = px0 + 3;
            py1 = py0 + 3;
        }
        uint32_t paint = fill[b.kind];
        if (b.kind == HitBox::Bullet && (px1 - px0 > 3 || py1 - py0 > 3)) {
            // (a bullet the game gives a box, not a point: see-through, the bullet to be seen in it)
            paint = (paint & 0x00FFFFFFu) | 0x70000000u;
        }
        hud.Mark(px0, py0, px1, py1, paint, edge[b.kind]);
    }
}

// The ghost (port/ghost_shown.h) drawn on the tools' picture, turned and at its scale as the hit boxes are
void DrawGhost(port::Hud &hud, const port::GhostShown &ghost, const Board &board, int degrees, int rotate, port::GhostShown::Shows shows) {
    const float w = Hw::kWidth, h = Hw::kHeight;
    const float sx = static_cast<float>(hud.width) / (degrees % 180 ? h : w), sy = static_cast<float>(hud.height) / (degrees % 180 ? w : h);
    const int lead = static_cast<int>(static_cast<int64_t>(board.frame) - static_cast<int64_t>(PictureLagNow(board)) - static_cast<int64_t>(ghost.Frame()));
    ghost.Draw(hud, lead, shows, rotate, Hw::kWidth, Hw::kHeight, ShownHitBoxes(board), board.frame, [=](float x, float y) {
        switch (degrees) {
        case 90: return port::Hud::Point{(h - y) * sx, x * sy};
        case 180: return port::Hud::Point{(w - x) * sx, (h - y) * sy};
        case 270: return port::Hud::Point{y * sx, (w - x) * sy};
        default: return port::Hud::Point{x * sx, y * sy};
        }
    });
}

// The Display page's Shader's presets, in the order of its choices after Off (the folders and files of RetroArch's
// slang-shaders, copied to shaders/ beside the program by tools/shaders.py; cps2recomp's list, so the ports' menus
// match, with CRT Newpixie among the CRTs), then Your own (kYourOwnShader, runtime/own_shader.h), which has none. A
// choice is kept by name (kShaderIds there), so this order is free.
const char *const kShaderPresets[] = {
    "crt/crt-geom-mini.slangp", "crt/crt-lottes.slangp", "crt/crt-royale.slangp", "crt/crt-guest-advanced-fast.slangp",
    "crt/zfast-crt.slangp", "crt/newpixie-crt.slangp",
    "cathode/cathode.slangp", "retro-crisis/crt-dos-clean.slangp", "retro-crisis/crt-dos-dirty.slangp",
    "retro-crisis/crt-dos-scanlines.slangp",
    "scanlines/scanline-fract.slangp",
    "pixel-art-scaling/sharp-bilinear-scanlines.slangp", "scanlines/ossc.slangp",
    "scanlines/integer-scaling-scanlines.slangp", "edge-smoothing/xbrz/xbrz-freescale-multipass.slangp",
    "edge-smoothing/scalefx/scalefx.slangp",
};
static_assert(std::size(kShaderPresets) + 2 == kShaderCount, "a preset for every choice but Off and Your own");

// Your own's presets (recomp-common/own_shaders.h): the shaders folder every game shares, in the launcher's folder
// (named so; the launcher says where in RECOMP_SHADERS), and this game's own, beside its settings.ini
constexpr const char *kLauncherName = "Spelunkomp";
struct OwnShaderFolders {
    std::filesystem::path game, shared;
};
OwnShaderFolders OwnShaderFoldersOf(const std::string &settingsPath) {
    if (settingsPath.empty()) {
        return {{}, recomp::shaders::SharedFolder({}, kLauncherName)}; // (RECOMP_SHADERS, if any)
    }
    const std::filesystem::path folder = recomp::shaders::PathOf(settingsPath).parent_path();
    return {recomp::shaders::GameFolder(folder), recomp::shaders::SharedFolder(folder, kLauncherName)};
}

// The port's own shaders: beside the program, or in a macOS app its Resources; SPELUNK_SHADERS for another folder
std::filesystem::path BuiltInShaders() {
    namespace fs = std::filesystem;
    if (const char *folder = getenv("SPELUNK_SHADERS")) {
        return fs::path(folder);
    }
    std::error_code error;
    const char *base = SDL_GetBasePath();
    const fs::path program = base ? fs::path(base) : fs::path(".");
    for (const fs::path &at : {program / "shaders", program / ".." / "Resources" / "shaders"}) {
        if (fs::is_directory(at, error)) {
            return at;
        }
    }
    return program / "shaders";
}

// The preset file the Shader feature's choice `value` names; "" for none (Off; or Your own with none, and `why`).
// Your own: the player's preset named `own` ("": the first found), in this game's shaders folder or the shared one
std::string ShaderPreset(int value, const std::string &settingsPath, const std::string &own, std::string &why) {
    why.clear();
    if (value == kYourOwnShader) {
        const OwnShaderFolders folders = OwnShaderFoldersOf(settingsPath);
        const std::vector<recomp::shaders::Preset> found = recomp::shaders::Find(folders.game, folders.shared);
        const recomp::shaders::Preset *preset = recomp::shaders::Pick(found, own, why);
        if (!preset) {
            why += " (" + recomp::shaders::Utf8(folders.shared) + ")";
        }
        return preset ? recomp::shaders::Utf8(preset->file) : "";
    }
    const int entry = value - 1; // (kShaderPresets' entry)
    if (value < 1 || entry >= static_cast<int>(std::size(kShaderPresets))) {
        return "";
    }
    return (BuiltInShaders() / kShaderPresets[entry]).string();
}

// A preset made for RetroArch's folders (a pack whose paths lead to RetroArch's shaders_slang, as Retro Crisis'),
// drawn from where the player put it: its files looked for in the player's shaders folders, then the port's own
// (recomp-common own_shaders.h's Resolve). `why`: the first one found nowhere.
std::string ResolvedPreset(const std::string &file, const std::string &settingsPath, std::string &why) {
    why.clear();
    if (file.empty()) {
        return file;
    }
    const OwnShaderFolders folders = OwnShaderFoldersOf(settingsPath);
    std::string missing;
    const std::filesystem::path made =
        recomp::shaders::Resolve(recomp::shaders::PathOf(file), {folders.shared, folders.game, BuiltInShaders()}, missing);
    if (!missing.empty()) {
        why = recomp::i18n::TrFormat("{} wasn't found. A pack made for RetroArch needs RetroArch's slang-shaders in the shaders folder too",
                                     {missing});
    }
    return recomp::shaders::Utf8(made);
}

// What Touch movement 1:1 asked of Game::moveShip in a frame, as the game read its controls: where the ship may go, then
// (where it moves) the ship put. Kept with the frame's controls, so that a replay asks the same at the same moment
struct ShipAsks {
    struct Ask {
        float x, y;
        bool put;
    } asked[2];
    int count = 0;
};

// What the frontend reads the host's devices into, when the game asks
struct Controls {
    // Psikyo's 68EC020 boards, Seta's 68000 one, Face's LINDA and Toaplan's second (but FixEight's, whose test switch is a
    // button): the test switch is a DIP switch the games look at only as they start, so a press of it starts the board
    // again with it held
    static bool TestAtPowerOn([[maybe_unused]] const Board &board) {
#if defined(SPELUNK_PSIKYO) || defined(SPELUNK_SETA) || defined(SPELUNK_LINDA)
        return true;
#elif defined(SPELUNK_TOAPLAN2)
        return board.testDip != 0;
#else
        return false;
#endif
    }
    bool testAsked = false; // (TestAtPowerOn: pressed, for the loop to start the board again)
    Board *board = nullptr;
    const port::BoundTable *table = nullptr;
    const recomp::Bindings *bindings = nullptr;
    SDL_Gamepad *pads[recomp::kBindMaxPlayers] = {}; // (each player's, given out by the frontend; nullptr: none)
    port::TouchControls *touch = nullptr; // (a touch screen's: player 1's, beside the keys and player 1's gamepad)
    bool readThisFrame = false;
    bool coinHeld = false, testHeld = false;
    int coinFrames = 0, testFrames = 0;
    // (a press of the test switch, a tap of F2 or the menu's command, is held at least this long: the games look for it
    // held, Guwange half a second, DoDonPachi more than one, most CV1000 games more than two, and a change of screen on
    // the way can start the count again: at 240 frames Deathsmiles MegaBlack Label could still miss it. With 300 every
    // game's test menu opens, and stays open while the switch is still held)
    static constexpr int kTestPressFrames = 300;
    // (TestAtPowerOn: held until the game has looked, however long its start-up takes. Mad Shark looks after its RAM check,
    // some time past the 300th frame, Nostradamus past its 850th; the menu stays once let go)
#ifdef SPELUNK_PSIKYO
    static constexpr int kTestStartFrames = kTestPressFrames;
#elif defined(SPELUNK_TOAPLAN2)
    static constexpr int kTestStartFrames = std::numeric_limits<int>::max(); // (until Reset game: put back, Toaplan's own games leave)
#else
    static constexpr int kTestStartFrames = 1200;
#endif
    bool nineService = true; // (9 is the service switch too, unless a control has been given it)
    uint32_t scripted[2] = {0, 0}, scriptedSystem = 0; // (checks: --press and --system)
    uint64_t reads = 0;
    bool attract = false; // (attract mode: the game is given no controls; the port's loop ends it at Start or a coin)
    // What was pressed to close the menu (the button that chose Load state, say) is not the game's until let go: each
    // player's bits kept back. Only that press: the stick's ways, and a button already held as the menu was last shown
    // (the shot held ready, the menu then closed with Esc), are the game's at once. Start and the coin are kept back
    // either way (Start and Select together close the menu)
    uint32_t heldOver[2] = {0, 0}, menuHeld[2] = {0, 0};
    uint32_t HostBits(int player) const {
        return port::BoundBits(*table, *bindings, player, SDL_GetKeyboardState(nullptr), pads[player]);
    }
    uint32_t HeldNow(int player) const { return HostBits(player) | (player == 0 && touch ? touch->Held() : 0u); }
    void MenuClosed() {
        for (int player = 0; player < 2; player++) {
            const uint32_t ready = (menuHeld[player] & ~(port::kStartBit | port::kCoinBit)) | kInUp | kInDown | kInLeft | kInRight;
            heldOver[player] = HeldNow(player) & ~ready;
        }
    }
    // (once round the loop, for when the game reads nothing: the countdown after the menu, stopped, the boot unseen)
    void FollowHeldOver() {
        if (heldOver[0] | heldOver[1]) {
            heldOver[0] &= HeldNow(0);
            heldOver[1] &= HeldNow(1);
        }
    }

    // The controls given instead of the host's (a replay, a game run unseen): players 1 and 2, then the switches
    const uint32_t *forced = nullptr;
    // This frame's asks of the ship, and those given instead (a replay's)
    ShipAsks asks;
    const ShipAsks *forcedAsks = nullptr;
    bool MoveShip(float &x, float &y, bool put) {
        if (asks.count < static_cast<int>(std::size(asks.asked))) {
            asks.asked[asks.count++] = {x, y, put};
        }
        return ThisGame().moveShip(*board, x, y, put);
    }
    // The features (autofire's, the Controls page: runtime/board_settings.h)
    const std::vector<int> *features = nullptr;
    // (forced controls as held: autofire put in as the frame reads them, as for the host's own. Run-ahead's kept frames)
    bool forcedAutofire = false;

    // The controls as Read would make them now, with nothing changed (the coin's pulse, the test switch's hold): the
    // players' as held (before autofire) and the switches. True when nothing but the players' sticks and buttons is
    // held or under way (no coin, Start, test or service): only then may run-ahead keep its frames
    bool Sample(uint32_t out[3]) const {
        SDL_PumpEvents();
        const bool *keys = SDL_GetKeyboardState(nullptr);
        if (touch && touch->Shown()) {
            return false; // (the touch screen's controls are read once a frame, a tap lasting some frames: not asked twice)
        }
        const uint32_t p1 = port::BoundBits(*table, *bindings, 0, keys, pads[0]) & ~heldOver[0];
        const uint32_t p2 = port::BoundBits(*table, *bindings, 1, keys, pads[1]) & ~heldOver[1];
        out[0] = (p1 & kBoardBits) | scripted[0];
        out[1] = (p2 & kBoardBits) | scripted[1];
        out[2] = scriptedSystem;
        const bool switches = ((p1 | p2) & (port::kStartBit | port::kCoinBit)) || coinHeld || coinFrames > 0 || testFrames > 0 ||
                              keys[SDL_SCANCODE_F2] || keys[SDL_SCANCODE_F3] || (nineService && keys[SDL_SCANCODE_9]);
        return !switches && out[2] == 0 && !attract;
    }

    void Read() {
        if (readThisFrame) {
            return;
        }
        readThisFrame = true;
        reads++;
        asks.count = 0;
        if (forced) {
            for (int i = 0; forcedAsks && ThisGame().moveShip && i < forcedAsks->count; i++) {
                ShipAsks::Ask ask = forcedAsks->asked[i];
                MoveShip(ask.x, ask.y, ask.put);
            }
            board->inputs[0] = forced[0];
            board->inputs[1] = forced[1];
            board->system = forced[2];
            if (forcedAutofire && features) {
                board->inputs[0] = Autofire(board->inputs[0], board->frame, *features);
                board->inputs[1] = Autofire(board->inputs[1], board->frame, *features);
            } else {
                // (Rapid shot is never the board's: controls given as they are, the boot's scripted ones, without it)
                board->inputs[0] &= ~kInRapidShots;
                board->inputs[1] &= ~kInRapidShots;
            }
            return;
        }
        SDL_PumpEvents();
        const bool *keys = SDL_GetKeyboardState(nullptr);
        uint32_t p1 = port::BoundBits(*table, *bindings, 0, keys, pads[0]);
        if (touch) {
            touch->Feed(); // (the fingers as they are now, as the keys are: no frame later)
            const uint32_t fingers = touch->Read(false);
            static_assert(Game::kTouchStart == port::kStartBit);
            p1 |= ThisGame().touchButtons ? ThisGame().touchButtons(*board, fingers) : fingers;
            if (ThisGame().touchLabel) {
                for (int b = 0; b < port::kButtons; b++) {
                    touch->Relabel(b, ThisGame().touchLabel(*board, b));
                }
            }
        }
        uint32_t p2 = port::BoundBits(*table, *bindings, 1, keys, pads[1]);
        heldOver[0] &= p1;
        heldOver[1] &= p2;
        p1 &= ~heldOver[0];
        p2 &= ~heldOver[1];
        board->inputs[0] = (p1 & kBoardBits) | scripted[0];
        board->inputs[1] = (p2 & kBoardBits) | scripted[1];
        if (!features) {
            board->inputs[0] &= ~kInRapidShots;
            board->inputs[1] &= ~kInRapidShots;
        }
        // (autofire: the buttons it is on for let go on some frames while held, by the board's frame number, so a
        // replay of what was read, rewind and run-ahead's frames have the same)
        if (features) {
            board->inputs[0] = Autofire(board->inputs[0], board->frame, *features);
            board->inputs[1] = Autofire(board->inputs[1], board->frame, *features);
        }
        uint32_t system = scriptedSystem;
        system |= (p1 & port::kStartBit) ? kSysStart1 : 0;
        system |= (p2 & port::kStartBit) ? kSysStart2 : 0;
        // (a coin is a pulse a few frames long, however long the button is held)
        const bool coin = ((p1 | p2) & port::kCoinBit) != 0;
        if (coin && !coinHeld) {
            coinFrames = 4;
        }
        coinHeld = coin;
        if (coinFrames > 0) {
            coinFrames--;
            system |= kSysCoin1;
        }
        const bool test = keys[SDL_SCANCODE_F2];
        if (test && !testHeld) {
            if (TestAtPowerOn(*board)) {
                testAsked = true;
            } else {
                testFrames = kTestPressFrames;
            }
        }
        testHeld = test;
        if (test || testFrames > 0) {
            system |= kSysTest;
            testFrames -= testFrames > 0;
        }
        if (keys[SDL_SCANCODE_F3] || (nineService && keys[SDL_SCANCODE_9])) {
            system |= kSysService;
        }
        if (attract) {
            board->inputs[0] = board->inputs[1] = 0;
            system &= ~static_cast<uint32_t>(kSysStart1 | kSysStart2 | kSysCoin1);
        }
        board->system = system;
    }
};

} // namespace

// The sound device's buffer, frames: small, so that little waits there (docs/LAG.md's Sound). On Android it is a
// whole number of the device's own blocks (GameActivity.java's RECOMP_AUDIO_BURST, often 192 or 240), at least
// 10 ms of them: 256, the size elsewhere, is no multiple of those, and AAudio given it (with room for only two) ran
// short at a steady beat, a crackle every half second or so (a Retroid Pocket 5, cps2recomp). SPELUNK_AUDIO_FRAMES
// sets it.
static int AudioFrames() {
    if (const char *forced = getenv("SPELUNK_AUDIO_FRAMES"); forced && atoi(forced) > 0) {
        return atoi(forced);
    }
#ifdef __ANDROID__
    const char *burstText = getenv("RECOMP_AUDIO_BURST");
    const char *rateText = getenv("RECOMP_AUDIO_RATE");
    const int burst = burstText ? atoi(burstText) : 0;
    const int rate = rateText && atoi(rateText) > 0 ? atoi(rateText) : 48000;
    if (burst <= 0) {
        return rate / 50; // (not told: 20 ms, SDL's own choice on Android)
    }
    const int least = rate / 100;
    return std::max(1, (least + burst - 1) / burst) * burst;
#else
    return 256;
#endif
}

int main(int argc, char **argv) {
#ifdef __ANDROID__
    port::StartOnAndroid();
#else
    port::KeepLogOnCrash(); // (the output written as it goes, so a crash keeps logs/game.log: port/crash_log.h)
    AddProgramFeatures(ArcadeFeatures()); // (not on a phone: it has no arcade monitor)
#endif
    std::string configPath, romFolder = "rom", savesFolder, settingsPath, forcedFeatures;
    int windowSizeW = 0, windowSizeH = 0; // (--window-size)
    std::string shaderFile; // (--shader FILE: that preset, whatever the Shader feature says)
    bool fullscreen = false, mute = false, softwareOnly = false, checkVideo = false, rollbackTest = false;
    uint64_t stopAfter = 0, frameCount = 0, netMenuHostAt = 0, beginNowAt = 0, attractAt = 0, commandAt = 0, exportAt = 0;
    int commandAtWhich = 0;
    // (checks: --real-time, a run of --frames paced as play is, with its sound; --speed, the Speed row's place;
    // --step-test FRAME:N, stopped at FRAME and then N frames on one at a time, then on as before)
    bool realTime = false;
    int speedAtStart = -1;
    uint64_t stepTestAt = 0, stepTestLeft = 0;
    std::map<uint64_t, bool> sceneShots; // (--save-scene FRAME, --record-clip FRAME: the scene export at a frame)
    std::map<uint64_t, std::string> shots, windowShots, gpuWindowShots; // (--window-shot: the window's own pixels, as scaled)
    std::map<uint64_t, std::string> ramDumps;           // (--dump-ram FRAME:file: main RAM as the board holds it, for finding a game's facts)
    std::string windowShotNow, pictureLog; // (--picture-log FILE: a line per frame, the frame and a hash of the picture shown)
    std::string soundLog; // (--sound-log FILE: the sound as the board made it, each frame's, raw: checks)
    std::string startState; // (--load-state FILE: the board as a headless runner's state, at the start)
    std::string sideArtOut; // (--make-side-art FOLDER: the run through game.cfg's side art moments, unseen: port/side_art.h)
    bool hiddenWindow = false, sideArtHere = false;
    // (--preview: the launcher's Big Picture's live picture, recomp-common/preview_frames.h: a new board's attract show,
    // unseen and unheard, no controls, nothing saved, every other frame sent down the standard output)
    bool preview = false, previewFast = false; // (--preview-video: the same, as fast as the machine goes: the launcher's
                                               // Videos for Big Picture, recomp-common launcher/src/clips.h)
    recomp::preview::Writer previewOut;
    int sideArtRun = -1;
    std::string inputLog; // (--input-log FILE: a line per frame, the board's frame and the controls the game was given: checks)
    std::string stateLog; // (--state-log FILE: a line per game frame, the board's frame and its state's hash after it: checks)
    // (--record-replay FRAME:FILE, --play-replay FRAME:FILE: a replay file recorded from FRAME until the program ends,
    // or played from FRAME: checks)
    std::string replayRecordFile, replayPlayFile;
    uint64_t replayRecordAt = 0, replayPlayAt = 0, ghostStartAt = 0;
    std::string replayKeys; // (a check's --replay-keys FRAME:KEYS: replayWatch)
    uint64_t replayKeysFrom = 0;
    std::string ghostAsked; // (a check's --ghost: the one chosen, as the menu keeps it)
    bool replayAtLaunch = false; // (--replay FILE: the player has played nothing yet, so nothing of theirs is written first)
    struct Held {
        uint64_t from, count;
        uint32_t bits;
        int player;
    };
    std::vector<Held> held;
    // (checks: --drag FRAME:COUNT:X0,Y0:X1,Y1[:HOLD], a finger on the touch screen put down at FRAME at X0,Y0 (the
    // window's width and height 1), moved evenly to X1,Y1 over COUNT frames, held there HOLD frames and lifted; each
    // frame's steering logged)
    struct Drag {
        uint64_t from, count, hold;
        float x0, y0, x1, y1;
    };
    std::vector<Drag> drags;
    bool touchDirect = false; // (checks: --touch-direct, the drags 1:1 as with Touch movement 1:1, where it is no feature)
    bool touchAutoShot = false; // (checks: --touch-auto-shot, the Auto shot touch profile, where it is no feature)
    struct MenuTest {
        uint64_t frame;
        std::string keys, shot;
    };
    std::vector<MenuTest> menuTests;
    // --setup-test FRAME:EVENTS:PREFIX (checks): the menu's Set up buttons opened at that frame and EVENTS (comma-separated)
    // sent to it as a player's would be: kKEY (a key down and up, SDL's name: kZ, kReturn), dKEY (down only: held), bNAME
    // (a gamepad button down and up, SDL's name: a, dpup, leftshoulder, start), shotNAME (PREFIX-NAME.png of the panel),
    // proofKEY (the game's own reading of the controls with that key held: what the bindings now make of it), feedKEY
    // (and the game is given those controls from the next frame on)
    struct SetupTest {
        uint64_t frame;
        std::string events, prefix;
    };
    std::vector<SetupTest> setupTests;
    port::OnlineOptions online; // (--host, --join, --net-*: port/online.h)
    for (int i = 1; i < argc; i++) {
        if (online.Take(argc, argv, i)) {
            continue;
        }
        const std::string a = argv[i];
        if (a == "--list-features") {
            if (!BoardSettingsProblem().empty()) {
                fprintf(stderr, "%s\n", BoardSettingsProblem().c_str()); // (game.cfg's board options: runtime/board_settings.h)
                return 1;
            }
            // (what the launcher shows, all else being the in-game menu's alone: what has to be set before the game starts,
            // recomp-common settings.h's kFeatureLauncher. The board's own settings are a card on the game's page, and
            // the autofire is the Controllers page's: launcher/src/description.cpp)
            fputs(port::LauncherFeatureList().c_str(), stdout); // (the launcher's Settings page, and its note)
            return 0;
        }
        if (a == "--game" && i + 1 < argc) {
            configPath = argv[++i];
        } else if (a == "--roms" && i + 1 < argc) {
            romFolder = argv[++i];
        } else if (a == "--settings" && i + 1 < argc) {
            settingsPath = argv[++i];
        } else if (a == "--saves" && i + 1 < argc) {
            savesFolder = argv[++i];
        } else if (a == "--fullscreen") {
            fullscreen = true;
        } else if (a == "--mute") {
            mute = true;
        } else if (a == "--software") {
            softwareOnly = true; // (the software blitter's picture through SDL's renderer: the reference)
        } else if (a == "--check-video") {
            checkVideo = true; // (the software blitter run beside the GPU, and the two pictures compared each frame)
        } else if (a == "--frames" && i + 1 < argc) {
            stopAfter = strtoull(argv[++i], nullptr, 0); // (checks: quit after this many frames)
        } else if (a == "--shot" && i + 1 < argc) {
            const std::string v = argv[++i]; // FRAME:file.png (the picture as the window shows it)
            shots[strtoull(v.substr(0, v.find(':')).c_str(), nullptr, 0)] = v.substr(v.find(':') + 1);
        } else if (a == "--gpu-window-shot" && i + 1 < argc) {
            const std::string v = argv[++i]; // FRAME:file.png (checks: the whole window as the GPU draws it, backdrop and layers too)
            gpuWindowShots[strtoull(v.substr(0, v.find(':')).c_str(), nullptr, 0)] = v.substr(v.find(':') + 1);
        } else if (a == "--save-scene" && i + 1 < argc) {
            sceneShots[strtoull(argv[++i], nullptr, 0)] = false; // (checks: Save scene at this frame)
        } else if (a == "--record-clip" && i + 1 < argc) {
            sceneShots[strtoull(argv[++i], nullptr, 0)] = true; // (checks: Record clip from this frame)
        } else if (a == "--dump-ram" && i + 1 < argc) {
            const std::string v = argv[++i];
            ramDumps[strtoull(v.substr(0, v.find(':')).c_str(), nullptr, 0)] = v.substr(v.find(':') + 1);
        } else if (a == "--picture-log" && i + 1 < argc) {
            pictureLog = argv[++i];
        } else if (a == "--sound-log" && i + 1 < argc) {
            soundLog = argv[++i];
        } else if (a == "--load-state" && i + 1 < argc) {
            startState = argv[++i]; // (checks, profiling: the board from a state the headless runner saved, --save-state)
        } else if (a == "--input-log" && i + 1 < argc) {
            inputLog = argv[++i];
        } else if (a == "--state-log" && i + 1 < argc) {
            stateLog = argv[++i];
        } else if (a == "--replay" && i + 1 < argc) {
            replayPlayAt = 1; // (the launcher's Tools tab, Watch: a replay file played from the start, nothing played before it)
            replayPlayFile = argv[++i];
            replayAtLaunch = true;
        } else if ((a == "--record-replay" || a == "--play-replay") && i + 1 < argc) {
            const std::string v = argv[++i];
            (a == "--record-replay" ? replayRecordAt : replayPlayAt) = strtoull(v.substr(0, v.find(':')).c_str(), nullptr, 0);
            (a == "--record-replay" ? replayRecordFile : replayPlayFile) = v.substr(v.find(':') + 1);
        } else if (a == "--replay-keys" && i + 1 < argc) {
            const std::string v = argv[++i];
            replayKeysFrom = strtoull(v.c_str(), nullptr, 0);
            replayKeys = v.substr(std::min(v.size(), v.find(':') + 1));
        } else if (a == "--ghost" && i + 1 < argc) { // ("slot N", or a file by its place in the ghosts folder)
            ghostAsked = argv[++i];
        } else if (a == "--ghost-start" && i + 1 < argc) { // (Play against the ghost, at this frame)
            ghostStartAt = strtoull(argv[++i], nullptr, 0);
        } else if (a == "--window-shot" && i + 1 < argc) {
            const std::string v = argv[++i];
            windowShots[strtoull(v.substr(0, v.find(':')).c_str(), nullptr, 0)] = v.substr(v.find(':') + 1);
        } else if ((a == "--press" || a == "--system") && i + 1 < argc) {
            unsigned long long from = 0, count = 1;
            unsigned bits = 0;
            int player = 1;
            sscanf(argv[++i], "%llu:%llu:%i:%d", &from, &count, &bits, &player); // (checks: FRAME:COUNT:BITS[:PLAYER])
            held.push_back({from, count, bits, a == "--system" ? -1 : (player == 2 ? 1 : 0)});
        } else if (a == "--drag" && i + 1 < argc) {
            Drag d{};
            unsigned long long from = 0, count = 1, hold = 0;
            sscanf(argv[++i], "%llu:%llu:%f,%f:%f,%f:%llu", &from, &count, &d.x0, &d.y0, &d.x1, &d.y1, &hold);
            d.from = from;
            d.count = std::max(1ull, count);
            d.hold = hold;
            drags.push_back(d);
        } else if (a == "--touch-direct") {
            touchDirect = true;
        } else if (a == "--touch-auto-shot") {
            touchAutoShot = true;
        } else if (a == "--menu" && i + 1 < argc) {
            const std::string v = argv[++i]; // FRAME:KEYS:shot.png (u d l r c b n p: the menu's buttons, n and p the tab after and before; w the window shot; 0-9 a finger's tap at that tenth of the way down), for checks
            const size_t c1 = v.find(':'), c2 = v.find(':', c1 + 1);
            menuTests.push_back({strtoull(v.substr(0, c1).c_str(), nullptr, 0), v.substr(c1 + 1, c2 - c1 - 1), v.substr(c2 + 1)});
        } else if (a == "--setup-test" && i + 1 < argc) {
            const std::string v = argv[++i];
            const size_t c1 = v.find(':'), c2 = v.find(':', c1 + 1);
            setupTests.push_back({strtoull(v.substr(0, c1).c_str(), nullptr, 0), v.substr(c1 + 1, c2 - c1 - 1), v.substr(c2 + 1)});
        } else if (a == "--rollback-test") {
            rollbackTest = true; // (checks: every frame run first with other controls, and put back: online play's rollback)
        } else if (a == "--shader" && i + 1 < argc) {
            shaderFile = argv[++i]; // (a RetroArch shader preset, .slangp)
        } else if (a == "--net-menu-host" && i + 1 < argc) {
            netMenuHostAt = strtoull(argv[++i], nullptr, 0); // (tests: the menu's Host a match chosen at this frame)
        } else if (a == "--real-time") {
            realTime = true;
        } else if (a == "--speed" && i + 1 < argc) {
            speedAtStart = atoi(argv[++i]);
        } else if (a == "--step-test" && i + 1 < argc) {
            unsigned long long at = 0, count = 0;
            sscanf(argv[++i], "%llu:%llu", &at, &count);
            stepTestAt = at;
            stepTestLeft = count;
        } else if (a == "--attract" && i + 1 < argc) {
            attractAt = strtoull(argv[++i], nullptr, 0); // (tests: Attract mode's Start chosen at this frame)
        } else if (a == "--export-pictures" && i + 1 < argc) {
            exportAt = strtoull(argv[++i], nullptr, 0); // (tests: the Capture tab's Export pictures chosen at this frame)
        } else if (a == "--begin-now" && i + 1 < argc) {
            beginNowAt = strtoull(argv[++i], nullptr, 0); // (tests: the menu's Begin at the stage chosen at this frame)
        } else if (a == "--command" && i + 1 < argc) {
            // (tests: the game's menu command N, an alternative mode's row (0: Dodge training's Begin), at FRAME)
            sscanf(argv[++i], "%llu:%d", reinterpret_cast<unsigned long long *>(&commandAt), &commandAtWhich);
        } else if (a == "--window-size" && i + 1 < argc) {
            sscanf(argv[++i], "%dx%d", &windowSizeW, &windowSizeH); // (checks: the window's size in points, WxH)
        } else if (a == "--make-side-art" && i + 1 < argc) {
            sideArtOut = argv[++i];
        } else if (a == "--preview" || a == "--preview-video") {
            preview = previewOut.Open();
            previewFast = preview && a == "--preview-video";
        } else if (a == "--make-side-art-here") {
            sideArtHere = true; // (the launcher's Make side art: into the saves folder's side-art/, unless made already)
        } else if (a == "--side-art-run" && i + 1 < argc) {
            sideArtRun = atoi(argv[++i]); // (--make-side-art's: only the moments of this run of theirs, port/side_art.h)
        } else if (a == "--features" && i + 1 < argc) {
            forcedFeatures = argv[++i]; // name=N (or a choice by name),name,-name whatever settings.ini says (checks)
        }
    }
    if (preview) {
        // (a new board's: none of the player's settings, saves or picture read or written)
        settingsPath.clear();
        savesFolder.clear();
        mute = true;
        softwareOnly = true;
        hiddenWindow = true;
        fullscreen = false;
        forcedFeatures = "-run_ahead"; // (no controls: nothing to take lag out of, and half the work)
    }
    if (port::kInterpretedBuild) {
        fprintf(stderr, "%s\n", port::kInterpretedLog); // (the game runs on the interpreters: port/build_note.h)
    }
    GameConfig config;
    std::string error;
    auto board = std::make_unique<Board>();
    Hw hw(board);
    bool ok = true;
    if (configPath.empty()) {
        ParseGameConfig(BuiltInGameConfig(), config);
        if (config.count("id") && recomp::StartLauncher(argc, config.at("id"), "spelunkomp-launcher")) {
            return 0;
        }
    } else {
        ok = ReadGameConfig(configPath, config, error);
    }
    if (ok && !BoardSettingsProblem().empty()) {
        error = BoardSettingsProblem(); // (a declaration in game.cfg that could not be read: runtime/board_settings.h)
        ok = false;
    }
    if (!ok || !LoadSet(romFolder, config, *board, error)) {
        fprintf(stderr, "%s\n", error.c_str());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "spelunkomp", error.c_str(), nullptr);
        return 1;
    }
    const int rotate = atoi(config["rotate"].c_str());
    const std::string gameId = config.count("id") ? config["id"] : "cv1000";
    // Side art's moments (port/side_art.h); with --make-side-art the run is theirs: from the power on with the board's
    // settings as a new board has them, free play and the moments' features and controls, no window shown, no sound,
    // and each moment's picture written; then the program ends
    const port::SideArtPlan sideArtPlan = port::ReadSideArtPlan(config);
    std::multimap<uint64_t, const port::SideArtMoment *> sideArtAt; // (several may share a frame)
    size_t sideArtSaved = 0;
    const std::vector<std::string> sideArtRuns = sideArtPlan.Runs();
    if (sideArtHere) {
        sideArtOut = (savesFolder.empty() ? std::string(".") : savesFolder) + "/side-art";
        if (!sideArtPlan.moments.empty() && port::SideArtMade(sideArtOut, sideArtPlan)) {
            printf("side art: made already in %s\n", sideArtOut.c_str());
            return 0;
        }
    }
    if (!sideArtOut.empty()) {
        if (sideArtPlan.moments.empty()) {
            fprintf(stderr, "side art: none for this game (game.cfg has no side_art_1)\n");
            return 2;
        }
        // (a pixel's shape, which a run of several writes in .pixel-shape for the one making them)
        auto pixelShape = [&]() {
            double aspect = 1;
            if (FILE *f = fopen((sideArtOut + "/.pixel-shape").c_str(), "r")) {
                if (fscanf(f, "%lf", &aspect) != 1) {
                    aspect = 1;
                }
                fclose(f);
            }
            return aspect;
        };
        if (sideArtRuns.size() > 1 && sideArtRun < 0) {
            // (moments that need runs of their own: this program run again for each, one after another, then
            // side-art.txt once every picture is made)
            std::vector<std::string> args = {argv[0], "--make-side-art", sideArtOut, "--side-art-run", "0"};
            if (romFolder != "rom") {
                args.insert(args.end(), {"--roms", romFolder});
            }
            if (!configPath.empty()) {
                args.insert(args.end(), {"--game", configPath});
            }
            for (size_t r = 0; r < sideArtRuns.size(); r++) {
                args[4] = std::to_string(r);
                std::vector<const char *> list;
                for (const std::string &arg : args) {
                    list.push_back(arg.c_str());
                }
                list.push_back(nullptr);
                SDL_Process *run = SDL_CreateProcess(list.data(), false);
                int code = 1;
                if (!run || !SDL_WaitProcess(run, true, &code) || code != 0) {
                    fprintf(stderr, "side art: run %zu of %zu failed\n", r + 1, sideArtRuns.size());
                    if (run) {
                        SDL_DestroyProcess(run);
                    }
                    return 1;
                }
                SDL_DestroyProcess(run);
                port::FinishSideArt(sideArtOut, sideArtPlan, pixelShape(), r + 1 == sideArtRuns.size()); // (the game shows them so far)
            }
            printf("side art: %zu pictures in %zu runs in %s\n", sideArtPlan.moments.size(), sideArtRuns.size(), sideArtOut.c_str());
            return 0;
        }
        const size_t run = sideArtRun < 0 ? 0 : static_cast<size_t>(sideArtRun);
        if (run >= sideArtRuns.size()) {
            fprintf(stderr, "side art: there is no run %zu\n", run);
            return 2;
        }
        const port::SideArtMoment *first = nullptr;
        for (const port::SideArtMoment &m : sideArtPlan.moments) {
            if (m.Run() == sideArtRuns[run] && !first) {
                first = &m;
            }
        }
        settingsPath.clear();
        // (run-ahead off: the run's scripted controls are read as the frames run, none run again)
        forcedFeatures = "free_play,-run_ahead" + (sideArtPlan.features.empty() ? std::string() : "," + sideArtPlan.features) +
                         (first->features.empty() ? std::string() : "," + first->features);
        mute = true;
        softwareOnly = true;
        hiddenWindow = true;
        held.clear();
        std::stringstream presses(first->press);
        for (std::string p; presses >> p;) {
            const bool system = p[0] == 's';
            unsigned long long from = 0, count = 1;
            unsigned bits = 0;
            int player = 1;
            unsigned long long every = 0, until = 0; // (:EVERY:UNTIL: pressed again every EVERY frames up to UNTIL)
            sscanf(p.c_str() + (system ? 1 : 0), "%llu:%llu:%i:%d:%llu:%llu", &from, &count, &bits, &player, &every, &until);
            for (unsigned long long at = from; at == from || (every && at <= until); at += every ? every : 1) {
                held.push_back({at, count, bits, system ? -1 : (player == 2 ? 1 : 0)});
            }
        }
        for (const port::SideArtMoment &m : sideArtPlan.moments) {
            if (m.Run() == sideArtRuns[run]) {
                sideArtAt.emplace(m.frame, &m);
                stopAfter = std::max(stopAfter, m.frame + 1);
            }
        }
    }

    // (the menu's colours, its cog: one choice for the collection's games, kept beside the launcher's settings)
#ifdef __ANDROID__
    recomp::KeepTheme(settingsPath); // (no desktop to show the themes' folder on)
#else
    recomp::KeepTheme(settingsPath, recomp::sdl::OpenFolder);
#endif
    // The features, as settings.ini (from the launcher) has them
    std::vector<int> features(AllFeatures().size(), 0);
    if (!settingsPath.empty()) {
        // (Dodge training's players' own patterns: the dodge folder beside the settings, runtime/dodge_custom.h)
        spelunk::dodge::custom::SetFolder((std::filesystem::path(settingsPath).parent_path() / "dodge").string());
        recomp::Ini ini(settingsPath);
        ini.load();
        // (a file from before a choice was kept by name, the Shader's: made over once, recomp-common/settings.h)
        if (recomp::MigrateFeatures(ini, AllFeatures())) {
            ini.save();
        }
        // (a file from before each gadget was a feature of its own: the one "gadgets" for every one of them, made
        // over once, and emptied so Reset all options is not undone by it at the next start)
        if (const std::string all = ini.get("features", "gadgets"); !all.empty()) {
            for (const GadgetFeature &g : GadgetFeatures()) {
                if (ini.get("features", g.name).empty()) {
                    ini.set("features", g.name, recomp::SettingOff(all) ? "0" : "1");
                }
            }
            ini.set("features", "gadgets", "");
            ini.save();
        }
        features = recomp::FeatureValues(ini, AllFeatures());
    } else {
        for (size_t i = 0; i < features.size(); i++) {
            features[i] = (AllFeatures()[i].flags & recomp::kFeatureEnhanced) ? 1 : 0;
        }
    }
    // (name=N, or a choice by its name: shader=crt-newpixie)
    for (size_t from = 0; !forcedFeatures.empty() && from <= forcedFeatures.size();) {
        const size_t comma = forcedFeatures.find(',', from);
        std::string name = forcedFeatures.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
        int value = 1;
        if (!name.empty() && name[0] == '-') {
            name.erase(0, 1);
            value = 0;
        }
        std::string text;
        if (const size_t equals = name.find('='); equals != std::string::npos) {
            text = name.substr(equals + 1);
            value = atoi(text.c_str());
            name.resize(equals);
        }
        // ("gadgets", as before each was a feature of its own: every one of them; tools/check_gadgets.sh)
        if (name == "gadgets") {
            for (const GadgetFeature &g : GadgetFeatures()) {
                if (const size_t at = FeatureIndex(g.name); at < features.size()) {
                    features[at] = value;
                }
            }
        }
        if (const size_t at = FeatureIndex(name); at < features.size()) {
            const std::vector<std::string> &ids = AllFeatures()[at].ids;
            if (const auto id = std::find(ids.begin(), ids.end(), text); !text.empty() && id != ids.end()) {
                value = static_cast<int>(id - ids.begin());
            }
            if (FeatureTakes(at, value)) { // (else said, and left as it was)
                features[at] = value;
            }
        }
        if (comma == std::string::npos) {
            break;
        }
        from = comma + 1;
    }
    // The Renderer setting (Display page): the software model's picture in place of the GPU's. Read here once: the
    // window and the picture's whole path are made for one or the other, so a change in the menu waits for the next
    // start (said when it is made). --software chooses Software whatever the setting says
    const size_t rendererAt = FeatureIndex("renderer");
    const int rendererAtStart = rendererAt < features.size() ? features[rendererAt] : 0;
    if (rendererAtStart == 1 && !softwareOnly) {
        softwareOnly = true;
        printf("renderer: software (the Renderer setting)\n");
    } else if (softwareOnly) {
        printf("renderer: software (--software)\n");
    }
    fflush(stdout);

    // The Arcade monitor page's two choices and what follows from them (none on a phone: all off)
    auto arcadeChoices = [&]() {
        auto value = [&](const char *name) {
            const size_t at = FeatureIndex(name);
            return at < features.size() ? features[at] : 0;
        };
        recomp::sdl::ArcadeChoices choices;
        const int output = std::clamp(value("crt_output"), 0, 2);
        choices.mode = recomp::sdl::CrtMode(output);
        choices.screen = recomp::sdl::CrtScreen(value("crt_display"), output);
        choices.switchres = recomp::sdl::SwitchresBuilt() && output != 0;
        choices.monitor = recomp::sdl::CrtMonitorPreset(output);
        choices.boardPace = false; // (synced to the screen in an arcade mode: at the board's rate where Switchres made it)
        return choices;
    };
    // The arcade monitor (recomp-common/arcade_screen.h): the window's full screen in the board's mode, the frames
    // synced to the screen's refreshes there with a frame delay, and the desktop's mode put back at the end
    recomp::sdl::ArcadeScreen arcade(kArcadeBoard);
    port::Bfi bfi;
    const size_t bfiAt = FeatureIndex("black_frame_insertion");
    auto bfiMode = [&]() -> port::BfiMode {
        const int v = bfiAt < features.size() ? features[bfiAt] : 0;
        return v == 2 ? port::BfiMode::Brighter : v == 1 ? port::BfiMode::Sharpest : port::BfiMode::Off;
    };
    // Full screen as the Display page's "Full screen as" says: SDL's full screen, or a window with no edges as large as
    // the screen (recomp-common/borderless.h). Never with the arcade monitor's modes, which always take the screen over
    recomp::sdl::BorderlessWindow borderless;
    auto isFullScreen = [&](SDL_Window *w) { return borderless.IsFullScreen(w); };
#ifdef __ANDROID__
    auto goFullScreen = [&](SDL_Window *, bool) {}; // (a phone: its one screen, full)
    auto borderlessChosen = [&]() { return false; };
#else
    auto borderlessChosen = [&]() {
        const size_t at = FeatureIndex(recomp::sdl::kBorderlessFeature);
        return at < features.size() && features[at] == 1 && arcadeChoices().mode == recomp::sdl::ArcadeMode::Off;
    };
    // Full screen (`full`) or a window again, either way as chosen now; the arcade mode given or taken back with it
    auto goFullScreen = [&](SDL_Window *w, bool full) {
        borderless.Go(w, full, borderlessChosen(), recomp::sdl::BorderlessWindow::DisplayOf(w), [&](SDL_Window *at, bool entering) {
            if (entering || recomp::sdl::SwitchresActive()) {
                arcade.SetFullscreen(at, arcadeChoices(), entering); // (a window again: the desktop's own mode back)
            }
        });
    };
#endif

    // The EEPROM (the game's settings and scores): from the saves folder when there, written back when it changes
    const std::string eepromPath = savesFolder.empty() ? std::string() : savesFolder + "/eeprom.bin";
    // A board with no EEPROM kept yet: the game writes its settings into it as new on its first boot, a piece at a time
    // (Espgaluda II from about frame 1000 to 1800 of it). Nothing is written to the saves folder until the board is
    // past that, at game.cfg's title_frame: closed or crashed in the middle, a file of the header alone would be kept,
    // which the game then trusts on every boot (its coin mode 0xFF: no coin and no Start ever counted). Not kept, the
    // next boot makes it whole again
    bool eepromKept = false;
    const uint64_t eepromWhole = config.count("title_frame") ? strtoull(config["title_frame"].c_str(), nullptr, 0) : 3600;
    if (!eepromPath.empty()) {
        std::vector<uint8_t> data;
        size_t size = 0;
        uint8_t *saved = hw.Saved(size);
        if (ReadWholeFile(eepromPath, data) && data.size() == size) {
            std::memcpy(saved, data.data(), size);
            eepromKept = true;
        }
    }
    // ... and the CV1000's NAND flash, the blocks the game has written (nand.bin)
    const std::string flashPath = savesFolder.empty() || !Hw::kFlashFile ? std::string() : savesFolder + "/" + Hw::kFlashFile;
    std::vector<uint8_t> flashOnDisk, flashSeen; // (as last read or written; as the last look found it)
    if (!flashPath.empty() && ReadWholeFile(flashPath, flashOnDisk) && !flashOnDisk.empty() && !hw.PutFlash(flashOnDisk)) {
        // (not whole, or not this board's: put aside, never written over, and the game begins with its flash as new)
        fprintf(stderr, "%s cannot be used: kept as %s.bad\n", flashPath.c_str(), Hw::kFlashFile);
        ReplaceFileWith(flashPath, flashPath + ".bad");
        flashOnDisk.clear();
    }
    // ... and the score table of a game whose board forgets it (scores.bin: runtime/score_table.h)
    ScoreTable scores;
    const std::string scoresPath = savesFolder.empty() ? std::string() : savesFolder + "/scores.bin";
    uint32_t scoreBase = 0;
    if (!scoresPath.empty() && hw.ScoreRam(scoreBase)) {
        if (!scores.Declare(config.count("score_table") ? config["score_table"] : "", config.count("score_high") ? config["score_high"] : "")) {
            fprintf(stderr, "game.cfg: score_table cannot be read\n");
        }
        std::vector<uint8_t> data;
        if (scores.Any() && ReadWholeFile(scoresPath, data) && !scores.Read(data)) {
            fprintf(stderr, "%s cannot be used: kept as scores.bin.bad\n", scoresPath.c_str());
            ReplaceFileWith(scoresPath, scoresPath + ".bad");
        }
    }
    bool scoresOff = false; // (in an online match)
    bool replayShown = false; // (a replay playing: the board is the replay's, and nothing of it is kept)
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_INTERPRETED_ONLY)
    // ... and today's ranking made the kept one's (the Board page's choice: runtime/todays_ranking.h), not after a
    // save state is loaded until the next reset (todaysHeld)
    TodaysRanking todays;
    if (!todays.Declare(config.count("todays_ranking") ? config["todays_ranking"] : "")) {
        fprintf(stderr, "game.cfg: todays_ranking cannot be read\n");
    }
    const size_t todaysAt = FeatureIndex(std::string("todays_ranking"));
    bool todaysHeld = false;
#endif
    // Before every frame the board runs, shown or not: the score table put back, today's ranking, then the game's own
    auto beforeFrame = [&]() {
        const size_t oneLessAt = FeatureIndex(ToolkitFeature::OneFrameLess);
        bool oneLess = oneLessAt < features.size() && features[oneLessAt] != 0;
#ifdef SPELUNK_PGM
        // (a PGM game's boxes are read for the picture as the board shows it, and those of the sprite list just made are
        // only there a frame on: with Hit boxes shown the picture is the board's, so that the two line up)
        if (const size_t boxesAt = FeatureIndex(std::string("hit_boxes")); boxesAt < features.size() && features[boxesAt]) {
            oneLess = false;
        }
#endif
        hw.SetOneFrameLess(oneLess);
        if (scores.Any() && !scoresOff) {
            scores.BeforeFrame(hw.ScoreRam(scoreBase), scoreBase);
        }
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_INTERPRETED_ONLY)
        if (todays.Any() && todaysAt < features.size() && features[todaysAt] && !scoresOff && !replayShown && !todaysHeld) {
            todays.BeforeFrame(*board);
        }
#endif
        if (ThisGame().beforeFrame) {
            ThisGame().beforeFrame(*board, features);
        }
    };
    auto saveScores = [&]() {
        if (!scores.Any() || scoresOff || replayShown || !scores.Look(hw.ScoreRam(scoreBase), scoreBase)) {
            return;
        }
        const std::vector<uint8_t> data = scores.File();
        const std::string temp = scoresPath + ".new";
        if (FILE *f = OpenFile(temp, "wb")) {
            const bool wrote = fwrite(data.data(), 1, data.size(), f) == data.size();
            if (fclose(f) == 0 && wrote) {
                ReplaceFileWith(temp, scoresPath);
            }
        }
    };
    // The player's bests for the gadget Score by stage (port/stage_bests.h), beside the saves
    port::Gadgets gadgets; // (the gadgets, port/gadgets.h: drawn below)
    const std::string bestsPath = savesFolder.empty() ? std::string() : savesFolder + "/stage-bests.txt";
    if (std::vector<uint8_t> data; !bestsPath.empty() && ReadWholeFile(bestsPath, data) &&
                                   !gadgets.Bests().Read(std::string(data.begin(), data.end()))) {
        fprintf(stderr, "%s cannot be used: kept as stage-bests.txt.bad\n", bestsPath.c_str());
        ReplaceFileWith(bestsPath, bestsPath + ".bad");
    }
    auto saveBests = [&]() {
        if (!gadgets.BestsChanged() || bestsPath.empty()) {
            return;
        }
        const std::string text = gadgets.Bests().Write(), temp = bestsPath + ".new";
        if (FILE *f = OpenFile(temp, "wb")) {
            const bool wrote = fwrite(text.data(), 1, text.size(), f) == text.size();
            if (fclose(f) == 0 && wrote) {
                ReplaceFileWith(temp, bestsPath);
            }
        }
    };
    // The Board page's settings (runtime/board_settings.h): put in over the board's own as the board is made, and the
    // board's own kept in the saves folder. A store the game has never written (a CV1000's EEPROM before the game's first
    // power on) has the game's first power on run unseen first, on a board of its own, so that the game's own settings
    // are there to be changed and the game does not write them over
    BoardSettingsInPlay boardSettings;
    boardSettings.Loaded(hw.Store());
    if (BoardSettingsInPlay::AnyChosen(features) && StoreBlank(hw.Store())) {
        auto first = std::make_unique<Board>();
        std::string why;
        if (LoadSet(romFolder, config, *first, why)) {
            Hw firstHw(first);
            Hw::StartCpu(*first);
            // (written once what it holds has stood for two seconds: an EEPROM's every word, a battery RAM's settings,
            // the rest of it being the game's work)
            auto look = [&]() {
                const SettingsStore store = firstHw.Store();
                std::vector<uint32_t> now;
                if (store.words) {
                    now.assign(store.words, store.words + store.wordCount);
                } else {
                    for (const BoardSetting &setting : BoardSettings()) {
                        now.push_back(SettingValue(store, setting));
                    }
                }
                return now;
            };
            std::vector<uint32_t> before;
            uint64_t still = 0, ran = 0;
            auto written = [&]() {
                return !StoreBlank(firstHw.Store()) && std::any_of(before.begin(), before.end(), [](uint32_t v) { return v != 0; });
            };
            for (; ran < 3600 && (!written() || still < 120); ran++) {
                first->RunFrame();
                std::vector<uint32_t> now = look();
                still = now == before ? still + 1 : 0;
                before.swap(now);
            }
            size_t size = 0, firstSize = 0;
            uint8_t *saved = hw.Saved(size);
            const uint8_t *firstSaved = firstHw.Saved(firstSize);
            if (written() && firstSize == size) {
                std::memcpy(saved, firstSaved, size);
                printf("board settings: the game's own written at its first power on (%llu frames, unseen)\n", static_cast<unsigned long long>(ran));
            }
        }
        boardSettings.Loaded(hw.Store());
    }
    {
        SettingsStore store = hw.Store();
        boardSettings.Apply(store, features);
    }
    bool netGuest = false; // (in another's online match: the EEPROM is the host's, never written here)
    // (in play the flash is written out once two looks, five seconds apart, find it the same: a game erases a block and
    // then programs its pages over some frames, and half of that is no use; at the end it is written as it is)
    auto saveFlash = [&](bool atEnd) {
        if (flashPath.empty() || netGuest || replayShown) {
            return;
        }
        std::vector<uint8_t> now = hw.Flash();
        if (now.empty() || now == flashOnDisk) {
            return;
        }
        if (!atEnd && now != flashSeen) {
            flashSeen = std::move(now);
            return;
        }
        const std::string temp = flashPath + ".new";
        if (FILE *f = OpenFile(temp, "wb")) {
            const bool wrote = fwrite(now.data(), 1, now.size(), f) == now.size();
            if (fclose(f) == 0 && wrote && ReplaceFileWith(temp, flashPath)) {
                flashOnDisk = std::move(now);
            }
        }
    };
    auto saveKept = [&]() {
        if (eepromPath.empty() || !hw.SavedChanged() || netGuest || replayShown) {
            return;
        }
        if (!eepromKept && board->frame < eepromWhole) {
            return; // (the game's first boot not yet past its making of the EEPROM)
        }
        const std::string temp = eepromPath + ".new";
        if (FILE *f = OpenFile(temp, "wb")) {
            size_t size = 0;
            hw.Saved(size);
            // (the board's own settings where the Board page's were put in)
            const std::vector<uint8_t> kept = boardSettings.Kept(hw.Store());
            const bool wrote = kept.size() == size && fwrite(kept.data(), 1, size, f) == size;
            fclose(f);
            if (wrote && ReplaceFileWith(temp, eepromPath)) {
                hw.SavedChanged() = false;
                eepromKept = true;
            }
        }
    };
    Hw::StartCpu(*board);

#ifdef __ANDROID__
    // (a game made for a monitor on its side may be played with the phone upright too, its controls under the picture:
    // port/touch.h; the app's own hint, AndroidManifest.xml, is sideways only)
    SDL_SetHintWithPriority(SDL_HINT_ORIENTATIONS, rotate % 180 ? "Portrait LandscapeLeft LandscapeRight" : "LandscapeLeft LandscapeRight",
                            SDL_HINT_OVERRIDE);
#endif
    // (the sound device asked for small buffers, as cps2recomp asks: little waits there; docs/LAG.md's Sound)
    const int audioFrames = AudioFrames();
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, std::to_string(audioFrames).c_str());
#if defined(__linux__) && !defined(__ANDROID__)
    // (started by Steam, as on a Steam Deck in Game Mode: the Deck's own controller through Steam Input's pad, not SDL's
    // HIDAPI driver for it, which every 200 updates feeds the controller's watchdog with feature reports that wait on
    // the device: a frame of about 8 ms in every 50 or 100, issue #18. Steam Input has the controls, Guide and the
    // paddles as it is set up; the port uses no gyro or rumble. SDL_JOYSTICK_HIDAPI_STEAMDECK set by hand wins)
    if ((getenv("SteamGameId") || getenv("SteamAppId")) && !getenv(SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK)) {
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK, "0");
    }
    if (const char *deck = SDL_GetHint(SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK)) {
        printf("input: SDL_JOYSTICK_HIDAPI_STEAMDECK=%s%s\n", deck, getenv(SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK) ? " (set by hand)" : " (started by Steam)");
    }
#endif
    if (preview) {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1"); // (no Dock icon, and the launcher stays in front)
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    // The menu's language (port/i18n.h): RECOMP_LANGUAGE, which the launcher sets to the one chosen there, else the
    // system's
    port::AddTranslations();
    {
        std::vector<std::string> preferred = recomp::i18n::FromEnvironment();
        int count = 0;
        if (SDL_Locale **locales = SDL_GetPreferredLocales(&count)) {
            for (int i = 0; i < count; i++) {
                preferred.push_back(std::string(locales[i]->language ? locales[i]->language : "") +
                                    (locales[i]->country ? std::string("-") + locales[i]->country : std::string()));
            }
            SDL_free(locales);
        }
        recomp::i18n::SetLanguage(recomp::i18n::Resolve("", preferred));
    }
    const std::string title = config.count("title") ? config["title"] : "spelunkomp";
    // The window; an OpenGL window for a shader (port/shading.h: nothing else draws to it), where it was and as large
    auto makeWindow = [&](bool opengl, int x, int y, int w, int h, bool full) {
        const SDL_PropertiesID properties = SDL_CreateProperties();
        SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title.c_str());
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER, x);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER, y);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, h);
        // (an arcade resolution: made a window, given its mode, then made full screen; with the CRT output on, always full
        // screen on it: a window there would be larger than its few lines)
        // (a borderless window: made a window, then made to cover the screen)
        const recomp::sdl::ArcadeChoices choices = arcadeChoices();
        full = full || choices.mode != recomp::sdl::ArcadeMode::Off;
        const bool covered = full && borderlessChosen();
        const bool fullNow = full && choices.mode == recomp::sdl::ArcadeMode::Off && !covered;
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
                              SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (fullNow ? SDL_WINDOW_FULLSCREEN : 0) |
                                  (opengl ? SDL_WINDOW_OPENGL : 0) | (getenv("SPELUNK_HIDDEN_WINDOW") || hiddenWindow ? SDL_WINDOW_HIDDEN : 0));
        SDL_Window *made = SDL_CreateWindowWithProperties(properties);
        SDL_DestroyProperties(properties);
#ifndef __ANDROID__
        SetWindowIcon(made); // (assets/icon: the task bar's, the dock's, a Linux desktop's)
        if (made) {
            arcade.SetFullscreen(made, choices, full && !covered);
            if (covered) {
                // (made again, for or without a shader: as large as the screen again, where it was before kept)
                if (borderless.On()) {
                    recomp::sdl::BorderlessWindow::Cover(made, recomp::sdl::BorderlessWindow::DisplayOf(made));
                } else {
                    goFullScreen(made, true);
                }
            } else if (full && !fullNow) {
                SDL_SetWindowFullscreen(made, true);
                SDL_SyncWindow(made);
            }
        }
#endif
        return made;
    };
    // The Shader feature's preset (or --shader's), "" for none or when librashader is not there to draw it
    const size_t shaderAt = FeatureIndex(ToolkitFeature::Shader), linesAt = FeatureIndex(ToolkitFeature::ScanlineDirection);
    const bool canShade = strcmp(SDL_GetCurrentVideoDriver(), "dummy") != 0;
    // (Your own's preset, by name: settings.ini's [shader] own, which the launcher and the menu choose; and why a
    // preset could not be drawn, to be said over the picture and in the menu, as well as in the log)
    std::string ownShader;
    if (!settingsPath.empty()) {
        recomp::Ini ini(settingsPath);
        ini.load();
        ownShader = recomp::shaders::Chosen(ini);
    }
    std::string shaderProblem;
    auto presetNow = [&]() -> std::string {
        std::string why;
        std::string file = !canShade ? "" : !shaderFile.empty() ? shaderFile : ShaderPreset(features[shaderAt], settingsPath, ownShader, why);
        if (!why.empty()) {
            fprintf(stderr, "shader: Your own: %s; the picture is drawn without it\n", why.c_str());
            shaderProblem = recomp::i18n::TrFormat("Your own shader: {}", {why});
        }
        if (!file.empty() && !port::Shading::Available(why)) {
            fprintf(stderr, "shader: %s; the picture is drawn without it\n", why.c_str());
            shaderProblem = recomp::i18n::TrFormat("No shader: {}", {why});
            file.clear();
        }
        file = ResolvedPreset(file, settingsPath, why);
        if (!why.empty()) {
            fprintf(stderr, "shader: %s: %s\n", file.c_str(), why.c_str());
            shaderProblem = recomp::i18n::TrFormat("Your own shader: {}", {why});
        }
        return file;
    };
    std::string preset = presetNow();
    int shaderValue = features[shaderAt];
    std::string shaderOwn = ownShader; // (the name the preset was found by)
    // The picture as the window is to show it: the Screen feature's turn. With an arcade monitor's resolution chosen,
    // never stood up: the picture as the board sends it, its lines the monitor's, for a monitor on its side as the
    // cabinet's was (or turned the way chosen, for one on its other side)
    auto turnNow = [&]() {
        const int screen = features[FeatureIndex(ToolkitFeature::Screen)];
        const bool vertical = rotate % 180 != 0;
        if (vertical && screen) {
            // (turned right or left of upright, whichever way round the board has it)
            return recomp::turn::Normal(rotate + (screen == 1 ? 90 : 270));
        }
        return arcadeChoices().mode != recomp::sdl::ArcadeMode::Off ? 0 : rotate;
    };
    // The Menu orientation feature's turn of the menu and the tools' writing on the window, in degrees clockwise
    // (recomp-common/menu_turn.h): Auto, as the game's picture stands, so with the picture shown as the board sends it
    // for a monitor on its side they turn with it; Upright, never turned (as before); or a turn chosen
    const size_t menuTurnAt = FeatureIndex("menu_orientation");
    auto menuTurnNow = [&]() { return recomp::turn::MenuTurn(menuTurnAt < features.size() ? features[menuTurnAt] : 0, turnNow(), rotate); };
    // ... and its shape, in board pixels on its long side (the other side as the shape makes it): the Aspect feature's.
    // As the cabinet: the 4:3 of the board's monitor (3:4 turned), whatever the board's own pixel count (a PGM's 448 x
    // 224 was drawn across a 4:3 monitor, its pixels narrower than tall); Square pixels: the board's pixels as they are
    const size_t aspectAt = FeatureIndex("aspect");
    auto shapeNow = [&](float &sw, float &sh) {
        const bool sideways = turnNow() % 180 != 0;
        const float pw = sideways ? Hw::kHeight : Hw::kWidth, ph = sideways ? Hw::kWidth : Hw::kHeight;
        if (aspectAt < features.size() && features[aspectAt] == 1) {
            sw = pw;
            sh = ph;
        } else if (pw >= ph) {
            sw = pw;
            sh = std::round(pw * (sideways ? 4.0f / 3 : 3.0f / 4));
        } else {
            sh = ph;
            sw = std::round(ph * (sideways ? 3.0f / 4 : 4.0f / 3));
        }
    };
    // (the tools' writing and the menu are drawn on a picture of that shape, three times the board's size: their words
    // keep their own shape, whatever the picture's)
    auto canvasSize = [&](int &w, int &h) {
        float sw = 0, sh = 0;
        shapeNow(sw, sh);
        w = static_cast<int>(sw) * port::Hud::kScale;
        h = static_cast<int>(sh) * port::Hud::kScale;
    };
    // The board's picture stood up as the game was made to be seen, whichever way the screen shows it now, in the shape and
    // size of canvasSize: what is kept as a file (a screenshot, the last picture, a save state's). With the picture as the
    // board sends it, on a monitor on its side, that is not the picture as shown
    auto uprightPicture = [&](const uint32_t *screen, int &w, int &h, std::vector<uint32_t> &out) {
        canvasSize(w, h);
        if ((turnNow() - rotate) % 180 != 0) {
            std::swap(w, h);
        }
        TurnTo(screen, rotate, w, h, out);
    };
    // The window's size for that shape (in the display's points): `height` tall if given and that fits, else the most
    // of the display it may take, kept to the shape
    auto windowSizeFor = [&](int height, int &w, int &h) {
        float sw = 0, sh = 0;
        shapeNow(sw, sh);
        SDL_Rect usable{0, 0, 1280, 800};
        SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable);
        const float most = std::min(usable.w * 0.9f / sw, usable.h * 0.9f / sh);
        const float scale = std::min(height > 0 ? height / sh : 960.0f / std::max(sw, sh), most);
        w = static_cast<int>(std::lround(sw * scale));
        h = static_cast<int>(std::lround(sh * scale));
    };
    int startW = 720, startH = 960;
    windowSizeFor(0, startW, startH);
    // (the panels beside the picture, gadgets or side art, on: the window wide, 16:9, as tall, or the most of the
    // display it may take, for the room beside the picture they are drawn in)
    auto featureOn = [&](const char *name) { return FeatureIndex(name) < features.size() && features[FeatureIndex(name)] != 0; };
    // The shape the window opens with, as its simplest width:height: the picture's shape from Screen and Aspect, or
    // 16:9 when the panels beside it widen the window over it (as above). Kept with the place and size, so a window
    // whose shape has since changed (side art or gadgets turned on or off, or the screen's shape) keeps its place and
    // height and takes the width the new shape asks for, rather than a width made for the old shape.
    auto windowShape = [&]() {
        float sw = 0, sh = 0;
        shapeNow(sw, sh);
        int swWhole = static_cast<int>(std::lround(sw)), shWhole = static_cast<int>(std::lround(sh));
        if ((AnyGadget(features) || featureOn("side_art")) && static_cast<long long>(swWhole) * 9 < static_cast<long long>(shWhole) * 16) {
            swWhole = 16;
            shWhole = 9;
        }
        return port::WindowShapeText(swWhole, shWhole);
    };
    std::string windowShapeNow = windowShape();
    if ((AnyGadget(features) || featureOn("side_art")) && startW * 9 < startH * 16) {
        SDL_Rect usable{0, 0, 1280, 800};
        SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable);
        const float scale = std::min({1.0f, usable.w * 0.9f / (startH * 16 / 9.0f), usable.h * 0.9f / startH});
        startH = static_cast<int>(std::lround(startH * scale));
        startW = startH * 16 / 9;
    }
#ifdef __linux__
    // (gamescope, the Steam Deck's and Steam Machine's Game Mode: it scales any window to the screen with bars of its
    // own, so a window shaped like the picture has no room beside it; full screen there is the screen's own shape)
    if (const char *desktop = getenv("XDG_CURRENT_DESKTOP"); (desktop && strcmp(desktop, "gamescope") == 0) || getenv("GAMESCOPE_WAYLAND_DISPLAY")) {
        fullscreen = fullscreen || (sideArtOut.empty() && !preview); // (not side art's run or a preview, hidden)
    }
#endif
    if (windowSizeW > 0 && windowSizeH > 0) {
        startW = windowSizeW;
        startH = windowSizeH;
    }
#ifdef __ANDROID__
    fullscreen = true; // (a phone: its one screen, all of it, the system's bars hidden)
#endif
    // (on the CRT screen: the one found by its desktop, or another than the main one chosen)
    int startX = SDL_WINDOWPOS_UNDEFINED, startY = SDL_WINDOWPOS_UNDEFINED;
#ifndef __ANDROID__
    if (const int screen = arcadeChoices().screen; screen != 0) { // (Auto, kAutoScreen, is -1)
        startX = startY = static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(recomp::sdl::ChosenDisplay(screen)));
    }
#endif
    // Whether the window's place and size are kept in settings.ini's [window]: not for a phone (one screen, always
    // full), nor when the settings file is not the player's (preview, side art), for checks (--window-size, --frames,
    // a hidden window), which must start the same every time
#ifdef __ANDROID__
    const bool keepWindow = false;
#else
    const bool keepWindow = !settingsPath.empty() && !(windowSizeW > 0 && windowSizeH > 0) && !stopAfter &&
                            !hiddenWindow && !getenv("SPELUNK_HIDDEN_WINDOW");
#endif
#ifndef __ANDROID__
    // (the window where it was last quit, as large as it was; kept only where its title bar can still be grabbed on
    // a screen, of those the largest overlap winning; the CRT screen's place comes first)
    if (keepWindow) {
        std::vector<port::ScreenArea> screens;
        auto addScreen = [&](SDL_DisplayID display) {
            SDL_Rect usable{};
            if (SDL_GetDisplayUsableBounds(display, &usable)) {
                screens.push_back({usable.x, usable.y, usable.w, usable.h});
            }
        };
        const SDL_DisplayID primary = SDL_GetPrimaryDisplay();
        addScreen(primary);
        int displayCount = 0;
        if (SDL_DisplayID *displays = SDL_GetDisplays(&displayCount)) {
            for (int i = 0; i < displayCount; i++) {
                if (displays[i] != primary) {
                    addScreen(displays[i]);
                }
            }
            SDL_free(displays);
        }
        recomp::Ini ini(settingsPath);
        ini.load();
        port::WindowGeometry saved, fit;
        if (port::WindowGeometryFromText(ini.get("window", "x"), ini.get("window", "y"), ini.get("window", "width"),
                                         ini.get("window", "height"), saved) &&
            port::FitWindowGeometry(saved, screens, fit)) {
            // (the shape it was kept with: a saved width made for another shape, or a file from before the shape was
            // kept, is not used; only the place and height are, and the width comes from the shape now)
            const bool sameShape = ini.get("window", "shape") == windowShapeNow;
            int width = 0;
            if (sameShape) {
                startW = fit.width;
                startH = fit.height;
            } else if (port::WindowWidthForShape(windowShapeNow, fit.height, width)) {
                if (fit.placed) {
                    port::WindowGeometry reshaped{fit.x, fit.y, width, fit.height, true}, refit;
                    if (port::FitWindowGeometry(reshaped, screens, refit)) {
                        fit = refit;
                    }
                } else {
                    fit.width = std::min(width, screens[0].width);
                }
                startW = fit.width;
                startH = fit.height;
            }
            if (fit.placed && arcadeChoices().screen == 0) {
                startX = fit.x;
                startY = fit.y;
            }
        }
    }
#endif
    SDL_Window *window = makeWindow(!preset.empty(), startX, startY, startW, startH, fullscreen);
    if (!window) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    // The controls on a touch screen (port/touch.h), drawn over the whole window
    const auto configured = [&](const char *key) { return config.count(key) ? config[key] : std::string(); };
    port::TouchControls touch(configured("buttons"), configured("touch_auto_shot_hides"), configured("touch_auto_shot_top"),
                              configured("touch_auto_shot_both"), configured("touch_auto_shot_bomb"),
                              configured("touch_auto_shot_turn"), configured("touch_auto_shot_fires"), configured("touch_fingers_only"));
    Controls controls; // (set up with the bindings, below; here for the ship the touch controls put: Controls::MoveShip)
    std::vector<uint32_t> touchPicture;
    int touchW = 0, touchH = 0;
    SDL_Texture *touchTexture = nullptr; // (with SDL's renderer: the window layer, the touch controls' or the gadgets')
    // The gadgets (port/gadgets.h): in the window layer's place while the touch controls show nothing.
    // gadgetsStale: their picture to be handed on at the next present; layerIsGadgets: what the layer shows now
    // (its score by stage as the practice point and the save states made in this run had it, put back with them)
    port::StageScores pointScores, homeScores, netScores; // (the last two: the player's own game's, while a replay or a match plays)
    std::map<int, port::StageScores> stateScores;
    bool gadgetsStale = false, layerIsGadgets = false;
    // Side art (port/side_art.h): in the same place, the gadgets drawn over it where both are on. Its pictures are in the
    // game's folder; made, where there are none for game.cfg's moments yet, by this program run again unseen
    port::SideArt sideArt;
    SDL_Process *sideArtMaking = nullptr;
    bool sideArtTried = false, sideArtSay = false; // (looked for; to be said why nothing, or not the player's, is shown)
    int sideArtAsked = -1; // (Cover and Split as they were when that was last looked at)
    std::filesystem::file_time_type sideArtListed{}; // (side-art.txt as last read while they are made)
    const std::string sideArtFolder = (savesFolder.empty() ? std::string(".") : savesFolder) + "/side-art";
    const size_t touchAt = FeatureIndex("touch_controls");
    // The picture: the native renderer, or (--software, or no GPU that will do) the software blitter's through SDL's
    // renderer; or either's through a shader preset (port/shading.h), the native renderer then with no window of its
    // own. SDL is shut down after the renderer has let go of its device: `hw` (and its renderer) was made before this
    // and so would be destroyed after it, once SDL_Quit had unloaded the Vulkan driver it calls (a crash at every
    // quit on Linux; Metal is never unloaded)
    struct QuitSdl {
        Hw &hw;
        ~QuitSdl() {
            hw.gpu.Shutdown();
            SDL_Quit();
        }
    } quitSdl{hw};
    bool useGpu = hw.Init(preset.empty() ? window : nullptr, softwareOnly, checkVideo);
    SDL_Renderer *renderer = nullptr;
    SDL_Texture *texture = nullptr;
    int textureW = 0, textureH = 0, lastBackdropW = 0, lastBackdropH = 0, lastBackdropStrength = 0;
    std::unique_ptr<port::Shading> shading;
    // Side art's Blurred game in SDL's renderer (the GPU's and the shader's draw it themselves, port/backdrop.h): the
    // picture halved by linear filtering into small textures, down to about 20 to 80 across (Side art blur), and the
    // last stretched to cover the window, dimmed; nothing is read back
    bool rendererBackdrop = false;
    int backdropStrength = 0; // (Side art blur's choice: port/backdrop.h)
    unsigned sideArtPolls = 0; // (side-art.txt looked at every 30th time while the pictures are made)
    // (after Show side art folder: the player's own pictures looked at every 30th time, shown as soon as one is put there)
    bool sideArtWatch = false;
    unsigned sideArtWatchPolls = 0;
    std::string sideArtOwnStamp;
    std::vector<SDL_Texture *> backdropTextures;
    bool overlayStale = false; // (the shader's overlay to be given the tools' writing again)
    bool rendererVsync = false; // (SDL's renderer waits for the screen's refresh: setVsync)
    // The window made again, for OpenGL or not, where it is and as large
    auto remakeWindow = [&](bool opengl) {
        int x = 0, y = 0, w = 0, h = 0;
        SDL_GetWindowPosition(window, &x, &y);
        SDL_GetWindowSize(window, &w, &h);
        const bool full = isFullScreen(window);
        bfi.ResetWindow();
        SDL_DestroyWindow(window);
        window = makeWindow(opengl, x, y, w, h, full);
        return window != nullptr;
    };
    // The preset's own settings (the menu's Shader settings page, recomp-common/shader_params.h): kept for each preset in
    // the launcher's shader_settings.ini, the same in every game,
    // by its key, the Shader's choice ("crt-lottes"), Your own's preset by its name or --shader's file; set in
    // the chain each time a preset is loaded. shaderValues: each parameter's value now, in Parameters()' order
    std::vector<float> shaderValues;
    bool shaderRowsStale = false; // (the menu's rows to be made again for another preset, after what the menu is doing now)
    auto shaderKey = [&]() -> std::string {
        if (!shaderFile.empty()) {
            return "file:" + recomp::shaders::Utf8(recomp::shaders::PathOf(shaderFile).filename());
        }
        const int value = features[shaderAt];
        if (value == kYourOwnShader) {
            return "own:" + (ownShader.empty() ? recomp::shaders::Utf8(recomp::shaders::PathOf(preset).filename()) : ownShader);
        }
        return value >= 0 && value < static_cast<int>(kShaderCount) ? kShaderIds[value] : "";
    };
    auto applyShaderSettings = [&]() {
        shaderValues.clear();
        shaderRowsStale = true;
        if (!shading) {
            return;
        }
        const std::vector<recomp::shaders::Parameter> &parameters = shading->Parameters();
        shaderValues = recomp::shaders::LoadValues(settingsPath, shaderKey(), parameters);
        for (size_t i = 0; i < parameters.size(); i++) {
            if (shaderValues[i] != parameters[i].initial) {
                shading->SetParameter(parameters[i].name, shaderValues[i]);
            }
        }
    };
    // The picture's way into the window: through `preset` if there is one and it can be made (else as without one, in
    // a window that is not OpenGL's), or the GPU's own, or SDL's renderer
    auto openPresenter = [&]() {
        if (!preset.empty()) {
            auto made = std::make_unique<port::Shading>();
            std::string why;
            if (made->Open(window, why) && made->Load(preset, why)) {
                made->framesPerSecond = 1e9f / static_cast<float>(Hw::kFrameTime.count());
                shading = std::move(made);
                overlayStale = true;
                applyShaderSettings();
                return true;
            }
            fprintf(stderr, "shader %s: %s; the picture is drawn without it\n", preset.c_str(), why.c_str());
            shaderProblem = recomp::i18n::TrFormat("The shader {} didn't load: {}", {recomp::shaders::Utf8(recomp::shaders::PathOf(preset).filename()), why});
            made.reset();
            preset.clear();
            if (!remakeWindow(false)) {
                return false;
            }
        }
        if (useGpu) {
            return hw.SetWindow(window);
        }
        renderer = SDL_CreateRenderer(window, nullptr);
        if (renderer) {
            SDL_SetRenderVSync(renderer, 0); // (a frame is shown when it is done, not held for the display)
            rendererVsync = false;
        }
        return renderer != nullptr;
    };
    auto closePresenter = [&]() {
        shading.reset();
        shaderValues.clear();
        shaderRowsStale = true;
        touch.Stale(); // (the next presenter is given the controls' picture again)
        gadgetsStale = true;
        if (touchTexture) {
            SDL_DestroyTexture(touchTexture);
            touchTexture = nullptr;
        }
        if (texture) {
            SDL_DestroyTexture(texture);
            texture = nullptr;
        }
        if (renderer) {
            SDL_DestroyRenderer(renderer);
            renderer = nullptr;
        }
        hw.SetWindow(nullptr);
    };
    if (!openPresenter()) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    // Whether each picture shown waits for the screen's refresh: only paced by the screen, in full screen at an arcade
    // monitor's mode (recomp-common/arcade_screen.h); otherwise shown the moment it is done (docs/LAG.md)
    auto setVsync = [&](bool on) {
        if (shading) {
            shading->SetVsync(on);
        } else if (useGpu) {
            hw.gpu.SetVsync(on);
        } else if (renderer && on != rendererVsync) {
            SDL_SetRenderVSync(renderer, on ? 1 : 0);
            rendererVsync = on;
        }
    };
    hw.Attach();
    hw.SelfTest();
    // The Shader feature changed in the menu: another preset in the same window, or the window made again for OpenGL
    // or without it
    bool running = true;
    auto followShader = [&]() {
        // (or Your own's preset chosen by another name, while it is chosen)
        if ((features[shaderAt] == shaderValue && (shaderValue != kYourOwnShader || ownShader == shaderOwn)) || !shaderFile.empty() ||
            !canShade) {
            return;
        }
        shaderValue = features[shaderAt];
        shaderOwn = ownShader;
        const std::string next = presetNow();
        if (next == preset) {
            return;
        }
        if (!next.empty() && shading) {
            std::string why;
            if (shading->Load(next, why)) {
                preset = next;
                applyShaderSettings();
            } else {
                fprintf(stderr, "shader %s: %s; the one before is kept\n", next.c_str(), why.c_str());
                while (!why.empty() && why.back() == '.') {
                    why.pop_back(); // (librashader's ends with one)
                }
                shaderProblem = recomp::i18n::TrFormat("The shader {} didn't load: {}. The one before is kept.",
                                                       {recomp::shaders::Utf8(recomp::shaders::PathOf(next).filename()), why});
            }
            return;
        }
        closePresenter();
        preset = next;
        if (!remakeWindow(!preset.empty()) || !openPresenter()) {
            fprintf(stderr, "SDL: %s\n", SDL_GetError());
            running = false;
        }
    };
    // Whether the window is full screen in an arcade monitor's mode (not a high-refresh BFI mode)
    auto onArcade = [&]() { return !bfi.OwnsFullscreenMode() && arcade.OnArcade(window); };
    // Where in the window the picture goes, in the shape shapeNow gives. The Scaling feature: 0 the largest whole
    // multiple that fits, 1 as large as fits, 2 up a fixed multiple. A multiple is of the shape's long side, which is
    // the board's own pixels (with the PGM's 4:3 the short side is then stretched to the shape, its pixels whole
    // where the multiple is even); a board whose pixels are square is a whole multiple both ways
    auto place = [&]() {
        // (full screen at an arcade monitor's mode: the picture fills it, the monitor giving it its shape; a mode of
        // more lines than the board's, a super resolution of 240 for the PGM's 224, has them one for one in its middle)
        if (onArcade()) {
            int ow = 0, oh = 0;
            SDL_GetWindowSizeInPixels(window, &ow, &oh);
            return recomp::sdl::ArcadeLines(SDL_FRect{0, 0, static_cast<float>(ow), static_cast<float>(oh)}, oh, Hw::kHeight);
        }
        const int scaling = features[FeatureIndex(ToolkitFeature::Scaling)];
        float pw = 0, ph = 0;
        shapeNow(pw, ph);
        int ow = 0, oh = 0; // (the window in real pixels: a whole multiple is of those)
        SDL_GetWindowSizeInPixels(window, &ow, &oh);
        const float fit = std::min(ow / pw, oh / ph);
        const float whole = std::max(1.0f, std::floor(fit));
        const float scale = scaling == 1 ? fit : scaling >= 2 ? std::min(static_cast<float>(scaling - 1), whole) : whole;
        const float w = std::round(pw * scale), h = std::round(ph * scale);
        // (upright with the touch controls, at the top: they go under it. Not at the very top: below what the system
        // says covers the screen there (its safe area: a camera's cut-out, the status bar), and at least a little
        // down, out of a phone's rounded corners; a quarter of the window kept for the controls)
        float top = std::floor((oh - h) / 2);
        if (touch.WantsPictureAtTop(ow, oh)) {
            SDL_Rect safe{};
            const float inset = SDL_GetWindowSafeArea(window, &safe) ? safe.y * SDL_GetWindowPixelDensity(window) : 0.0f;
            top = std::floor(std::min(std::max(inset, oh * 0.06f), std::max(0.0f, oh - h - oh * 0.25f)));
        }
        return SDL_FRect{std::floor((ow - w) / 2), top, w, h};
    };
    // Following the finger (port/touch.h): player 1's ship where the game's hit boxes put it, turned upright as the
    // cabinet stood it (the stick's up its up); the nearest to where it was last, player 2's being there too
#ifdef __ANDROID__
    const size_t touchProfileAt = FeatureIndex("touch_profile");
    const size_t touchButtonsAt = FeatureIndex("touch_buttons");
#endif
    const size_t touchMovementAt = FeatureIndex("touch_movement");
    bool boardBusy = false; // (the last frame brought no new picture: the game slowed down, still at its own frame)
    const size_t touchDirectAt = FeatureIndex("touch_direct");
    {
        // (a board pixel's place, or a step's, turned by `degrees` as Turn turns the picture: its middle kept if `step`)
        auto turned = [](int degrees, float x, float y, bool step, float &tx, float &ty) {
            const float w = step ? 0 : Hw::kWidth, h = step ? 0 : Hw::kHeight;
            switch (((degrees % 360) + 360) % 360) {
            case 90: tx = h - y; ty = x; break;
            case 180: tx = w - x; ty = h - y; break;
            case 270: tx = y; ty = w - x; break;
            default: tx = x; ty = y; break;
            }
        };
        port::TouchControls::Ship ship;
        ship.where = [&board, rotate, turned](float &x, float &y) {
            if (!ThisGame().hitBoxes) {
                return false;
            }
            static std::vector<HitBox> boxes;
            static float lastX = -1e9f, lastY = -1e9f;
            if (ThisGame().shipAt) {
                // (player 1's, exactly: Game::shipAt)
                float bx = 0, by = 0;
                const bool found = ThisGame().shipAt(*board, bx, by);
                if (found) {
                    turned(rotate, bx, by, false, x, y);
                }
                lastX = found ? x : -1e9f;
                lastY = found ? y : -1e9f;
                return found;
            }
            boxes.clear();
            ThisGame().hitBoxes(*board, boxes);
            bool found = false;
            float best = 0;
            for (const HitBox &b : boxes) {
                if (b.kind != HitBox::Ship) {
                    continue;
                }
                float bx = 0, by = 0;
                turned(rotate, (b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, false, bx, by);
                const float d = std::hypot(bx - lastX, by - lastY);
                if (!found || d < best) {
                    x = bx;
                    y = by;
                    best = d;
                }
                found = true;
                if (lastX < -1e8f) {
                    break; // (none before: player 1's, the first)
                }
            }
            lastX = found ? x : -1e9f;
            lastY = found ? y : -1e9f;
            return found;
        };
        // (a step across the window: in the picture's pixels as shown, back to the board's, then turned as the cabinet)
        ship.fromWindow = [&, turned](float dx, float dy, float &x, float &y) {
            const SDL_FRect at = place();
            const int shown = turnNow();
            const bool sideways = shown % 180 != 0;
            const float pw = sideways ? Hw::kHeight : Hw::kWidth, ph = sideways ? Hw::kWidth : Hw::kHeight;
            const float ux = at.w > 0 ? dx * pw / at.w : 0, uy = at.h > 0 ? dy * ph / at.h : 0;
            turned(rotate - shown, ux, uy, true, x, y);
        };
        // (Touch movement 1:1: a place in where's pixels turned back to the board's, brought within the game's edges
        // and player 1's ship put there if `put`; the place given back turned again)
        ship.moveTo = [&controls, rotate, turned](float &x, float &y, bool put) {
            if (!ThisGame().moveShip) {
                return false;
            }
            const float w = Hw::kWidth, h = Hw::kHeight;
            float bx = x, by = y;
            switch (((rotate % 360) + 360) % 360) {
            case 90: bx = y; by = h - x; break;
            case 180: bx = w - x; by = h - y; break;
            case 270: bx = w - y; by = x; break;
            default: break;
            }
            if (!controls.MoveShip(bx, by, put)) {
                return false;
            }
            turned(rotate, bx, by, false, x, y);
            return true;
        };
        // (Auto shot: whether player 1's shots are out, where the game's boxes give them; a game none of whose boxes
        // were ever its shots: always)
        ship.firing = [&board]() {
            static std::vector<HitBox> boxes;
            static bool given = false;
            if (!ThisGame().hitBoxes) {
                return true;
            }
            boxes.clear();
            ThisGame().hitBoxes(*board, boxes);
            const bool out = std::any_of(boxes.begin(), boxes.end(), [](const HitBox &b) { return b.kind == HitBox::Shot; });
            given = given || out;
            return out || !given;
        };
        ship.busy = [&boardBusy]() { return boardBusy; };
        ship.sides = (rotate % 180 != 0 ? Hw::kHeight < Hw::kWidth : Hw::kWidth < Hw::kHeight) ? 0 : 1; // (the picture upright, or not)
        if (ThisGame().touchHolding) {
            ship.holding = [&board]() { return ThisGame().touchHolding(*board); };
        }
        if (ThisGame().touchCharged) {
            ship.charged = [&board]() { return ThisGame().touchCharged(*board); };
        }
#ifdef __ANDROID__
        ship.playing = [&board]() {
            const Game &game = ThisGame();
            if (game.stage) {
                return game.stage(*board) >= 0;
            }
            return !game.playing || game.playing(*board);
        };
#endif
        touch.SetShip(std::move(ship));
    }
    // The touch controls laid out for the window and the picture's place in it, and their picture handed to whichever
    // draws the window, when it changed
    auto setWindowLayer = [&](const uint32_t *pixels, int tw, int th, bool sharp) {
        if (shading) {
            shading->SetWindowLayer(pixels, tw, th, sharp);
        } else if (useGpu) {
            hw.gpu.SetWindowLayer(pixels, tw, th, sharp);
        } else if (renderer) {
            if (touchTexture) {
                SDL_DestroyTexture(touchTexture);
                touchTexture = nullptr;
            }
            if (pixels && (touchTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, tw, th))) {
                SDL_SetTextureBlendMode(touchTexture, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(touchTexture, sharp ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
                SDL_UpdateTexture(touchTexture, nullptr, pixels, tw * 4);
            }
        }
    };
    auto touchDirectOn = [&]() {
        return ThisGame().moveShip && (touchDirect || (touchDirectAt < features.size() && features[touchDirectAt] != 0));
    };
    auto touchLayer = [&]() {
        touch.Allow(touchAt >= features.size() || features[touchAt] != 1);
        bool follow = touchMovementAt >= features.size() || features[touchMovementAt] == 0;
#ifdef __ANDROID__
        const bool automatic = touchProfileAt < features.size() && features[touchProfileAt] != 0;
        touch.AutoShot(automatic);
        touch.FingersOnly(automatic && features[touchProfileAt] == 2);
        touch.ButtonsRight(touchButtonsAt < features.size() && features[touchButtonsAt] == 1);
        follow |= automatic;
#else
        if (touchAutoShot) {
            touch.AutoShot(true);
            follow = true;
        }
#endif
        const bool direct = touchDirectOn();
        touch.Direct(direct);
        follow |= direct;
        touch.Follow(follow);
        int ow = 0, oh = 0;
        SDL_GetWindowSizeInPixels(window, &ow, &oh);
        touch.Layout(ow, oh, place());
        int tw = 0, th = 0;
        const bool touchChanged = touch.TakePicture(touchPicture, tw, th);
        if (touchChanged) {
            touchW = tw;
            touchH = th;
        }
        // (the touch controls showing: theirs; the gadgets' otherwise, or none)
        if (!touchPicture.empty()) {
            if (touchChanged || layerIsGadgets) {
                setWindowLayer(touchPicture.data(), touchW, touchH, false);
                layerIsGadgets = false;
                gadgetsStale = true;
            }
            return;
        }
        if (touchChanged || gadgetsStale) {
            layerIsGadgets = !gadgets.pixels.empty() || !sideArt.pixels.empty();
            if (!sideArt.pixels.empty()) {
                // (the side art, and the gadgets over it where both are on: one layer, port/side_art.h's With)
                setWindowLayer(sideArt.With(gadgets.pixels, gadgets.width, gadgets.height, true), sideArt.width, sideArt.height, true);
            } else {
                setWindowLayer(gadgets.pixels.empty() ? nullptr : gadgets.pixels.data(), gadgets.width, gadgets.height, true);
            }
            gadgetsStale = false;
        }
    };
    // The Screen or Aspect feature changed in the menu: a window (not full screen, not maximised) made the new shape,
    // as tall as it was (or as large as the display allows)
    int shapeTurn = turnNow(), shapeAspect = aspectAt < features.size() ? features[aspectAt] : 0;
    auto followShape = [&]() {
        const int turn = turnNow(), aspect = aspectAt < features.size() ? features[aspectAt] : 0;
        if (turn == shapeTurn && aspect == shapeAspect) {
            return;
        }
        shapeTurn = turn;
        shapeAspect = aspect;
        if (isFullScreen(window) || (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)) {
            return; // (full screen: the picture placed in it anew, as large as Scaling allows)
        }
        int w = 0, h = 0, x = 0, y = 0;
        SDL_GetWindowSize(window, &w, &h);
        SDL_GetWindowPosition(window, &x, &y);
        int nw = w, nh = h;
        windowSizeFor(h, nw, nh);
        if (nw != w || nh != h) {
            SDL_SetWindowSize(window, nw, nh);
            SDL_SetWindowPosition(window, x + (w - nw) / 2, y);
            windowShapeNow = port::WindowShapeText(nw, nh);
        }
    };
    // (--window-shot with a shader: the window as it was shown, read back)
    auto shadedShot = [&]() {
        std::vector<uint32_t> pixels;
        int w = 0, h = 0;
        if (shading->ReadBack(pixels, w, h)) {
            for (uint32_t &p : pixels) {
                p |= 0xFF000000u;
            }
            WritePng(windowShotNow.c_str(), pixels.data(), static_cast<uint32_t>(w), static_cast<uint32_t>(h));
        }
        shading->keepLast = false;
        windowShotNow.clear();
    };
    // A picture made here (the software blitter's frame, the menu) shown; with a shader, not through it (the menu)
    auto show = [&](const std::vector<uint32_t> &pixels, int w, int h) {
        touchLayer();
        const SDL_FRect to = place();
        if (shading) {
            shading->Wait();
            shading->keepLast = !windowShotNow.empty();
            shading->Show(pixels.data(), w, h, to, false, 0, false);
            if (!windowShotNow.empty()) {
                shadedShot();
            }
            return;
        }
        if (useGpu) {
            hw.PresentPicture(pixels.data(), w, h, to);
            return;
        }
        if (!texture || w != textureW || h != textureH) {
            if (texture) {
                SDL_DestroyTexture(texture);
            }
            texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, w, h);
            SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
            textureW = w;
            textureH = h;
        }
        SDL_UpdateTexture(texture, nullptr, pixels.data(), w * 4);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        if (rendererBackdrop) {
            if (backdropTextures.empty() || textureW != lastBackdropW || textureH != lastBackdropH || backdropStrength != lastBackdropStrength) {
                for (SDL_Texture *t : backdropTextures) {
                    SDL_DestroyTexture(t);
                }
                backdropTextures.clear();
                lastBackdropW = textureW;
                lastBackdropH = textureH;
                lastBackdropStrength = backdropStrength;
                // (each halving twice as blurred: port/backdrop.h's BackdropSmallest)
                const int least = port::BackdropSmallest(backdropStrength);
                for (int bw = textureW / 2, bh = textureH / 2; bw >= least && bh >= least * 3 / 4; bw /= 2, bh /= 2) {
                    SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, bw, bh);
                    if (!t) {
                        break;
                    }
                    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
                    backdropTextures.push_back(t);
                }
            }
            if (!backdropTextures.empty()) {
                SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
                SDL_Texture *from = texture;
                for (SDL_Texture *t : backdropTextures) {
                    SDL_SetRenderTarget(renderer, t);
                    SDL_RenderTexture(renderer, from, nullptr, nullptr);
                    from = t;
                }
                SDL_SetRenderTarget(renderer, nullptr);
                SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
                int ow = 0, oh = 0;
                SDL_GetCurrentRenderOutputSize(renderer, &ow, &oh);
                float map[4];
                port::BackdropCover(to.w, to.h, static_cast<float>(ow), static_cast<float>(oh), map);
                const SDL_FRect crop{map[2] * static_cast<float>(from->w), map[3] * static_cast<float>(from->h), map[0] * static_cast<float>(from->w),
                                     map[1] * static_cast<float>(from->h)};
                const Uint8 level = static_cast<Uint8>(port::kBackdropBright * 255.0f + 0.5f);
                SDL_SetTextureColorMod(from, level, level, level);
                SDL_RenderTexture(renderer, from, &crop, nullptr);
                SDL_SetTextureColorMod(from, 255, 255, 255);
            }
        }
        SDL_RenderTexture(renderer, texture, nullptr, &to);
        if (touchTexture) {
            SDL_RenderTexture(renderer, touchTexture, nullptr, nullptr);
        }
        if (!windowShotNow.empty()) {
            if (SDL_Surface *got = SDL_RenderReadPixels(renderer, nullptr)) {
                if (SDL_Surface *rgba = SDL_ConvertSurface(got, SDL_PIXELFORMAT_ABGR8888)) {
                    std::vector<uint32_t> out(static_cast<size_t>(rgba->w) * rgba->h);
                    for (int y = 0; y < rgba->h; y++) {
                        std::memcpy(&out[static_cast<size_t>(y) * rgba->w], static_cast<const uint8_t *>(rgba->pixels) + static_cast<size_t>(y) * rgba->pitch,
                                    static_cast<size_t>(rgba->w) * 4);
                    }
                    WritePng(windowShotNow.c_str(), out.data(), static_cast<uint32_t>(rgba->w), static_cast<uint32_t>(rgba->h));
                    SDL_DestroySurface(rgba);
                }
                SDL_DestroySurface(got);
            }
            windowShotNow.clear();
        }
        if (sideArtOut.empty() && !preview) { // (side art's run is never seen: a hidden window's present waits for a drawable
                                              // the system gives it a few times a second, three quarters of the run on macOS)
            SDL_RenderPresent(renderer);
        }
    };
    auto readScreen = [&](uint32_t *out) { hw.ReadScreen(out); };

    // Sound: the chip's one channel at its own rate (the phrases' rate: SDL resamples for the device)
    SDL_AudioStream *audio = nullptr;
    uint32_t audioRate = 0;
    const bool audioLog = getenv("SPELUNK_AUDIO_LOG") != nullptr;
    // (the Sound page's Sound filter, port/sound_filter.h: on what is played only, as it is handed to SDL)
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_SH2) && !defined(SPELUNK_INTERPRETED_ONLY)
    static_assert(port::Soundtrack::kRate == Ymz770::kMusicRate);
    port::Soundtrack soundtrack;
    const size_t soundtrackAt = FeatureIndex("soundtrack");
    const size_t musicAt = FeatureIndex("music_volume"), effectsAt = FeatureIndex("effects_volume");
    auto musicStage = [&]() { return ThisGame().stage ? ThisGame().stage(*board) + 1 : 0; };
    auto setMusic = [&]() {
        auto &chip = board->sound;
        chip.musicPercent = 100 - 10 * std::clamp(features[musicAt], 0, 10);
        chip.effectsPercent = 100 - 10 * std::clamp(features[effectsAt], 0, 10);
        const bool enabled = features[soundtrackAt] && !settingsPath.empty();
        if (enabled == chip.Replacing()) {
            return;
        }
        if (enabled) {
            soundtrack.Load(recomp::shaders::PathOf(settingsPath).parent_path() / "music");
            chip.SetReplacement([&](int tune) { return soundtrack.Find(tune, musicStage()); });
        } else {
            chip.SetReplacement({});
            soundtrack = {};
        }
    };
#elif defined(SPELUNK_VOICE_VOLUMES)
    // (the games whose music has voices of its own: game.cfg's music_voices; the rest have no such rows)
    const size_t musicAt = FeatureIndex("music_volume"), effectsAt = FeatureIndex("effects_volume");
    auto setMusic = [&]() {
        if (musicAt < features.size() && effectsAt < features.size()) {
            board->SetVolumes(MusicVoices(), 100 - 10 * std::clamp(features[musicAt], 0, 10), 100 - 10 * std::clamp(features[effectsAt], 0, 10));
        }
    };
#endif
    port::SoundFilter soundFilter;
    const size_t soundFilterAt = FeatureIndex("sound_filter");
    auto openStream = [](const SDL_AudioSpec &spec) -> SDL_AudioStream * {
#ifdef __ANDROID__
        // (the device opened at the phone's own rate, SDL making the game's sound into it. At the game's, Android makes it
        // itself, off its fast path, and the blocks asked for (AudioFrames: a whole number of the device's own) are none
        // of its: a crackle, in the games at 55.6 and 55.9 kHz)
        const char *rateText = getenv("RECOMP_AUDIO_RATE");
        const SDL_AudioSpec own{SDL_AUDIO_S16, 2, rateText && atoi(rateText) > 0 ? atoi(rateText) : 48000};
        if (const SDL_AudioDeviceID device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &own)) {
            SDL_AudioStream *stream = SDL_CreateAudioStream(&spec, nullptr);
            if (stream && SDL_BindAudioStream(device, stream)) {
                return stream;
            }
            SDL_DestroyAudioStream(stream);
            SDL_CloseAudioDevice(device);
        }
#endif
        return SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    };
    auto openAudio = [&]() {
        if (mute || (stopAfter && !realTime)) {
            return;
        }
        audioRate = hw.SampleRate();
        const SDL_AudioSpec spec{SDL_AUDIO_S16, 1, static_cast<int>(audioRate)};
        if (audio) {
            SDL_SetAudioStreamFormat(audio, &spec, nullptr);
        } else if ((audio = openStream(spec))) {
            SDL_ResumeAudioStreamDevice(audio);
            if (audioLog) {
                SDL_AudioSpec device{};
                int frames = 0;
                SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(audio), &device, &frames);
                fprintf(stderr, "audio: device %d Hz, %d frames a buffer (%.1f ms), %s; the game's sound %u Hz\n", device.freq, frames,
                        device.freq ? frames * 1000.0 / device.freq : 0.0, SDL_GetCurrentAudioDriver(), audioRate);
                SDL_SetAudioStreamGain(audio, 0.0f); // (measured, not heard)
            }
        }
    };
    // What waits to be played when a frame's sound is handed over (in the device's seconds), and the trim to the
    // stream's rate that keeps it at kAudioWaiting: docs/LAG.md's Sound
    struct AudioLog {
        double least = 1, most = 0, sum = 0;
        int frames = 0, dropped = 0, empty = 0;
    } audioSeen;
    int audioSteady = 0; // (frames in a row whose sound was handed over: an empty queue after many is a gap heard)
    // More waiting, after a gap heard: a machine whose frames are sometimes later than the 10 ms covers (run-ahead's
    // frames run again on a change of the controls, in the heaviest games, SaiDaiOuJou's bosses) gets 5 ms more a gap,
    // up to 30 ms more, and gives it back 5 ms at a time after a minute with no gap: docs/LAG.md's Sound
    double audioMore = 0;
    int audioClean = 0;
    // (when what waited after the last frame's sound was handed over runs out: a frame's sound coming later is a gap
    // heard. Told by the time, not by the stream's count, which never reaches 0: SDL keeps a few samples back for its
    // converter)
    uint64_t audioDryAt = 0;
    // SPELUNK_LATE_EVERY=N (a check's): every Nth frame held up 25 ms before its sound is handed over, as a frame run
    // again for run-ahead on a slow machine is
    const int lateEvery = getenv("SPELUNK_LATE_EVERY") ? atoi(getenv("SPELUNK_LATE_EVERY")) : 0;
    openAudio();

    // ---- The training tools: the practice point and rewind (the board's own way of keeping a moment) ----
    hw.MakeTools();
    auto &point = hw.point;
    auto &timeline = hw.timeline;
    constexpr uint32_t kMomentFrames = 6; // (a moment of the timeline every tenth of a second)
    uint32_t toolsBefore = 0, rewindHeld = 0, rewoundMoments = 0;
    // What the game keeps of the ship put (Game::shipKept), kept and put back with the board: at the practice point and at
    // each of the timeline's moments (by the board's frame); shipFresh, nothing asked of it yet: for a board from elsewhere
    auto shipNow = []() {
        std::vector<uint8_t> data;
        if (ThisGame().shipKept) {
            Archive ar(data, true);
            ThisGame().shipKept(ar);
        }
        return data;
    };
    const std::vector<uint8_t> shipFresh = shipNow();
    auto shipBack = [&](std::vector<uint8_t> data) {
        if (ThisGame().shipKept) {
            data = data.size() == shipFresh.size() ? std::move(data) : shipFresh;
            Archive ar(data, false);
            ThisGame().shipKept(ar);
        }
    };
    std::vector<uint8_t> shipAtPoint;
    std::map<uint64_t, std::vector<uint8_t>> shipAtMoment;
    auto pointSet = [&]() {
        hw.PointSet();
        shipAtPoint = shipNow();
    };
    auto pointBack = [&]() {
        hw.PointBack();
        shipBack(shipAtPoint);
        shipAtMoment.clear(); // (the timeline goes on from the point)
        shipAtMoment[board->frame] = shipAtPoint;
    };
    auto momentKeep = [&]() {
        hw.TimelineKeep();
        shipAtMoment[board->frame] = shipNow();
        while (shipAtMoment.size() > std::max<size_t>(timeline.Moments(), 1)) {
            shipAtMoment.erase(shipAtMoment.begin());
        }
    };
    auto momentBack = [&]() {
        const bool went = hw.TimelineStepBack();
        shipAtMoment.erase(shipAtMoment.upper_bound(board->frame), shipAtMoment.end());
        if (went) {
            shipBack(shipAtMoment.empty() ? shipFresh : shipAtMoment.rbegin()->second);
        }
        return went;
    };
    // The controls of each frame since the practice point was last set or gone back to, and of the attempt before
    // (replayed from the point: the controls are the player's again where it ends)
    struct FrameControls {
        uint32_t held[3];
        ShipAsks asks;
    };
    std::vector<FrameControls> attempt, replay;
    size_t replayAt = 0;
    bool replaying = false;
    // A replay file (the Capture tab's Replays page): the board as it was when recording began, the features that
    // change the game as they were, and the controls the game was given each frame after, so that it plays again
    // exactly. Each frame's controls are kept by the board's frame (from `start`), so rewind and the practice point
    // take the replay back with the game: recording keeps only what led to where the game is, and playing goes on
    // from wherever the game was taken back to
    constexpr uint32_t kReplayParts = 300, kReplayBlock = 60; // (ReplayRun's check: parts of RAM, frames a block)
    struct ReplayRun {
        bool recording = false, playing = false;
        bool lost = false;           // (the board given another state or made anew: the run ends)
        uint64_t start = 0;          // (the board's frame when recording began)
        std::vector<uint8_t> state;  // (the board then)
        std::vector<uint8_t> ship;   // (and what the game kept of the ship put: Game::shipKept)
        std::vector<int> features;   // (the features then)
        std::vector<FrameControls> frames;
        uint64_t endHash = 0;        // (the board's state hash after the last frame: 0, not known)
        std::vector<int> own;        // (played, or taken over: the player's own values of the features the replay set)
        std::vector<uint8_t> home;   // (playing: the player's board, put back when the replay ends; none once taken over)
        std::vector<uint8_t> homeShip;
        std::vector<uint8_t> table;  // (the score table kept when recording began: the one the game is given, as then)
        std::vector<uint8_t> ownTable; // (playing: the player's, kept again when it ends)
        std::string path;
        // (the check as it goes: each frame a part of the board's RAM hashed, kReplayParts frames going over all of it;
        // each kReplayBlock frames' hashes made one, kept in the file and compared as it plays)
        std::vector<uint64_t> parts;  // (by frame from the start, as `frames`)
        std::vector<uint64_t> blocks; // (playing: the recording's)
        bool differs = false;         // (playing: a block not as recorded, said once)
        uint64_t skipTo = 0;          // (playing: run on unseen to this board frame, a jump forward)
        uint64_t handOver = 0;        // (playing: taken over by itself at this board frame: Play against the ghost)
        uint32_t hostBefore = ~0u;    // (playing: the host's controls the frame before: a press is a jump or taking over)
        // (watching: port/replay_marks.h)
        port::ReplayMarks marks;      // (the board at each stage begun)
        std::vector<uint64_t> stages; // (where its ghost says stages begin, the board's frames: none, not known before it is there)
        int stage = -1;               // (the last one played)
        bool toStage = false;         // (run on unseen until a stage begins: none left, back to where it was)
        std::vector<uint8_t> back, backShip; // (... the board there)
        uint32_t barFrames = 240;     // (how long the bar and its keys are still shown)
        uint32_t stepHeld = 0;        // (stopped: how long left or right has been held)
        bool stopped = false;         // (stopped with button 1)
        int ownSpeed = -1;            // (the speed before one was chosen with up or down: put back when it ends)
    } replayRun;
    port::GhostKeeper ghosts;        // (the ghost made of it as it runs, written beside it: port/ghost_keeper.h)
    port::GhostShown ghostShown;     // (the one chosen on the Replays page, over the game: port/ghost_shown.h)
    // (the one chosen: "slot N", or a file's place in the ghosts folder, beside the shaders folder; the one read, and whether to
    // read it again)
    std::string ghostName = ghostAsked, ghostRead;
    bool ghostStale = false;
    const std::filesystem::path ghostsFolder = settingsPath.empty() && savesFolder.empty() ? std::filesystem::path()
        : settingsPath.empty() ? port::ghost_files::PathFrom(savesFolder) / "ghosts" : OwnShaderFoldersOf(settingsPath).shared.parent_path() / "ghosts";
    if (ghostName.empty() && !settingsPath.empty()) {
        recomp::Ini ini(settingsPath);
        ini.load();
        ghostName = ini.get("ghost", "chosen");
    }
    std::vector<std::string> ghostNames; // (the menu's row, after Off)
    const size_t ghostAt = FeatureIndex("ghost"), ghostShowsAt = FeatureIndex("ghost_shows");
    int replayWanted = 0;            // (1: recording begun or ended, 2: played, 3: recorded from power-on, 4: played to where the ghost begins and taken over; at the next frame the game runs)
    std::string replayWantedPath;
    uint32_t unseenFrames = 0;
    std::chrono::steady_clock::time_point jumpSince{}; // (when a replay's jump forward under way began)
    uint8_t late[60] = {};
    uint32_t lateFrames = 0, lateAt = 0;
    FrameControls unseenControls{};
    port::Hud hud;
    const size_t hitBoxesAt = FeatureIndex("hit_boxes");
    // (the Overlay opacity, as the menu has it now: the hud's and the gadgets')
    auto overlayOpacity = [&]() -> const port::OverlayOpacity & {
        const size_t at = FeatureIndex("overlay_opacity");
        return port::OverlayOpacityOf(at < features.size() ? features[at] : 0);
    };
    auto overlaySize = [&] {
        const size_t at = FeatureIndex("overlay_text");
        return port::OverlaySizeOf(at < features.size() ? features[at] : 0);
    };
    // (Overlay font, as the menu has it now: the frame's words in the screen's letters, on the picture's place on it)
    const size_t overlayFontAt = FeatureIndex("overlay_font");
    auto overlayFont = [&]() {
        const SDL_FRect at = place();
        hud.Font(overlayFontAt >= features.size() || features[overlayFontAt] == 0, static_cast<int>(at.w), static_cast<int>(at.h));
    };
    // What is written given to what shows it, after hud.Changed (`changed`: its), or all of it again (`again`)
    auto showWords = [&](bool changed, bool atOnce, bool again = false) {
        if (changed || again) {
            hw.SetOverlay(hud);
            if (shading) {
                shading->SetOverlay(hud.Any() ? hud.pixels.data() : nullptr, hud.width, hud.height);
            }
        }
        if (again) {
            hud.LettersLost();
        }
        if ((useGpu || shading) && hud.LettersChanged(SDL_GetTicks(), atOnce)) {
            if (shading) {
                shading->SetLetters(hud.LettersLayer(), hud.LettersWide(), hud.LettersTall());
            } else {
                hw.gpu.SetLetters(hud.LettersLayer(), hud.LettersWide(), hud.LettersTall());
            }
        }
    };

    std::string note;
    int noteFrames = 0;
    std::string replayCorner; // (a replay's or recording's time this frame, in the top left corner: Replay time's or Recording time's Corner)
    auto say = [&](const std::string &words) {
        note = recomp::i18n::Tr(words); // (in the player's language, where its table has it)
        noteFrames = 90;
    };
    int rendererNoted = rendererAtStart; // (the Renderer setting as last seen: a change in the menu is said once)
    const bool toolTimes = getenv("SPELUNK_TOOL_TIMES") != nullptr;
    const bool ghostLog = getenv("SPELUNK_GHOST_LOG") != nullptr; // (a check's: each frame, which of the ghost's it is)
    auto timed = [&](const char *what, auto &&fn) {
        const auto t0 = std::chrono::steady_clock::now();
        fn();
        if (toolTimes) {
            fprintf(stderr, "tools: frame %llu: %s: %.2f ms (%zu moments, %.1f MB)\n", static_cast<unsigned long long>(frameCount), what,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), timeline.Moments(),
                    timeline.Bytes() / 1048576.0);
        }
    };

    // ---- Run-ahead's frames kept (run-ahead 1 or 2, offline): the frames ahead are run as the game's own would be
    // (the sound chips running, the controls as held when they are run, their sound kept aside), each kept before it
    // is run (hw.NetKeep, in places 0 and 1 by turns), and the board left at the last. At the next frame, if the
    // controls are as the first of them was given and nothing else has a claim on the board, that frame is the game's
    // next and is taken as it is, with its sound; then only one frame more is run for the picture ahead: one frame run
    // for each shown, where run-ahead's frames were all run again each time. Otherwise the board is put back to the
    // game's own frame and run on as ever. The frames, the picture and the sound are the same either way
    // (SPELUNK_NO_AHEAD_KEEP=1: never kept). Online play has its own rollback, and run-ahead is off there
    struct AheadKept {
        struct Frame {
            int place;          // (the board as it was before this frame: hw.NetKeep's place)
            uint32_t held[3];   // (the controls it was given, as held)
            bool late;          // (it had no new picture: the speed readout's)
            uint64_t frame = 0, hash = 0; // (the board's frame and state hash after it: --state-log's)
            port::StageScores::Reading scored; // (the score and stage after it: the gadgets')
            port::GhostKeeper::Seen seen;      // (what the ghosts read of it)
            std::vector<int16_t> sound;
        };
        std::deque<Frame> frames; // (the frames run ahead of the game's own, oldest first; the board after the last)
        bool taken = false;       // (the first was taken as the game's next frame: the frame part runs none)
        Frame took;               // (... that one)
        uint64_t kept = 0, again = 0;
    } aheadKept;
    // (the frames ahead let go, the board being made anew or given another state: nothing put back)
    auto aheadForget = [&]() {
        for (const AheadKept::Frame &f : aheadKept.frames) {
            hw.NetDrop(f.place);
        }
        aheadKept.frames.clear();
        aheadKept.taken = false;
    };
    // ---- Save states ----
    auto statePath = [&](int slot) { return (savesFolder.empty() ? std::string(".") : savesFolder) + "/state" + std::to_string(slot) + ".bin"; };
    const std::string stateHeader = Hw::kStateHeader + gameId;
    auto replayPath = [&](int slot) { return (savesFolder.empty() ? std::string(".") : savesFolder) + "/replay" + std::to_string(slot) + ".bin"; };
    auto ghostPath = [&](const std::string &name) {
        return name.rfind("slot ", 0) == 0 ? port::GhostKeeper::PathOf(replayPath(atoi(name.c_str() + 5)))
                                           : port::ghost_files::Utf8(ghostsFolder / port::ghost_files::PathFrom(name));
    };
    // (Record replay or its end (1), or Play replay (2), with the Replay slot's file: the menu's rows, F8 and Shift+F8)
    auto replayAsk = [&](int wanted) {
        replayWanted = wanted;
        const size_t slotAt = FeatureIndex("replay_slot"); // (the Replays page's own: 0 is the first)
        replayWantedPath = replayPath(1 + (slotAt < features.size() ? features[slotAt] : 0));
    };
    // A replay file: this header, when it was written, its frames and its body's size, then the body (the kept
    // features, the board's state, the frames, the end's hash, the check's blocks: kReplayBlock) compressed; the first part alone says what is in a slot
    const std::string replayHeader = port::kReplayMagic + stateHeader; // (a board state's layout of another build: not this one's)
    const std::string replayHeaderShip = port::kReplayMagicShip + stateHeader; // (one that puts the ship too: ShipAsks)
    struct ReplayInfo {
        bool ours = false; // (this game's and build's)
        bool ship = false; // (with its asks of the ship: replayHeaderShip)
        int64_t when = 0;  // (time_t)
        uint64_t frames = 0, bodySize = 0;
    };
    auto replayInfoOf = [&](Archive &ar) {
        ReplayInfo info;
        uint64_t length = 0;
        ar.Pod(length);
        std::string header(length < 256 ? length : 0, ' ');
        ar.Bytes(header.data(), header.size());
        ar.Pod(info.when);
        ar.Pod(info.frames);
        ar.Pod(info.bodySize);
        info.ship = header == replayHeaderShip;
        info.ours = ar.Ok() && (info.ship || header == replayHeader);
        return info;
    };
    // (the Replay slot's choices: what each slot holds, read again each time the menu opens)
    auto replaySlotLabel = [&](int slot) {
        std::vector<uint8_t> head(1024);
        FILE *f = OpenFile(replayPath(slot), "rb");
        if (!f) {
            return recomp::i18n::TrFormat("{}  (empty)", {std::to_string(slot)});
        }
        head.resize(fread(head.data(), 1, head.size(), f));
        fclose(f);
        Archive ar(head, false);
        ReplayInfo info = replayInfoOf(ar);
        if (!info.ours) {
            // (0.9.0-beta.1's, format 2, still played: its length read past its state, its time the file's own)
            port::ReplayFileHead old;
            if (!port::ReadReplayFileHead(replayPath(slot), old) || old.version != 2 || old.stateHeader != stateHeader) {
                return recomp::i18n::TrFormat("{}  (another version)", {std::to_string(slot)});
            }
            info.frames = old.frames;
            std::error_code error;
            const auto written = std::filesystem::last_write_time(std::filesystem::path(std::u8string(
                                     reinterpret_cast<const char8_t *>(replayPath(slot).data()), replayPath(slot).size())),
                                                                  error);
            info.when = error ? 0
                              : static_cast<int64_t>(std::time(nullptr)) -
                                    std::chrono::duration_cast<std::chrono::seconds>(std::filesystem::file_time_type::clock::now() - written).count();
        }
        const int seconds = static_cast<int>(info.frames * std::chrono::duration<double>(Hw::kFrameTime).count());
        char words[64];
        const std::time_t when = static_cast<std::time_t>(info.when);
        char stamp[24] = "";
        if (const std::tm *local = std::localtime(&when)) {
            std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M", local);
        }
        snprintf(words, sizeof words, "%d  %d:%02d  %s", slot, seconds / 60, seconds % 60, stamp);
        return std::string(words);
    };
    // (the board copied here; compressed and written by the saver's thread, so the game does not stand still for it:
    // port/state_saver.h. One that could not be written is said when it is known: stateResults)
    port::StateSaver stateSaver;
    size_t stateSize = 0; // (the last one's: its room made at once)
    auto saveState = [&](int slot) {
        std::vector<uint8_t> data;
        data.reserve(stateSize + stateSize / 16);
        Archive ar(data, true);
        uint64_t length = stateHeader.size();
        ar.Pod(length);
        std::string header = stateHeader;
        ar.Bytes(header.data(), header.size());
        hw.BeforeSave();
        board->Serialize(ar);
        stateSize = data.size();
        stateScores[slot] = gadgets.Scores();
        // (beside it, what the menu says of the slot: the stage and score, and the picture as the player sees it)
        std::string where;
        const Game &game = ThisGame();
        if (const int stage = game.stage ? game.stage(*board) : -1; stage >= 0) {
            where = static_cast<size_t>(stage) < game.stageNames.size() ? "Stage " + game.stageNames[static_cast<size_t>(stage)]
                                                                        : "Stage " + std::to_string(stage + 1);
        }
        if (const long long score = game.score ? game.score(*board) : -1; score >= 0) {
            std::string digits = std::to_string(score);
            for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) {
                digits.insert(static_cast<size_t>(at), ",");
            }
            where += (where.empty() ? "Score " : ", score ") + digits;
        }
        std::vector<uint32_t> screen(static_cast<size_t>(Hw::kWidth) * Hw::kHeight), turned;
        readScreen(screen.data());
        int w = 0, h = 0;
        uprightPicture(screen.data(), w, h, turned);
        port::StateSaver::Job job;
        job.slot = slot;
        job.path = statePath(slot);
        job.state = std::make_shared<const std::vector<uint8_t>>(std::move(data));
        job.where = std::move(where);
        job.screen = std::move(turned);
        job.width = w;
        job.height = h;
        stateSaver.Save(std::move(job));
    };
    auto loadState = [&](int slot) {
        aheadForget(); // (frames run ahead are not the state's)
        std::vector<uint8_t> data;
        if (const port::StateSaver::Bytes waiting = stateSaver.Waiting(statePath(slot))) {
            data = *waiting; // (saved a moment ago, its file not written yet)
        } else if (!ReadWholeFile(statePath(slot), data) || !UnpackState(data)) {
            return false;
        }
        Archive ar(data, false);
        uint64_t length = 0;
        ar.Pod(length);
        std::string header(length < 256 ? length : 0, ' ');
        ar.Bytes(header.data(), header.size());
        if (!ar.Ok() || header != stateHeader) {
            return false;
        }
        // (kept as it is first, so a state that does not read leaves the game as it was)
        saveScores();
        std::vector<uint8_t> before;
        Archive keep(before, true);
        hw.BeforeSave();
        board->Serialize(keep);
        board->Serialize(ar);
        if (!ar.Ok()) {
            Archive back(before, false);
            board->Serialize(back);
            return false;
        }
        if (scores.Any()) {
            scores.PutOver(hw.ScoreRam(scoreBase), scoreBase);
        }
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_INTERPRETED_ONLY)
        todaysHeld = true; // (the state's ranking, as it was saved)
#endif
        shipBack(shipFresh);
        hw.AfterLoad();
        hw.ToolsLost();
        if (const auto kept = stateScores.find(slot); kept != stateScores.end()) {
            gadgets.PutScores(kept->second, true);
        } else {
            gadgets.ScoresLost();
        }
        replayRun.lost = true;
        return true;
    };

    // ---- Attract mode (the Alternative modes' Attract mode page, as cps2recomp's): the board started again and left to
    // run its own show, over and over, as a cabinet nobody is playing: no coin in (free play off), the game given no
    // controls, and the game's own features that change play (its Game, Mods and Training mode pages': free play, a start at
    // another stage, the cheats) off for it. Start or a coin ends it (the coin goes in), and those features are the
    // player's again. Nothing else is touched: the show is the board's, frame for frame. Not in an online match.
    bool attract = false;
    std::vector<int> attractOwn; // (the player's own values of the features attract mode turns off, given back at its end)
    auto attractOff = [&](size_t i) {
        return i < ThisGame().features.size() && (AllFeatures()[i].category == "Game" || AllFeatures()[i].category == kModsPage || AllFeatures()[i].category == kTrainingPage);
    };
    auto beginAttract = [&]() {
        attractOwn = features;
        for (size_t i = 0; i < features.size(); i++) {
            features[i] = attractOff(i) ? 0 : features[i];
        }
        attract = true;
    };
    auto endAttract = [&]() {
        if (!attract) {
            return;
        }
        for (size_t i = 0; i < features.size() && i < attractOwn.size(); i++) {
            features[i] = attractOff(i) ? attractOwn[i] : features[i];
        }
        attract = false;
    };

    // ---- The in-game menu (recomp-common/menu.h) ----
    recomp::Menu menu;
    bool paused = false;
    int speed = recomp::layout::kFull; // (recomp::layout::kSpeeds' place: 1/8 to 8x)
    bool muted = mute;
    // (the Online page's Host a match, as cps2recomp's: the row that hosts, and while hosting the one that stops; the
    // menu made again with the other when that changes)
    recomp::MenuConfig menuConfig;
    // Hotkeys (recomp-common/hotkey.h; settings.ini's [menu] hotkeys): a key or button the player gave an option in the menu
    // (H or Y on its row), which steps it while playing; each menu feature's id for them (the Shader's Your own row too)
    // (off for now, as in cps2recomp: the code stays, and what a player gave an option before is not acted on)
    constexpr bool kHotkeys = false;
    recomp::Hotkeys hotkeys;
    std::vector<std::string> hotkeyIds;
    bool menuConfigured = false; // (menu has had menuConfig: a hotkey can step an option before the menu was ever opened)
    if (!settingsPath.empty()) {
        recomp::Ini ini(settingsPath);
        ini.load();
        hotkeys.Load(ini.get("menu", "hotkeys"));
    }
    const recomp::MenuCommand hostRow{"Online", "Host a match",
                                      "Others can join you online while you play on as you like (the menu, the training tools, "
                                      "save states): the match's code is at the bottom of the picture to give them, and with your "
                                      "name from the launcher's Online page it's in the lobby too. When someone joins, the game "
                                      "starts over for the match, with your board settings and Game page. This row again stops hosting."};
    const recomp::MenuCommand stopRow{"Online", "Stop hosting",
                                      "Others can no longer join: the match's code stops working. Your game goes on as it is."};
    // (and the Training mode page's Begin at the stage, the second command, where the game has it)
    const recomp::MenuCommand beginRow{kTrainingPage, "Begin at the stage",
                                       "A new game now, at the stage chosen below (Start at stage; Off: the first), from wherever the "
                                       "game is: the board starts again and is run on unseen, through a coin and Start, to that stage's "
                                       "beginning."};
    // (Attract mode's Start: after the game's own commands. Frame advance is never a menu row: P and O)
    const recomp::MenuCommand attractRow{kAttractPage, "Start", "Starts attract mode: the game's own show, over and over. Start (or a coin) ends it."};
    // (the Replays page's: ReplayRun)
    const recomp::MenuCommand replayRecordRow{kReplaysPage, "Record replay",
                                              "Records your play from now into the Replay slot below, until this row again (or "
                                              "a state loaded, a reset, quitting). Rewind takes it back with the game. F8 too."};
    const recomp::MenuCommand replayPlayRow{kReplaysPage, "Play replay",
                                            "Plays the replay in the Replay slot below, with the Game page and cheats it was "
                                            "recorded with. Its keys are shown as it begins. Start: yours from there (F8: recorded on)."};
    const recomp::MenuCommand replayPowerOnRow{kReplaysPage, "Record from power-on",
                                               "Starts the game again and records it from its first frame into the Replay slot "
                                               "below: a small file, for a whole run. Record replay ends it."};
    const recomp::MenuCommand replayKeepRow{kReplaysPage, "Keep replay",
                                            "Copies the Replay slot's replay into the replays folder, named for the game and "
                                            "when it was recorded, so the slot can be used again."};
    const recomp::MenuCommand replayFolderRow{kReplaysPage, "Show replays folder",
                                              "Opens the folder kept replays are in. Copy one to replayN.bin in the saves folder to "
                                              "play it from slot N."};
    const recomp::MenuCommand ghostFolderRow{kReplaysPage, "Show ghosts folder",
                                             "Opens the folder ghosts to play with go in. Each game lists its own; folders in it are fine."};
    // (the Ghost's: its replay gone through unseen to where the stage chosen begins, and taken over there)
    const recomp::MenuCommand ghostStartRow{kReplaysPage, "Play against the ghost",
                                            "Puts you where the ghost's run begins the stage chosen below (Ghost: start at), its ship and "
                                            "power yours, the ghost beside you. The game you are in is left."};
    // (the Scene export page's: port/scene.h)
    const recomp::MenuCommand sceneRow{kScenePage, "Save scene",
                                       "Saves the picture as it is now, and each of the board's layers by itself (its tile layers and its "
                                       "sprites, each at its priority; on the CV1000, which draws every frame into one picture, the "
                                       "frame's draws in the order the game made them) with nothing where the layer has nothing, in a "
                                       "folder of its own in exports/scenes beside your saves, with a scene.json of the layers' order, "
                                       "back to front. The launcher's Open diorama shows it in 3D. Also Shift+F12."};
    const recomp::MenuCommand clipRow{kScenePage, "Record clip",
                                      "Saves the same for each frame from now, for as long as Clip length says, each layer's frames in a "
                                      "folder of their own (this row again, or Ctrl+F12, stops sooner). The game goes on as it does."};
    const recomp::MenuCommand folderRow{kScenePage, "Show scenes folder",
                                        "Opens exports/scenes beside your saves, where Save scene and Record clip write, in your file "
                                        "manager."};
    // (the Side art page's: its folder, where the player's own left.png, right.png and split.png go; port/side_art.h)
    const recomp::MenuCommand sideArtFolderRow{kSideArtPage, "Show side art folder",
                                               "Opens side-art beside your saves in your file manager. Put your own left.png, "
                                               "right.png or split.png there to show it in place of the cover or the game's "
                                               "pictures: it shows as soon as it is there. "
                                              "It can be a PNG, JPG, GIF or BMP of any size; a tall one fits left and right best."};
    // (the Capture tab's, after the scene's, where the game has side art and the system can run this program again: port/side_art.h)
    const recomp::MenuCommand exportRow{kScenePage, "Export pictures",
                                        "Writes the game's pictures (its title, illustrations and the like, as Side art has them) as PNG "
                                        "files, exactly as the board shows them, to exports/pictures beside your saves. Made from your "
                                        "ROM set the first time, unseen, in a minute or so."};
    const recomp::MenuCommand picturesFolderRow{kScenePage, "Show pictures folder",
                                                "Opens exports/pictures beside your saves, where Export pictures writes, in your file "
                                                "manager."};
    // (on a page of its own: a page's commands come first, under the cursor. port/stage_bests.h)
    static constexpr const char *kBestsPage = "Best scores";
    const recomp::MenuCommand bestsRow{kBestsPage, "Clear my best scores",
                                       "Forgets this game's bests, which Score by stage shows: each stage's and the best total. Choose it "
                                       "twice."};
    // (the Arcade monitor page's: recomp-common's crt_picture.h, where Switchres made the mode; not on a phone)
    const recomp::MenuCommand crtRow{"Arcade monitor", "CRT picture",
                                     "The picture's size and place on the CRT, set on the CRT itself: a test grid in place of the "
                                     "game, the d-pad or the arrows moving it, the shoulders or Q and E making it narrower or wider "
                                     "(the mode's own timings, never scaled). Kept for every game on this computer. Only with the "
                                     "CRT output on, on Windows or Linux (X11)."};
    // (Set up buttons: recomp-common's button_panel.h, drawn over the menu, which stays open; the panel's buttons in one row,
    // as many as the game has, by the game's own names for them)
    const recomp::MenuCommand buttonSetupRow{"Controls", "Set up buttons",
                                             "A picture of the control panel: press the button on your own stick or pad you want for "
                                             "each one as it lights up, so the buttons are set by where they are, whatever they are "
                                             "called or labelled. Then try them; Start keeps them. Kept as the launcher's Controllers "
                                             "page keeps them."};
#ifdef __ANDROID__
    const bool hasPictures = false; // (no running this program again on a phone)
#else
    const bool hasPictures = !sideArtPlan.moments.empty();
#endif
    bool hostWanted = false, attractWanted = false;
    int firstGameCommand = 0, attractCommand = -1, replayCommand = -1, replayFolderCommand = -1, ghostCommand = -1, ghostFolderCommand = -1, sceneCommand = -1, picturesCommand = -1, crtCommand = -1;
    bool crtPictureAsked = false; // (the Arcade monitor page's CRT picture, opened at the loop's next turn)
    int buttonSetupCommand = -1, bestsCommand = -1;
    uint64_t clearBestsAsked = 0; // (when Clear my best scores was chosen: chosen again soon after, it does)
    bool buttonSetupAsked = false; // (the Controls page's Set up buttons, opened at the loop's next turn)
    auto setHostRow = [&](bool hosting) {
        menuConfig.commands = {hosting ? stopRow : hostRow};
        if (ThisGame().beginNow) {
            menuConfig.commands.push_back(beginRow);
        }
        // (then the game's own: an alternative mode begun from its page)
        firstGameCommand = static_cast<int>(menuConfig.commands.size());
        menuConfig.commands.insert(menuConfig.commands.end(), ThisGame().commands.begin(), ThisGame().commands.end());
        attractCommand = static_cast<int>(menuConfig.commands.size());
        menuConfig.commands.push_back(attractRow);
        replayCommand = static_cast<int>(menuConfig.commands.size());
        menuConfig.commands.push_back(replayRecordRow);
        menuConfig.commands.push_back(replayPlayRow);
        menuConfig.commands.push_back(replayPowerOnRow);
        menuConfig.commands.push_back(replayKeepRow);
        if (ghostAt < features.size()) {
            ghostCommand = static_cast<int>(menuConfig.commands.size());
            menuConfig.commands.push_back(ghostStartRow);
        }
#ifndef __ANDROID__
        replayFolderCommand = static_cast<int>(menuConfig.commands.size());
        menuConfig.commands.push_back(replayFolderRow); // (a phone has no file manager to show it in)
        if (ghostAt < features.size()) {
            ghostFolderCommand = static_cast<int>(menuConfig.commands.size());
            menuConfig.commands.push_back(ghostFolderRow);
        }
#endif
        sceneCommand = static_cast<int>(menuConfig.commands.size());
        menuConfig.commands.push_back(sceneRow);
        menuConfig.commands.push_back(clipRow);
#ifndef __ANDROID__
        menuConfig.commands.push_back(folderRow); // (a phone has no file manager to show it in)
#endif
        if (hasPictures) {
            picturesCommand = static_cast<int>(menuConfig.commands.size());
            menuConfig.commands.push_back(exportRow);
            menuConfig.commands.push_back(picturesFolderRow);
        }
#ifndef __ANDROID__
        crtCommand = static_cast<int>(menuConfig.commands.size());
        menuConfig.commands.push_back(crtRow);
        menuConfig.commands.push_back(sideArtFolderRow); // (a phone has no file manager to show it in, nor side art)
#endif
        buttonSetupCommand = static_cast<int>(menuConfig.commands.size());
        menuConfig.commands.push_back(buttonSetupRow);
        bestsCommand = -1;
        if (ThisGame().score && ThisGame().stage) {
            bestsCommand = static_cast<int>(menuConfig.commands.size());
            menuConfig.commands.push_back(bestsRow);
        }
        menu.Configure(menuConfig);
    };
    // The Display page's Your own preset, under the Shader (recomp-common/own_shaders.h): the presets in the shaders
    // folder every game shares and this game's own, found again each time the menu opens (ownMenuRow), so one put
    // there while the game runs is in the list; chosen by name ([shader] own), which chooses Your own too. The menu's
    // features are the game's with this one after the Shader: menuFeature turns the menu's place into the game's
    // The menu keeps what a player changes while playing (the user's playtest, 2026-11-29), most often changed first
    // (menuRank); what is set once is the launcher's (--list-features marks those, port/main.cpp's kInLauncher; the
    // board's own settings are the card on a game's page, the autofire the Controllers page's, the match's readouts
    // the Online page's). rowFeature turns a menu row into the game's feature (kOwnRow: the Shader's Your own)
    constexpr size_t kOwnRow = SIZE_MAX;
    const std::vector<size_t> rowFeature = [&] {
        std::vector<size_t> kept;
        for (size_t i = 0; i < AllFeatures().size(); i++) {
            // (Rotate screen: a vertical game's alone)
            if (InGameMenu(AllFeatures()[i]) && (rotate % 180 != 0 || AllFeatures()[i].name != std::string("screen"))) {
                kept.push_back(i);
            }
        }
        std::stable_sort(kept.begin(), kept.end(),
                         [](size_t a, size_t b) { return MenuRank(AllFeatures()[a].name) < MenuRank(AllFeatures()[b].name); });
        const auto at = std::find(kept.begin(), kept.end(), shaderAt);
        if (at != kept.end()) {
            kept.insert(at + 1, kOwnRow);
        }
        return kept;
    }();
    const size_t ownAt = static_cast<size_t>(std::find(rowFeature.begin(), rowFeature.end(), kOwnRow) - rowFeature.begin());
    recomp::shaders::Choices ownChoices;
    auto menuFeature = [&rowFeature](size_t at) { return at < rowFeature.size() && rowFeature[at] != kOwnRow ? rowFeature[at] : AllFeatures().size(); };
    auto ownMenuRow = [&]() {
        const OwnShaderFolders folders = OwnShaderFoldersOf(settingsPath);
        ownChoices = recomp::shaders::MakeChoices(recomp::shaders::Find(folders.game, folders.shared), ownShader);
        menuConfig.features[ownAt].choices = ownChoices.labels;
        menuConfig.features[ownAt].description = recomp::shaders::MenuDescription(folders.shared, folders.game);
    };
    // The Shader settings page's rows, after the game's features (at shaderRowAt and on): the preset drawing now's
    // parameters, made again when it changes (before the menu is configured: never while it is calling the host)
    const size_t shaderRowAt = rowFeature.size();
    std::vector<recomp::shaders::Row> shaderRows;
    auto shaderSettingsRows = [&]() {
        menuConfig.features.resize(std::min(menuConfig.features.size(), shaderRowAt));
        shaderRows = recomp::shaders::RowsOf(shading ? shading->Parameters() : std::vector<recomp::shaders::Parameter>());
        shaderRows.resize(std::min(shaderRows.size(), shaderValues.size()));
        if (menuConfig.features.size() == shaderRowAt) {
            for (const recomp::shaders::Row &row : shaderRows) {
                menuConfig.features.push_back({recomp::shaders::kParametersPage, row.title, row.description, row.steps.labels});
            }
        }
        shaderRowsStale = false;
    };
    // (the Replay slot's row: what each slot holds now)
    auto replaySlotRow = [&]() {
        for (size_t at = 0; at < menuConfig.features.size(); at++) {
            if (menuFeature(at) == FeatureIndex("replay_slot")) {
                for (size_t c = 0; c < menuConfig.features[at].choices.size(); c++) {
                    menuConfig.features[at].choices[c] = replaySlotLabel(static_cast<int>(c) + 1);
                }
            }
            if (menuFeature(at) == FeatureIndex("ghost_from")) { // (the chosen one's stages)
                for (size_t c = 0; c < menuConfig.features[at].choices.size(); c++) {
                    const int stage = ghostShown.StageOf(static_cast<int>(c));
                    const auto &names = ThisGame().stageNames;
                    menuConfig.features[at].choices[c] = stage < 0 ? std::to_string(c + 1) + "  -"
                        : std::to_string(c + 1) + "  " + (static_cast<size_t>(stage) < names.size() ? recomp::i18n::Tr(names[static_cast<size_t>(stage)])
                                                                                   : recomp::i18n::TrFormat("Stage {}", {std::to_string(stage + 1)}));
                }
            }
            if (menuFeature(at) == ghostAt) { // (the folder's, then the replay slots that have one)
                ghostNames = port::ghost_files::Find(ghostsFolder, gameId);
                std::vector<std::string> labels = {"Off"};
                for (const std::string &file : ghostNames) {
                    labels.push_back(port::ghost_files::Label(file));
                }
                for (int slot = 1; slot <= 99; slot++) {
                    if (FILE *f = OpenFile(ghostPath("slot " + std::to_string(slot)), "rb")) {
                        fclose(f);
                        ghostNames.push_back("slot " + std::to_string(slot));
                        labels.push_back(recomp::i18n::TrFormat("Slot {}", {replaySlotLabel(slot)}));
                    }
                }
                if (!ghostName.empty() && std::find(ghostNames.begin(), ghostNames.end(), ghostName) == ghostNames.end()) {
                    ghostNames.push_back(ghostName);
                    labels.push_back(recomp::i18n::TrFormat("{} (not found)", {ghostName}));
                }
                menuConfig.features[at].choices = labels;
            }
        }
    };
    // (online: whether a feature is fixed for the match, as both sides have it: the Game page's, the host's, and the ones
    // turned off for it. Set where `net` is: changed in the menu mid-match, the two games would come apart)
    std::function<bool(size_t)> fixedForMatch = [](size_t) { return false; };
    {
        recomp::MenuConfig &mc = menuConfig;
        for (const size_t i : rowFeature) {
            if (i == kOwnRow) {
                mc.features.push_back(recomp::MenuFeature{AllFeatures()[shaderAt].category, recomp::shaders::kTitle, "", {}});
            } else {
                const recomp::FeatureInfo &f = AllFeatures()[i];
                mc.features.push_back({f.category, f.title, f.description, f.choices});
            }
        }
        ownMenuRow();
        // (in attract mode, the features it turns off are shown and set as the player's, for after it)
        auto setFeature = [&](size_t i, int v) {
            if (fixedForMatch(i)) {
                say("NOT IN AN ONLINE MATCH");
                return;
            }
            (attract && attractOff(i) ? attractOwn[i] : features[i]) = v;
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_SH2) && !defined(SPELUNK_INTERPRETED_ONLY)
            if (i == soundtrackAt || i == musicAt || i == effectsAt) {
                setMusic();
            }
#elif defined(SPELUNK_VOICE_VOLUMES)
            if (i == musicAt || i == effectsAt) {
                setMusic();
            }
#endif
            if (!settingsPath.empty()) {
                recomp::Ini ini(settingsPath);
                ini.load();
                recomp::SetFeature(ini, AllFeatures(), i, v);
                ini.save();
            }
        };
        mc.value = [&](size_t at) {
            if (at == ownAt) {
                return ownChoices.IndexOf(ownShader);
            }
            if (at >= shaderRowAt) {
                const size_t k = at - shaderRowAt;
                return k < shaderRows.size() && k < shaderValues.size() ? shaderRows[k].steps.IndexOf(shaderValues[k]) : 0;
            }
            const size_t i = menuFeature(at);
            if (i == ghostAt && i < features.size()) {
                const auto found = std::find(ghostNames.begin(), ghostNames.end(), ghostName);
                return features[i] && found != ghostNames.end() ? static_cast<int>(found - ghostNames.begin()) + 1 : 0;
            }
            return attract && attractOff(i) ? attractOwn[i] : features[i];
        };
        mc.setValue = [&, setFeature](size_t at, int v) {
            if (at >= shaderRowAt) {
                // (a Shader settings row: the chain's value at once, and kept for this preset)
                const size_t k = at - shaderRowAt;
                if (!shading || shaderRowsStale || k >= shaderRows.size() || k >= shaderValues.size() || k >= shading->Parameters().size()) {
                    return;
                }
                const recomp::shaders::Parameter &parameter = shading->Parameters()[k];
                shaderValues[k] = shaderRows[k].steps.ValueAt(v);
                shading->SetParameter(parameter.name, shaderValues[k]);
                recomp::shaders::KeepValue(settingsPath, shaderKey(), parameter, shaderValues[k]);
                return;
            }
            if (at == ownAt) {
                ownShader = ownChoices.NameAt(v);
                if (!settingsPath.empty()) {
                    recomp::Ini ini(settingsPath);
                    ini.load();
                    recomp::shaders::Choose(ini, ownShader);
                    ini.save();
                }
                if (features[shaderAt] != kYourOwnShader) {
                    setFeature(shaderAt, kYourOwnShader);
                }
            } else if (menuFeature(at) == ghostAt && ghostAt < features.size()) {
                if (v > 0 && v <= static_cast<int>(ghostNames.size())) {
                    ghostName = ghostNames[static_cast<size_t>(v) - 1];
                    if (!settingsPath.empty()) {
                        recomp::Ini ini(settingsPath);
                        ini.load();
                        ini.set("ghost", "chosen", ghostName);
                        ini.save();
                    }
                }
                setFeature(ghostAt, v > 0 ? 1 : 0);
            } else {
                setFeature(menuFeature(at), v);
            }
            // (the Shader, or Your own's preset: drawn with at once, and a preset that won't load said here, in the menu)
            if (at == ownAt || menuFeature(at) == shaderAt) {
                followShader();
                if (!shaderProblem.empty()) {
                    menu.Note(shaderProblem);
                }
            }
        };
        // (of a feature of many choices, those the launcher lets the menu offer: the Shader's; and of one set on the
        // launcher (kFeatureLauncherOnly: an arcade monitor's), none but the one chosen and off, which the menu always
        // offers: the row can only be put back to off)
        {
            recomp::Ini ini(settingsPath);
            if (!settingsPath.empty()) {
                ini.load();
            }
            std::vector<std::vector<bool>> offered;
            for (const recomp::FeatureInfo &f : AllFeatures()) {
                offered.push_back(settingsPath.empty() ? std::vector<bool>() : recomp::MenuChoices(ini, f));
                if (f.flags & kFeatureLauncherOnly) {
                    offered.back().assign(std::max<size_t>(f.choices.size(), 2), false);
                }
            }
            mc.offered = [offered, ownAt, menuFeature](size_t at, int choice) {
                const size_t feature = menuFeature(at);
                return at == ownAt || feature >= offered.size() || choice < 0 || choice >= static_cast<int>(offered[feature].size()) ||
                       offered[feature][static_cast<size_t>(choice)];
            };
        }
        // (Alternative modes: a game's own modes' pages first (Dodge training), then Training mode, the hit boxes' page
        // under that)
        const bool dodges = FeatureIndex("dodge_fires") < AllFeatures().size();
        mc.pages.push_back({kModesPage, "",
                            dodges ? "Training mode's tools for practising a stage, a boss or a pattern, Dodge training: the game's own "
                                     "enemy fire, a pattern at a time, and attract mode."
                                   : "Training mode's tools for practising a stage, a boss or a pattern: a practice point, rewind, a "
                                     "start at any stage or its boss, a ship nothing can hit, hit boxes; and attract mode.",
                            true});
        if (dodges) {
            mc.pages.push_back({dodge::kPage, kModesPage,
                                "Your ship alone against the game's own enemy fire, a pattern at a time: begin it here, and choose what is fired.", false});
        }
        // (the Training mode page has the Speed row too, at its top: slow motion for study; frame advance is P and O)
        mc.pages.push_back({kTrainingPage, kModesPage,
                            "The training tools: a practice point, rewind, slow motion and frame advance, a start at any stage or its boss, "
                            "a ship nothing can hit, hit boxes.",
                            true, {recomp::MenuRow::Speed}});
        mc.pages.push_back({hitboxes::kPage, kTrainingPage, "Hit boxes drawn over the picture: each kind on or off, and its colour.", false});
        mc.pages.push_back({kAttractPage, kModesPage,
                            "The game's own show on a loop, with no coin in: the logos, the title, the demonstrations of play and the rankings.", false});
        // (no Board page: the board's settings are the launcher's, a card on the game's page)
        // (the Gadgets page under Display: the panels beside the picture, each on or off, port/gadgets.h; for any play,
        // not only training)
        // (the Shader settings page under Display: the preset drawing now's own settings, recomp-common/shader_params.h;
        // with no shader it has no rows, and is not there)
        mc.pages.push_back({recomp::shaders::kParametersPage, recomp::layout::kDisplay, recomp::shaders::kParametersPageSharedDescription, false});
        if (ThisGame().score && ThisGame().stage) {
            mc.pages.push_back({kBestsPage, kGadgetsPage, "Your bests in this game, which Score by stage shows: clear them here.", false});
        }
        mc.pages.push_back({kGadgetsPage, recomp::layout::kDisplay,
                            "Panels beside the picture, in the space a wide window leaves at its sides, each on or off: the game's "
                            "hidden counters, the score each stage made, the game's speed, this machine's frame rate, the controls held."});
#ifndef __ANDROID__
        // (the Side art page under Display, its own: what fills the space beside the picture, port/side_art.h)
        // (the pictures are made only by the launcher's Tools > Make side art, never by the game as it plays: said here
        // while they are not made yet)
        mc.pages.push_back({kSideArtPage, "Display",
                            std::string("What fills the space beside the picture in a wide window: the game's own pictures (its title, a "
                                        "stage's picture while it is played), or a blur of the game.") +
                                (sideArtPlan.moments.empty() || port::SideArtMade(sideArtFolder, sideArtPlan)
                                     ? ""
                                     : " This game's pictures are not made yet: make them on the launcher, Tools > Make side "
                                       "art (every game's at once). Blurred game needs none."),
                            false});
        mc.pages.push_back({"Arcade monitor", "Display", "A CRT at the game's own resolution: set on the launcher."});
#endif
        // (the Input latency page under Game: Run-ahead, Early frame, and One frame less)
        mc.pages.push_back({kInputLatencyPage, "Game", "Less input lag than the board, each its own way. The game plays the same with any of them.", false});
        // (the Replays page, the Capture tab's with Scene export)
        mc.pages.push_back({kReplaysPage, "Game", "Your play recorded and played again exactly, a replay in each of its slots (not the save states').", false});
        // (the Scene export page under Game: port/scene.h)
        mc.pages.push_back({kScenePage, "Game",
                            "The picture taken apart: each of the board's layers by itself, as pictures with nothing where a layer "
                            "has nothing, for one frame or a few seconds, to open in the scene diorama.",
                            false});
        // (autofire is changed while playing, as cps2recomp's Rapid fire: the Controls page, the launcher's Controllers page too)
        mc.pages.push_back({"Controls", "", "The controls: which button does what (Set up buttons), autofire for each of the game's buttons, and Rapid shot's frames."});
        // (the standard speeds: these boards run faster than real time too, as fast forward does)
        recomp::layout::Speeds(mc, true);
        mc.speedDescription = recomp::layout::kSpeedDescription;
        mc.muted = [&]() { return muted; };
        mc.setMuted = [&](bool m) {
            muted = m;
            if (audio && m) {
                SDL_ClearAudioStream(audio); // (silent at once, not after what is queued)
            }
        };
        mc.confirmName = recomp::sdl::kConfirmName;
        mc.closeName = recomp::sdl::kCloseName;
        mc.slots = 99; // (save states: a tester asked for more than 9)
        mc.slotInfo = [&](int slot) { return recomp::slots::Read(statePath(slot)); }; // (the stage, when, a picture)
        // The standard layout (recomp-common/menu_layout.h): Online, Display, Game first; Alternative modes; the states;
        // the board's own rows; Reset all options, Reset game, Quit game, Resume. Speed and Mute on the Game page
        recomp::layout::Rows rows;
        rows.actions = {recomp::MenuRow(recomp::MenuRow::Action, 1, recomp::layout::kInsertCoin, "A coin into slot 1."),
                        recomp::MenuRow(recomp::MenuRow::Action, 2, recomp::layout::kTestMenu,
                                        Controls::TestAtPowerOn(*board)
                                            ? "The board starts again in its screen, controls and sound checks. Its DIP switches "
                                              "(difficulty, lives) are on the launcher: the game's page, Board."
                                            : "The board's test switch: the game's test menu: its settings, tests and bookkeeping.")};
        rows.resetDescription = "Starts the board again from power on.";
        // (as tabs: layout::Tabbed, which lays out the pages as Standard does as well)
        recomp::layout::Tabbed(mc, rows);
        // (Spelunkomp's own tab, after Modes: Mods, there only in a game that has some. Tabbed knows no such tab and
        // makes the page a row of the Game tab: taken out)
        for (recomp::MenuTab &tab : mc.tabs) {
            std::erase_if(tab.rows, [](const recomp::MenuRow &row) { return row.kind == recomp::MenuRow::Page && row.title == kModsPage; });
        }
        const auto modes = std::find_if(mc.tabs.begin(), mc.tabs.end(), [](const recomp::MenuTab &tab) { return tab.name == recomp::layout::kTabModes; });
        mc.tabs.insert(modes == mc.tabs.end() ? modes : modes + 1, recomp::MenuTab{kModsPage, {kModsPage}, {}});
        for (recomp::MenuTab &tab : mc.tabs) {
            if (tab.name == recomp::layout::kTabCapture) {
                tab.pages.insert(tab.pages.begin(), kReplaysPage); // (recomp-common's Capture tab has no Replays page of its own)
            }
        }
        // (an option's default, which X puts back and against which a row shows as changed: as the Enhanced preset has
        // it, as Reset all options puts it; the Shader's Your own row has none but its first)
        {
            recomp::Ini preset("");
            recomp::SetPreset(preset, AllFeatures(), "enhanced");
            std::vector<int> defaults = recomp::FeatureValues(preset, AllFeatures());
            mc.defaultValue = [&, defaults = std::move(defaults), ownAt, menuFeature](size_t at) {
                if (at >= shaderRowAt) {
                    // (a Shader settings row: the preset's own value)
                    return at - shaderRowAt < shaderRows.size() ? shaderRows[at - shaderRowAt].steps.initial : 0;
                }
                return at == ownAt || menuFeature(at) >= defaults.size() ? 0 : defaults[menuFeature(at)];
            };
        }
        mc.tabsName = recomp::sdl::kTabsName;
        mc.backName = recomp::sdl::kBackName;
        for (size_t at = 0; at < mc.features.size(); at++) {
            hotkeyIds.push_back(at == ownAt ? "shader_own" : AllFeatures()[menuFeature(at)].name);
        }
        if (kHotkeys) {
            mc.hotkey = [&hotkeys, &hotkeyIds](size_t at) { return at < hotkeyIds.size() ? hotkeys.Of(hotkeyIds[at]).Name() : std::string(); };
            mc.hotkeyName = recomp::sdl::kHotkeyName;
        }
        setHostRow(false);
        if (speedAtStart >= 0) {
            menu.SetSpeed(speedAtStart);
            speed = menu.Speed() < 0 ? recomp::layout::kFull : menu.Speed();
        }
    }

    const int rapidButtons = config.count("rapid_buttons") && config["rapid_buttons"] == "2" ? 2 : 1;
    const port::BoundTable &table = port::MakeBoundTable(2, config.count("buttons") ? config["buttons"] : "", rapidButtons);
    // (not const: the menu's Set up buttons changes them while the game runs)
    recomp::Bindings bindings = recomp::LoadBindings(settingsPath, table.table);
    controls.table = &table;
    controls.bindings = &bindings;
    controls.features = &features;
    // The gamepads: every one connected, each in a seat (a let-go one's seat stays empty for the next), and each
    // player's from them: those the launcher's Controllers page gave a player, then the rest in their seats' order
    // (recomp-common bindings.h: [controllers]); given out again when one comes or goes, not every frame
    const recomp::PadChoices padChoices = settingsPath.empty() ? recomp::PadChoices{} : recomp::LoadPadChoices(settingsPath);
    SDL_Gamepad *seats[8] = {};
    auto seated = [&]() {
        int count = 0;
        for (int i = 0; i < 8; i++) {
            count = seats[i] ? i + 1 : count;
        }
        recomp::AssignPads(padChoices, seats, count, 2, controls.pads);
    };
    // A gamepad into the first empty seat, once: one given its mapping after it came can be told of twice
    auto seatPad = [&](SDL_JoystickID id) {
        SDL_Gamepad **empty = nullptr;
        for (auto &p : seats) {
            if (p && SDL_GetGamepadID(p) == id) {
                return;
            }
            empty = !empty && !p ? &p : empty;
        }
        if (empty && (*empty = SDL_OpenGamepad(id))) {
            // (which pads the game has, in game.log: Steam Input's, or SDL's own driver's)
            const char *name = SDL_GetGamepadName(*empty);
            printf("gamepad: %s\n", name ? name : "(no name)");
        }
        seated();
    };
    // The controllers as the launcher has them: a layout set there (Controllers, Set up buttons), and a generic one for
    // what SDL knows only as a joystick (recomp-common's gamepads.h)
    if (!settingsPath.empty()) {
        recomp::AddGamepadMappings(recomp::GamepadMappingFolders(settingsPath));
        recomp::MapUnknownJoysticks();
    }
    // A key a control has been given (the launcher's Controllers page): it does only that, not a hotkey's work
    auto keyBound = [&](SDL_Scancode key) {
        for (int p = 0; p < 2; p++) {
            for (int a = 0; a < table.table.count; a++) {
                if (bindings.key[p][a] == key) {
                    return true;
                }
            }
        }
        return false;
    };
    // Why a key or button can't be a hotkey: it plays the game, or is one of this program's own ("": it can)
    auto hotkeyTaken = [&](recomp::Hotkey hk) -> std::string {
        static const SDL_Scancode own[] = {SDL_SCANCODE_P, SDL_SCANCODE_O, SDL_SCANCODE_T, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F5,
                                           SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F11, SDL_SCANCODE_F12,
                                           SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS};
        if (hk.key != SDL_SCANCODE_UNKNOWN && (keyBound(hk.key) || std::find(std::begin(own), std::end(own), hk.key) != std::end(own))) {
            return "That key plays the game.";
        }
        if (hk.button != SDL_GAMEPAD_BUTTON_INVALID) {
            for (int p = 0; p < 2; p++) {
                for (int a = 0; a < table.table.count; a++) {
                    if (bindings.pad[p][a].button == hk.button) {
                        return "That button plays the game.";
                    }
                }
            }
        }
        return "";
    };
    const bool tabFree = !keyBound(SDL_SCANCODE_TAB); // (Tab opens the menu too, unless fast forward or another has it)
    controls.nineService = !keyBound(SDL_SCANCODE_9);
    controls.touch = &touch;
    auto attach = [&]() {
        controls.board = board.get();
        board->onInputRead = [](void *context) { static_cast<Controls *>(context)->Read(); };
        board->onInputReadContext = &controls;
    };
    attach();

    // ---- The input lag readout (the feature input_lag), in three parts. The game's: how many frames after a press
    // the picture first shows it, found in play by running the next frames twice from one moment (the stick as held,
    // and pushed the other way), unseen as run-ahead's frames are, every few seconds: the first frame whose picture is
    // not the same; the value most tries give. Run-ahead's frames off that. The port's: from a key or button going down
    // (the event's own time) to the frame that has it handed to the screen. What the screen adds is not known here.
    // A look is spread over the frames shown (issue #17: all of it in one frame made that frame late on a slower
    // machine, a stutter every few seconds): the moment is set aside twice (hw.LookKeep), and then each frame shown
    // runs one frame of one of the two runs, by turns, before the game's own (hw.LookIn, LookFrame, LookOut), so no
    // frame has more than one frame's work more. The runs' pictures are the same as when they were run in one go, so
    // the readout's numbers are too. Once the last tries all agree it looks less often; again soon when play resumes
    // (a new game, a continue).
    constexpr int kLagFrames = 10, kLagTries = 5;
    constexpr uint64_t kLagEvery = 240, kLagSteadyEvery = 3600, kLagAway = 120;
    struct Lag {
        int found[kLagTries] = {}, tries = 0, game = 0; // (game: 0 until found)
        uint64_t nextAt = 0;
        bool wasOn = false, wasOneFrameLess = false;
        uint64_t pressedAt = 0; // (ns; 0: no press waiting to be shown)
        double portMs = 0;
        int presses = 0;
        // (the look under way: its frames run so far, both runs together, by turns; 0: none)
        int look = 0;
        uint64_t lookAt = 0, plain[kLagFrames] = {};
        uint32_t held[3] = {};
        uint64_t away = 0; // (frames out of play since play was last seen)
    } lag;
    const size_t inputLagAt = FeatureIndex(ToolkitFeature::InputLag);
    auto lagOn = [&]() { return inputLagAt < features.size() && features[inputLagAt] != 0; };
    auto lagSteady = [&]() {
        if (lag.tries < kLagTries) {
            return false;
        }
        for (int i = 1; i < kLagTries; i++) {
            if (lag.found[i] != lag.found[0]) {
                return false;
            }
        }
        return true;
    };
    auto lagFound = [&](int found) {
        lag.found[lag.tries++ % kLagTries] = found;
        // (the value most tries gave; of two as common, the smaller)
        int best = 0, bestCount = 0;
        for (int i = 0; i < std::min(lag.tries, kLagTries); i++) {
            int count = 0;
            for (int j = 0; j < std::min(lag.tries, kLagTries); j++) {
                count += lag.found[j] == lag.found[i];
            }
            if (count > bestCount || (count == bestCount && lag.found[i] < best)) {
                best = lag.found[i];
                bestCount = count;
            }
        }
        lag.game = best;
        if (getenv("SPELUNK_REPORT_LAG")) {
            fprintf(stderr, "input lag: frame %llu: the game shows a press %d frames on (try %d; most often %d)\n",
                    static_cast<unsigned long long>(lag.lookAt), found, lag.tries, lag.game);
        }
    };
    // (a look begun: the moment set aside, and the controls held then, which both runs start from)
    auto lagBegin = [&]() {
        lag.held[0] = board->inputs[0];
        lag.held[1] = board->inputs[1];
        lag.held[2] = board->system;
        lag.lookAt = frameCount;
        hw.LookKeep();
        lag.look = 1; // (the next frame shown runs its first frame)
    };
    std::vector<uint32_t> lagScreen(static_cast<size_t>(Hw::kWidth) * Hw::kHeight);
    // (a look's frame's picture, read a frame after it was run (the GPU not waited for): to the run with the stick
    // as held, or compared with it)
    auto lagPicture = [&](int step) {
        const int way = step % 2, n = step / 2;
        if (!hw.LookScreen(step % 2, lagScreen.data())) {
            lag.look = 0;
            return;
        }
        uint64_t h = 0xCBF29CE484222325ull;
        for (uint32_t p : lagScreen) {
            h = (h ^ p) * 0x100000001B3ull;
        }
        if (!way) {
            lag.plain[n] = h;
        } else if (h != lag.plain[n]) {
            lag.look = 0;
            lagFound(n + 1);
        } else if (n + 1 == kLagFrames) {
            lag.look = 0; // (the stick changed nothing in the picture: no try)
        }
    };
    // (one frame of the look: the run with the stick as held, or the one with it pushed, by turns; after the
    // picture of the one before is looked at)
    auto lagStep = [&]() {
        const int step = lag.look - 1;
        if (step > 0 && !hw.LookReady((step - 1) % 2)) {
            return; // (the GPU not yet done with the frame before: the next frame shown, then, not this one held up)
        }
        if (step > 0) {
            lagPicture(step - 1);
            if (!lag.look) {
                return;
            }
        }
        const int way = step % 2;
        const uint32_t still[3] = {lag.held[0], lag.held[1], 0}, pushed[3] = {lag.held[0] ^ kInRight, lag.held[1], 0};
        const uint32_t *these = way ? pushed : still;
        const uint32_t heldBefore[3] = {board->inputs[0], board->inputs[1], board->system};
        const uint32_t *forcedBefore = controls.forced;
        controls.forced = these;
        // (the look's frame unheard: boards that hold their sound in a trade make none; the others' is taken off)
        const size_t lookSound = hw.Sound().size();
        std::vector<uint8_t> ship = shipNow(); // (what the game keeps of the ship put, as run-ahead's frames leave it)
        hw.LookIn(way);
        board->inputs[0] = these[0];
        board->inputs[1] = these[1];
        board->system = these[2];
        controls.readThisFrame = false;
        beforeFrame();
        hw.LookFrame(step % 2);
        hw.LookOut(way);
        shipBack(std::move(ship));
        if (hw.Sound().size() > lookSound) {
            hw.Sound().resize(lookSound);
        }
        controls.forced = forcedBefore;
        controls.readThisFrame = false;
        board->inputs[0] = heldBefore[0];
        board->inputs[1] = heldBefore[1];
        board->system = heldBefore[2];
        lag.look++;
    };
    auto lagLine = [&](int ahead, bool autoAhead) {
        char text[96];
        const double frameMs = std::chrono::duration<double, std::milli>(Hw::kFrameTime).count();
        if (!lag.game) {
            snprintf(text, sizeof text, "INPUT LAG  GAME ? (IN PLAY)  PORT %.0f MS", lag.portMs);
            return std::string(text);
        }
        // (the frame the press is first read in is the port's time; the game's frames after it, less run-ahead's)
        const int after = std::max(0, lag.game - 1 - ahead);
        const double port = lag.presses ? lag.portMs : frameMs;
        if (autoAhead) {
            // (Auto: the level in use now)
            snprintf(text, sizeof text, "INPUT LAG  GAME %dF  RUN-AHEAD AUTO -%d  PORT %.0f MS  = %.0f MS", lag.game, ahead, port, after * frameMs + port);
        } else if (ahead) {
            snprintf(text, sizeof text, "INPUT LAG  GAME %dF  RUN-AHEAD -%d  PORT %.0f MS  = %.0f MS", lag.game, ahead, port, after * frameMs + port);
        } else {
            snprintf(text, sizeof text, "INPUT LAG  GAME %dF  PORT %.0f MS  = %.0f MS", lag.game, port, after * frameMs + port);
        }
        return std::string(text);
    };


    std::vector<uint32_t> picture(Hw::kWidth * Hw::kHeight), turned, frozen, shown, standing;
    int turnedW = 0, turnedH = 0, frozenW = 0, frozenH = 0;
    // The menu's buttons as they are held now (recomp-common/menu_sdl.h: the arrows, the d-pad and the left stick,
    // Enter, Space and A to choose, Backspace and B to go back; the A key confirms too, as it did). Held arrows go on
    // through the rows and the choices (recomp-common's MenuRepeat). Asked only while the menu is open: closed, the
    // frame has nothing of the menu's but Start and Select's check (as before)
    recomp::MenuRepeat menuRepeat;
    auto menuHeld = [&]() {
        SDL_PumpEvents();
        const bool *keys = SDL_GetKeyboardState(nullptr);
        // (and the touch controls' stick and first two buttons: port/touch.h)
        touch.Feed();
        touch.Read(true);
        return recomp::sdl::MenuHeld(keys, controls.pads, 2) | (keys[SDL_SCANCODE_A] ? recomp::kMenuConfirm : 0u) | touch.Menu();
    };
    // (Start and Select of one gamepad held together: they open the menu, and close it)
    recomp::sdl::MenuChord chord;
    // (compact on the CRT itself, by itself: recomp-common/arcade_sdl.h)
    auto compactMenu = [&]() { return onArcade(); };
    // The menu's own picture: the picture under it (frozen) turned back by the menu's turn, so the menu lays itself out
    // for the screen as the player has it (a monitor turned on its side: taller than wide); drawn there, then turned
    // onto the picture as shown (shown, frozenW x frozenH). Not turned: drawn on frozen as it is
    std::vector<uint32_t> menuOwn, menuUnder;
    int menuTurn = 0, menuW = 0, menuH = 0;
    auto standMenu = [&]() {
        menuTurn = menuTurnNow();
        recomp::turn::TurnedSize(menuTurn, frozenW, frozenH, menuW, menuH);
        if (menuTurn) {
            menuUnder.resize(frozen.size());
            recomp::turn::TurnPixels(frozen.data(), frozenW, frozenH, 360 - menuTurn, menuUnder.data());
        }
    };
    // (the picture under the menu, as the window shows it now: frozenTurn, the turn it was made with)
    int frozenTurn = 0;
    auto freezeMenu = [&]() {
        canvasSize(frozenW, frozenH); // (the picture's shape as shown, three times the board's size: room for the text)
        if (onArcade()) {
            // (on an arcade monitor, on the board's own pixels and lines, which a super resolution stretches across as it
            // does the game's: the compact menu's letters as the monitor shows the game's, not shrunk to a third)
            frozenW = Hw::kWidth;
            frozenH = Hw::kHeight;
        }
        frozenTurn = turnNow();
        TurnTo(picture.data(), frozenTurn, frozenW, frozenH, frozen);
    };
    auto drawMenu = [&]() {
        if (turnNow() != frozenTurn) {
            freezeMenu(); // (Rotate screen changed in the menu)
            standMenu();
        }
        if (menuTurnNow() != menuTurn) {
            standMenu(); // (the Menu orientation changed in the menu: turned at once)
        }
        if (!menuTurn) {
            shown = frozen;
            menu.Draw(shown.data(), frozenW, frozenH);
            return;
        }
        menuOwn = menuUnder;
        menu.Draw(menuOwn.data(), menuW, menuH);
        shown.resize(frozen.size());
        recomp::turn::TurnPixels(menuOwn.data(), menuW, menuH, menuTurn, shown.data());
    };
    auto openMenu = [&]() {
        readScreen(picture.data());
        menu.SetCompact(compactMenu());
        freezeMenu();
        standMenu();
        ownMenuRow(); // (the presets there now)
        shaderSettingsRows(); // (the preset drawing now's settings)
        replaySlotRow();
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_SH2) && !defined(SPELUNK_INTERPRETED_ONLY)
        for (size_t at = 0; at < rowFeature.size(); ++at) {
            if (rowFeature[at] == soundtrackAt) {
                const int tune = board->sound.SequencePlaying(0), stage = musicStage();
                std::string now = tune < 0 ? "No tune playing. " : "Now: tune-" + std::to_string(tune) + ".mp3";
                if (tune >= 0) {
                    now += stage > 0 ? " (stage " + std::to_string(stage) + "). " : ". ";
                }
                menuConfig.features[at].description = now + AllFeatures()[soundtrackAt].description;
            }
        }
#endif
        menu.Configure(menuConfig);
        menuConfigured = true;
        menu.Open();
        menuRepeat.Step(menuHeld()); // (what opened it is not also a press in it)
    };
    // Where the menu's picture (menuW x menuH, turned by menuTurn onto the picture as shown, frozenW x frozenH) is in
    // the window: place(), in the window's pixels, as show() puts it there on every path (SDL's renderer, the GPU's, a
    // shader's); the mouse and the fingers mapped back through the turn
    auto menuPlace = [&]() {
        const SDL_FRect to = place();
        return recomp::sdl::MenuPlace{to.x, to.y, to.w, to.h, menuW, menuH, menuTurn};
    };
    // F12: the board's picture stood up (uprightPicture: turned and shaped, three times the board's size; no shader, no tools'
    // writing) into the saves folder's screenshots/, named by the game and the time
    auto screenshot = [&]() {
        namespace fs = std::filesystem;
        const std::string folder = (savesFolder.empty() ? std::string(".") : savesFolder) + "/screenshots/";
        std::error_code error;
        fs::create_directories(fs::path(folder), error);
        char stamp[32] = "";
        const std::time_t now = std::time(nullptr);
        if (const std::tm *local = std::localtime(&now)) {
            std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H.%M.%S", local);
        }
        std::string name = gameId + " " + stamp;
        for (int n = 2; fs::exists(fs::path(folder + name + ".png"), error); n++) {
            name = gameId + " " + stamp + " " + std::to_string(n);
        }
        std::vector<uint32_t> board(static_cast<size_t>(Hw::kWidth) * Hw::kHeight), out;
        readScreen(board.data());
        int w = 0, h = 0;
        uprightPicture(board.data(), w, h, out);
        const std::string path = folder + name + ".png";
        if (WritePng(path.c_str(), out.data(), static_cast<uint32_t>(w), static_cast<uint32_t>(h))) {
            fprintf(stderr, "screenshot: %s\n", path.c_str());
            say(recomp::i18n::TrFormat("SCREENSHOT SAVED  {}", {"screenshots/" + name + ".png"}));
        } else {
            fprintf(stderr, "screenshot: could not write %s\n", path.c_str());
            say("SCREENSHOT NOT SAVED");
        }
    };
    // The game's last picture, left in its folder beside settings.ini when it is quit from the menu: the launcher's tile for
    // it (picture.png, recomp-common/launcher). Not from a test's run, nor a start that went straight back out
    auto keepPicture = [&]() {
        if (settingsPath.empty() || checkVideo || frameCount < 600) {
            return;
        }
        std::vector<uint32_t> board(static_cast<size_t>(Hw::kWidth) * Hw::kHeight), out;
        readScreen(board.data());
        int w = 0, h = 0;
        uprightPicture(board.data(), w, h, out);
        const std::filesystem::path path = std::filesystem::path(settingsPath).parent_path() / "picture.png";
        if (!WritePng(path.string().c_str(), out.data(), static_cast<uint32_t>(w), static_cast<uint32_t>(h))) {
            fprintf(stderr, "picture: could not write %s\n", path.string().c_str());
        }
    };
    // The scene export (port/scene.h): the picture taken apart, each of the board's layers by itself, turned as the
    // player sees it; the shape of a pixel as shown (the Aspect feature's); the hit boxes shown, listed and drawn as a
    // layer of their own at the board's pixels; and the tools' writing (not the notes, which say what was saved), a
    // layer of its own at the writing's size. Shift+F12 or Save scene a frame's, in the saves folder's exports/scenes/;
    // Ctrl+F12 or Record clip, the same for every frame of a few seconds (the Scene export page's Clip length)
    port::SceneExport sceneExport;
    const size_t clipLengthAt = FeatureIndex("scene_clip_length");
    auto sceneName = [&]() {
        char stamp[32] = "";
        const std::time_t now = std::time(nullptr);
        if (const std::tm *local = std::localtime(&now)) {
            std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H.%M.%S", local);
        }
        return gameId + " " + stamp;
    };
    auto scenesFolder = [&]() { return (savesFolder.empty() ? std::string(".") : savesFolder) + "/exports/scenes/"; };
    auto takeScene = [&](port::Scene &scene, int entries) {
        if (!hw.TakeScene(scene, entries)) {
            return false;
        }
        for (uint32_t &pixel : scene.picture) {
            pixel |= 0xFF000000u;
        }
        // (the hit boxes the picture shows, in the board's pixels: each kind in its colour from the Hit boxes page)
        scene.boxes.clear();
        if (hitBoxesAt < features.size() && features[hitBoxesAt] && ThisGame().hitBoxes) {
            static const char *const kKinds[HitBox::kKinds] = {"ship", "bullet", "body", "shot", "ground"};
            for (const HitBox &b : ShownHitBoxes(*board)) {
                uint32_t fill = 0, edge = 0;
                const size_t at = b.kind < HitBox::kKinds ? FeatureIndex(hitboxes::Kind(b.kind).name) : features.size();
                if (b.kind >= HitBox::kKinds || !hitboxes::Style(b.kind, at < features.size() ? features[at] : 0, fill, edge)) {
                    continue;
                }
                port::SceneBox box;
                box.player = b.kind == HitBox::Ship ? 0 : -1;
                box.kind = kKinds[b.kind];
                box.x = static_cast<int>(std::floor(b.x0));
                box.y = static_cast<int>(std::floor(b.y0));
                box.width = std::max(1, static_cast<int>(std::ceil(b.x1)) - box.x);
                box.height = std::max(1, static_cast<int>(std::ceil(b.y1)) - box.y);
                if (box.x >= scene.width || box.y >= scene.height || box.x + box.width <= 0 || box.y + box.height <= 0) {
                    continue;
                }
                box.colour = ((edge >> 24) ? edge : fill) & 0xFFFFFFu;
                box.fill = static_cast<uint8_t>(fill >> 24);
                scene.boxes.push_back(box);
            }
        }
        port::TurnScene(scene, turnNow());
        float sw = 0, sh = 0;
        shapeNow(sw, sh);
        scene.pixelAspect = (sw / static_cast<float>(scene.width)) / (sh / static_cast<float>(scene.height));
        // (what the port draws over the picture: the boxes, and the writing)
        scene.overlays.clear();
        if (!scene.boxes.empty()) {
            port::SceneLayer boxes;
            boxes.name = "overlay-boxes";
            boxes.board = "overlay";
            boxes.Clear(static_cast<size_t>(scene.width) * scene.height);
            for (const port::SceneBox &b : scene.boxes) {
                for (int y = std::max(b.y, 0); y < std::min(b.y + b.height, scene.height); y++) {
                    for (int x = std::max(b.x, 0); x < std::min(b.x + b.width, scene.width); x++) {
                        const bool rim = x == b.x || y == b.y || x == b.x + b.width - 1 || y == b.y + b.height - 1;
                        const uint32_t alpha = rim ? 0xFFu : b.fill;
                        if (alpha) {
                            boxes.pixels[static_cast<size_t>(y) * scene.width + x] = b.colour | (alpha << 24);
                            boxes.empty = false;
                        }
                    }
                }
            }
            scene.overlays.push_back(std::move(boxes));
        }
        if (hud.Any()) {
            port::SceneLayer words;
            words.name = "overlay-hud";
            words.board = "overlay";
            words.width = hud.width;
            words.height = hud.height;
            hud.WordsPicture(words.pixels);
            words.empty = std::none_of(words.pixels.begin(), words.pixels.end(), [](uint32_t p) { return (p >> 24) != 0; });
            if (!words.empty) {
                scene.overlays.push_back(std::move(words));
            }
        }
        return true;
    };
    auto saveScene = [&]() {
        port::Scene scene;
        if (!takeScene(scene, port::kSceneEntryPictures)) {
            say("NO SCENE TO SAVE YET");
            return;
        }
        say(sceneExport.Save(scene, scenesFolder(), sceneName()));
    };
    // (the Scene export page's Show scenes folder: made if there is none yet, and opened in the file manager, as a
    // file:// link SDL hands the system)
    auto showFolder = [&](const std::string &folder) {
        std::error_code error;
        std::filesystem::create_directories(std::filesystem::path(std::u8string(folder.begin(), folder.end())), error);
        std::string url = "file://";
#ifdef _WIN32
        url += '/';
#endif
        for (const unsigned char c : folder) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '_' ||
                c == '.' || c == '~' || c == ':') {
                url += static_cast<char>(c);
            } else if (c == '\\') {
                url += '/';
            } else {
                static const char kHex[] = "0123456789ABCDEF";
                url += '%';
                url += kHex[c >> 4];
                url += kHex[c & 15];
            }
        }
        if (!SDL_OpenURL(url.c_str())) {
            fprintf(stderr, "could not open %s: %s\n", folder.c_str(), SDL_GetError());
            say("THE FOLDER COULD NOT BE OPENED");
        }
    };
    auto showScenesFolder = [&]() { showFolder(scenesFolder()); };
    // (the Replays page's Keep replay: the Replay slot's file copied to the replays folder, named for the game and when
    // it was recorded)
    auto replaysFolder = [&]() { return (savesFolder.empty() ? std::string(".") : savesFolder) + "/exports/replays/"; };
    auto keepReplay = [&]() {
        const size_t slotAt = FeatureIndex("replay_slot");
        const std::string from = replayPath(1 + (slotAt < features.size() ? features[slotAt] : 0));
        std::vector<uint8_t> head(1024);
        FILE *f = OpenFile(from, "rb");
        if (!f) {
            say("NO REPLAY IN THAT SLOT");
            return;
        }
        head.resize(fread(head.data(), 1, head.size(), f));
        fclose(f);
        Archive ar(head, false);
        const ReplayInfo info = replayInfoOf(ar);
        char stamp[32] = "";
        const std::time_t when = static_cast<std::time_t>(info.when);
        if (const std::tm *local = std::localtime(&when)) {
            std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H.%M.%S", local);
        }
        const std::string folder = replaysFolder(), name = gameId + " " + stamp + ".bin";
        std::error_code error;
        const auto u8 = [](const std::string &s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); };
        std::filesystem::create_directories(u8(folder), error);
        std::filesystem::copy_file(u8(from), u8(folder + name), std::filesystem::copy_options::overwrite_existing, error);
        if (std::error_code none; !error && std::filesystem::exists(u8(port::GhostKeeper::PathOf(from)), none)) { // (its ghost with it)
            std::filesystem::copy_file(u8(port::GhostKeeper::PathOf(from)), u8(port::GhostKeeper::PathOf(folder + name)),
                                       std::filesystem::copy_options::overwrite_existing, none);
        }
        fprintf(stderr, "replay: %s kept as %s%s%s\n", from.c_str(), folder.c_str(), name.c_str(), error ? " (NOT copied)" : "");
        say(error ? "REPLAY NOT KEPT" : recomp::i18n::TrFormat("REPLAY KEPT  {}", {name}));
    };
    // (Side art's pictures are made only by the launcher's Tools > Make side art, never by the game as it plays:
    // port/side_art.h. sideArtMaking and exportWanted stay for a run started elsewhere)
    bool exportWanted = false;
    auto picturesFolder = [&]() { return (savesFolder.empty() ? std::string(".") : savesFolder) + "/exports/pictures/"; };
    auto exportPictures = [&]() {
        const int n = port::ExportSideArt(sideArtFolder, sideArtPlan, picturesFolder(), config.count("name") ? config["name"] : gameId);
        say(n > 0 ? recomp::i18n::TrFormat(n == 1 ? "{} PICTURE EXPORTED TO EXPORTS/PICTURES" : "{} PICTURES EXPORTED TO EXPORTS/PICTURES", {std::to_string(n)})
                  : "THE PICTURES COULD NOT BE EXPORTED");
    };
    // (the Capture tab's Export pictures: at once when made, else once they are)
    auto wantExport = [&]() {
        if (!sideArtMaking && port::SideArtMade(sideArtFolder, sideArtPlan)) {
            exportPictures();
        } else {
            say("MAKE THE PICTURES ON THE LAUNCHER FIRST: TOOLS > MAKE SIDE ART"); // (never made as the game plays)
        }
    };
    // Side art as the features have it now: each frame, and while the menu is open, so that a change there is seen at
    // once
    auto followSideArt = [&]() {
        // (side art, where the gadgets show nothing: port/side_art.h; its pictures made by this program run again,
        // for it or for Export pictures, taken when that ends)
        const size_t sideArtFeature = FeatureIndex("side_art");
        // (1 On and 2 Split: the game's pictures; 3 Blurred game: its own picture, live, under the window's picture
        // in each way of showing it, port/backdrop.h)
        const int sideArtChoice = sideArtFeature < features.size() ? features[sideArtFeature] : 0;
        const bool sideArtOn = sideArtChoice == 1 || sideArtChoice == 2;
        // (and how blurred: Side art blur, port/backdrop.h's BackdropDivisor)
        const size_t blurAt = FeatureIndex("side_art_blur");
        backdropStrength = blurAt < features.size() ? features[blurAt] : 0;
        hw.gpu.SetBackdrop(sideArtChoice == 3, backdropStrength);
        if (shading) {
            shading->SetBackdrop(sideArtChoice == 3, backdropStrength);
        }
        rendererBackdrop = sideArtChoice == 3;
        if (sideArtWatch && ++sideArtWatchPolls % 30 == 0) {
            if (std::string stamp = port::OwnSideArtStamp(sideArtFolder); stamp != sideArtOwnStamp) {
                sideArtOwnStamp = std::move(stamp);
                sideArt.Load(sideArtFolder);
                sideArtSay = true;
            }
        }
        if (sideArtMaking) {
            int code = 0;
            // (the pictures made so far, shown while the rest are made: side-art.txt written again after each run)
            if (sideArtOn && ++sideArtPolls % 30 == 0) {
                std::error_code e;
                const auto when = std::filesystem::last_write_time(port::SideArtPath(sideArtFolder) / "side-art.txt", e);
                if (!e && when != sideArtListed) {
                    sideArtListed = when;
                    sideArt.Load(sideArtFolder);
                }
            }
            if (SDL_WaitProcess(sideArtMaking, false, &code)) {
                SDL_DestroyProcess(sideArtMaking);
                sideArtMaking = nullptr;
                if (sideArtOn) {
                    say(code == 0 && sideArt.Load(sideArtFolder) ? "SIDE ART MADE" : "SIDE ART COULD NOT BE MADE");
                }
                if (exportWanted) {
                    exportWanted = false;
                    if (code == 0) {
                        exportPictures();
                    } else {
                        say("THE PICTURES COULD NOT BE MADE");
                    }
                }
            }
        }
        if (const size_t at = sideArtFeature; sideArtOn) {
            auto value = [&](const char *name) { return FeatureIndex(name) < features.size() ? features[FeatureIndex(name)] : 0; };
            // (Follow the stage: the first choice where the game has it, then the game's order, then each picture, and last
            // Cover and Two covers; without it the game's order first: runtime/features.cpp. A game with no pictures has only its cover)
            const size_t pickAt = FeatureIndex("side_art_picture");
            const bool hasPick = pickAt < AllFeatures().size() && !AllFeatures()[pickAt].choices.empty();
            const bool hasFollow = hasPick && AllFeatures()[pickAt].choices[0] == "Follow the stage";
            const int pick = value("side_art_picture");
            const int choices = hasPick ? static_cast<int>(AllFeatures()[pickAt].choices.size()) : 0;
            const int cover = std::clamp(pick - choices + 3, 0, 2); // (1 Cover, 2 Two covers, the last two)
            const bool follow = hasFollow && pick == 0;
            if (!sideArt.Any() && !sideArtMaking && !sideArtTried) {
                sideArtTried = true;
                sideArt.Load(sideArtFolder);
                sideArtSay = true;
            }
            // (said once each time the pictures are looked for, or Cover or Split chosen: what is wrong with the player's own;
            // with none of theirs shown, that the game has no cover, or that its pictures are to be made: never here, as the
            // game plays, only by the launcher's Tools > Make side art. Those made before, for an older list, are shown
            // until then)
            const bool split = features[at] == 2;
            if (const int asked = cover + (split ? 4 : 0); asked != sideArtAsked) {
                sideArtAsked = asked;
                sideArtSay = true;
            }
            if (sideArtSay && !sideArtMaking) {
                sideArtSay = false;
                const bool own = sideArt.HasOwn(split);
                const bool has = cover ? sideArt.HasCover() : sideArtPlan.moments.empty() || port::SideArtMade(sideArtFolder, sideArtPlan);
                const char *why = recomp::pictures::Trouble(port::SideArtPath(sideArtFolder), split, own || has);
                if (!why && !own && !has) {
                    why = cover ? recomp::pictures::kNoCover : "SIDE ART: MAKE IT ON THE LAUNCHER, TOOLS > MAKE SIDE ART";
                }
                if (why) {
                    say(why);
                }
            }
            sideArt.Choose(split, value("side_art_size") == 1, follow || cover ? -1 : pick - (hasFollow ? 2 : 1), follow,
                           !follow || !ThisGame().stage ? -1
                           : ThisGame().stagePicture  ? ThisGame().stagePicture(*board)
                                                      : ThisGame().stage(*board),
                           static_cast<double>(SDL_GetTicks()) / 1000.0, cover);
            int ow = 0, oh = 0;
            SDL_GetWindowSizeInPixels(window, &ow, &oh);
            // (below the gadgets' panels where they are on too, so that neither is over the other)
            const bool panels = !gadgets.pixels.empty();
            if (sideArt.Frame(place(), ow, oh, panels ? gadgets.bottom[0] : 0, panels ? gadgets.bottom[1] : 0)) {
                gadgetsStale = true;
            }
        } else if (sideArt.Off()) {
            gadgetsStale = true;
            sideArtTried = false; // (on again later: looked for again, the player's own pictures too)
            sideArt.Clear();
        }
    };
    auto sceneClip = [&]() {
        if (sceneExport.Recording()) {
            sceneExport.StopClip();
            hw.WantScene(false);
            say("SAVING SCENE CLIP...");
            return;
        }
        static const int kSeconds[] = {3, 5, 10};
        const int seconds = kSeconds[clipLengthAt < features.size() ? std::clamp(features[clipLengthAt], 0, 2) : 0];
        const double fps = 1e9 / static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(Hw::kFrameTime).count());
        say(sceneExport.StartClip(scenesFolder(), sceneName() + " clip", static_cast<int>(std::lround(seconds * fps)), fps));
        hw.WantScene(sceneExport.Recording());
    };
    // (Esc, F1, the gamepad's menu buttons, Start and Select: the menu opened, or closed at once from any page)
    auto toggleMenu = [&]() {
        if (menu.IsOpen()) {
            menu.Close();
        } else {
            openMenu();
        }
    };
    // Reset all options: every feature as the launcher's Enhanced preset has it (settings.ini's own values taken out;
    // the menu puts the speed back to full itself). The Screen, Aspect and Shader follow at the next frame
    // (followShape, followShader)
    auto resetOptions = [&]() {
        if (!settingsPath.empty()) {
            recomp::Ini ini(settingsPath);
            ini.load();
            recomp::SetPreset(ini, AllFeatures(), "enhanced");
            ini.save();
            features = recomp::FeatureValues(ini, AllFeatures());
        } else {
            for (size_t i = 0; i < features.size(); i++) {
                features[i] = (AllFeatures()[i].flags & recomp::kFeatureEnhanced) ? 1 : 0;
            }
        }
        if (attract) {
            attract = false;
            beginAttract(); // (the player's own values are the reset ones; attract mode goes on)
        }
    };
    bool resetWanted = false, beginWanted = false;
    int gameCommandWanted = -1;
    // Stopped (P; never a menu row): `steps` frames still to go on by one at a time (O; Tab or a
    // gamepad's right trigger, fast forward's controls, held: frame after frame after a moment); the picture shown
    // again with the frame's number once stopped (pauseShown)
    int steps = 0, stepHeld = 0;
    bool pauseShown = true;
    // (the menu closed: the game held the Game page's Countdown after the menu, its seconds, with a countdown over it,
    // so the player is ready)
    const size_t resumeCountdownAt = FeatureIndex("resume_countdown");
    uint64_t resumeAt = 0;
    bool menuWasOpen = false;
    // (and the Training page's Countdown after rewind: the same countdown, started when rewind is let go. Its choice's
    // number is an index into 0, 1, 3 and 5 seconds. It is kept only while the game stands as it was left: any other
    // jump of the board, or a tool pressed, ends it)
    const size_t rewindCountdownAt = FeatureIndex("rewind_countdown");
    bool resumeAfterRewind = false;
    uint64_t resumeFrame = 0;
    auto stop = [&](bool on) {
        paused = on;
        steps = 0;
        pauseShown = !on;
    };
    auto handleChosen = [&](const recomp::Menu::Chosen &chosen) {
        switch (chosen.kind) {
        case recomp::Menu::Chosen::Save:
            saveState(menu.Slot());
            menu.Close();
            break;
        case recomp::Menu::Chosen::Load:
            if (loadState(menu.Slot())) {
                menu.Close();
            } else {
                menu.Note("No state in that slot (or one from another version).");
            }
            break;
        case recomp::Menu::Chosen::Quit:
            keepPicture(); // (before the menu goes: the game's picture, not the menu's)
            running = false;
            break;
        case recomp::Menu::Chosen::Command:
            // (the first command: Host a match, or Stop hosting; the second: Begin at the stage; then the game's own,
            // each of which begins a new game its own way: Game::command; then Attract mode's Start)
            if (buttonSetupCommand >= 0 && chosen.id == buttonSetupCommand) {
                buttonSetupAsked = true; // (over the menu, which stays open: back to it after)
                return;
            } else if (bestsCommand >= 0 && chosen.id == bestsCommand) {
                const uint64_t now = SDL_GetTicks();
                if (clearBestsAsked && now - clearBestsAsked < 5000) {
                    gadgets.ClearBests();
                    saveBests();
                    clearBestsAsked = 0;
                    menu.Note("This game's best scores are cleared.");
                } else {
                    clearBestsAsked = now;
                    menu.Note("Choose it again to clear this game's best scores.");
                }
                return; // (the menu stays open)
            } else if (chosen.id == sceneCommand) {
                saveScene();
            } else if (chosen.id == sceneCommand + 1) {
                sceneClip();
            } else if (picturesCommand >= 0 && chosen.id == picturesCommand) {
                wantExport();
            } else if (picturesCommand >= 0 && chosen.id == picturesCommand + 1) {
                showFolder(picturesFolder());
            } else if (crtCommand >= 0 && chosen.id == crtCommand + 1) {
                showFolder(sideArtFolder);
                sideArtWatch = true;
                sideArtOwnStamp = port::OwnSideArtStamp(sideArtFolder);
            } else if (crtCommand >= 0 && chosen.id == crtCommand) {
                if (recomp::sdl::SwitchresActive()) {
                    crtPictureAsked = true;
                } else {
                    menu.Note("Only with the CRT output on, in full screen on the CRT, on Windows or Linux (X11).");
                    return;
                }
            } else if (chosen.id == sceneCommand + 2) {
                showScenesFolder();
            } else if (chosen.id == attractCommand) {
                attractWanted = true;
            } else if (chosen.id == replayCommand || chosen.id == replayCommand + 1) {
                replayAsk(chosen.id == replayCommand ? 1 : 2);
            } else if (chosen.id == replayCommand + 2) {
                replayAsk(3); // (power-on: the board made anew, then recorded from there)
            } else if (chosen.id == replayCommand + 3) {
                keepReplay();
            } else if (chosen.id == ghostFolderCommand) {
                showFolder(port::ghost_files::Utf8(ghostsFolder));
            } else if (chosen.id == ghostCommand) {
                replayWanted = 4;
            } else if (chosen.id == replayFolderCommand) {
                showFolder(replaysFolder());
            } else if (chosen.id >= firstGameCommand) {
                gameCommandWanted = chosen.id - firstGameCommand;
            } else {
                (chosen.id == 1 ? beginWanted : hostWanted) = true;
            }
            menu.Close();
            break;
        case recomp::Menu::Chosen::Action:
            if (chosen.id == 1) {
                controls.coinFrames = 4;
            } else if (chosen.id == 2) {
                if (Controls::TestAtPowerOn(*board)) {
                    controls.testAsked = true;
                } else {
                    controls.testFrames = controls.kTestPressFrames;
                    say("TEST SWITCH HELD  THE TEST MENU OPENS IN A FEW SECONDS");
                }
            }
            menu.Close();
            break;
        case recomp::Menu::Chosen::Reset:
            resetWanted = true;
            if (ThisGame().command) {
                ThisGame().command(-1); // (a plain reset: no mode)
            }
            menu.Close();
            break;
        case recomp::Menu::Chosen::ResetOptions:
            resetOptions();
            menu.Note("Every option is back as it first was.");
            break;
        default: break;
        }
        speed = menu.Speed() < 0 ? recomp::layout::kFull : menu.Speed();
    };

    // ---- Straight to the title (the Game page's Start feature, on unless the player says the whole boot): from the
    // board's power-on to game.cfg's title_frame the game runs unseen and unheard, as fast as the machine goes, with no
    // controls but a check's scripted ones; the picture comes with the title. The frames are the board's own, run as
    // they always are: the game is where a shown boot leaves it, frame for frame, so the checks' runs (whose presses
    // come later) are the same either way. In an online match both sides have the board at power-on (the host's,
    // sent whole: small, VRAM still empty) and the host's choice of this (a Game page feature); each runs the boot
    // itself (bootUnseen) with no controls before the match's first frame, so the two are alike at the title. (The
    // host's state taken at the title instead would be some 11 MB to send on a CV1000, its VRAM full)
    const uint64_t titleFrame = config.count("title_frame") ? strtoull(config["title_frame"].c_str(), nullptr, 0) : 0;
    const size_t bootAt = FeatureIndex("boot");
    auto skipBoot = [&]() { return titleFrame > 0 && bootAt < features.size() && features[bootAt] != 1; }; // (1: the whole boot)
    auto darkBoot = [&]() { return bootAt < features.size() && features[bootAt] == 2; }; // (no loading screen: black)
    bool booting = skipBoot();
    if (!startState.empty()) {
        std::vector<uint8_t> data;
        if (!ReadWholeFile(startState, data)) {
            fprintf(stderr, "cannot read %s\n", startState.c_str());
            return 1;
        }
        Archive ar(data, false);
        board->Serialize(ar);
        if (!ar.Ok()) {
            fprintf(stderr, "%s is not a state of this game and build\n", startState.c_str());
            return 1;
        }
        hw.AfterLoad();
        hw.ToolsLost();
        gadgets.ScoresLost();
        booting = false;
    }
    auto resetBoard = [&]() {
        aheadForget(); // (frames run ahead are not the new board's)
        gadgets.Over();
        std::string why;
        auto fresh = std::make_unique<Board>();
        if (LoadSet(romFolder, config, *fresh, why)) {
            saveScores();
            scores.BoardMade();
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_INTERPRETED_ONLY)
            todaysHeld = false;
#endif
            hw.CarryOver(*fresh);
            Hw::StartCpu(*fresh);
            board = std::move(fresh);
            controls.testFrames = 0; // (a press still under way is not the new board's)
            {
                SettingsStore store = hw.Store(); // (the Board page's settings, as they are chosen now)
                boardSettings.Apply(store, features);
            }
            attach();
            hw.Attach();
            hw.ToolsLost();
            shipBack(shipFresh);
            booting = skipBoot();
            lag.look = 0; // (a look under way: let go)
            replayRun.lost = true;
        }
    };

    // ---- Replay files (ReplayRun): in the saves folder, a slot each as the save states have (the menu's Slot) ----
    // (a feature a replay keeps: one that changes the game, not one the player has their own, as online play has them)
    // (the tools that leave the game as it is, though not each player's own online, are not)
    auto replayKeeps = [&](size_t i) {
        for (ToolkitFeature tool : {ToolkitFeature::RunAhead, ToolkitFeature::InputLag, ToolkitFeature::PracticePoint, ToolkitFeature::Rewind,
                                    ToolkitFeature::FastForward}) {
            if (i == FeatureIndex(tool)) {
                return false;
            }
        }
        return i < AllFeatures().size() && AllFeatures()[i].category != kReplaysPage && !port::Netplay::OwnFeature(AllFeatures()[i]);
    };
    // (a frame's controls as the file has them, and those of a file taken in)
    struct ReplayControls {
        uint32_t held[3];
    };
    auto takeControls = [](const std::vector<ReplayControls> &from, std::vector<FrameControls> &to) {
        to.clear();
        for (const ReplayControls &c : from) {
            to.push_back({{c.held[0], c.held[1], c.held[2]}, {}});
        }
    };
    auto replayBegin = [&](const std::string &path) {
        endAttract();
        replayRun = {};
        hw.BeforeSave();
        Archive ar(replayRun.state, true);
        board->Serialize(ar);
        replayRun.ship = shipNow();
        replayRun.start = board->frame;
        replayRun.features = features;
        replayRun.table = scores.Kept();
        replayRun.path = path;
        replayRun.recording = true;
        ghosts.Begin();
    };
    auto replayWrite = [&]() {
        std::vector<uint8_t> body;
        Archive bodyAr(body, true);
        std::string kept; // (name=value lines: read back by name, so a feature added since leaves the rest in place)
        for (size_t i = 0; i < replayRun.features.size(); i++) {
            if (replayKeeps(i)) {
                kept += AllFeatures()[i].name + "=" + std::to_string(replayRun.features[i]) + "\n";
            }
        }
        std::vector<char> text(kept.begin(), kept.end());
        bodyAr.Vec(text);
        bodyAr.Vec(replayRun.state);
        // (the controls alone, as format 4 has them; the asks of the ship after everything else, where there are any)
        std::vector<ReplayControls> controlsRead;
        std::vector<uint8_t> asksMade;
        std::vector<float> asksAt;
        for (const FrameControls &frame : replayRun.frames) {
            controlsRead.push_back({{frame.held[0], frame.held[1], frame.held[2]}});
            uint8_t made = 0;
            for (int i = 0; i < frame.asks.count; i++) {
                const ShipAsks::Ask &ask = frame.asks.asked[i];
                made = static_cast<uint8_t>(made | (ask.put ? 2 : 1) << (i * 2));
                asksAt.push_back(ask.x);
                asksAt.push_back(ask.y);
            }
            asksMade.push_back(made);
        }
        bodyAr.Vec(controlsRead);
        bodyAr.Pod(replayRun.endHash);
        std::vector<uint64_t> blocks; // (each kReplayBlock frames' part hashes made one)
        for (size_t b = 0; (b + 1) * kReplayBlock <= replayRun.parts.size(); b++) {
            uint64_t h = 0xCBF29CE484222325ull;
            bool known = true;
            for (size_t i = b * kReplayBlock; i < (b + 1) * kReplayBlock; i++) {
                known = known && replayRun.parts[i];
                h = (h ^ replayRun.parts[i]) * 0x100000001B3ull;
            }
            blocks.push_back(known ? h : 0); // (0: a frame not hashed, not compared)
        }
        bodyAr.Vec(blocks);
        bodyAr.Vec(replayRun.table);
        if (!asksAt.empty()) {
            bodyAr.Vec(asksMade);
            bodyAr.Vec(asksAt);
            bodyAr.Vec(replayRun.ship);
        }
        uLongf packedSize = compressBound(static_cast<uLong>(body.size()));
        std::vector<uint8_t> packed(packedSize);
        if (compress2(packed.data(), &packedSize, body.data(), static_cast<uLong>(body.size()), Z_BEST_SPEED) != Z_OK) {
            return false;
        }
        packed.resize(packedSize);
        std::vector<uint8_t> data;
        Archive ar(data, true);
        std::string header = asksAt.empty() ? replayHeader : replayHeaderShip;
        uint64_t length = header.size();
        ar.Pod(length);
        ar.Bytes(header.data(), header.size());
        int64_t when = static_cast<int64_t>(std::time(nullptr));
        uint64_t frames = replayRun.frames.size(), bodySize = body.size();
        ar.Pod(when);
        ar.Pod(frames);
        ar.Pod(bodySize);
        ar.Vec(packed);
        const std::string temp = replayRun.path + ".new";
        {
            std::error_code error; // (the saves folder, or a check's, made if there is none yet)
            const std::filesystem::path folder = std::filesystem::path(std::u8string(temp.begin(), temp.end())).parent_path();
            if (!folder.empty()) {
                std::filesystem::create_directories(folder, error);
            }
        }
        FILE *f = OpenFile(temp, "wb");
        if (!f) {
            return false;
        }
        const bool wrote = fwrite(data.data(), 1, data.size(), f) == data.size();
        fclose(f);
        return wrote && ReplaceFileWith(temp, replayRun.path);
    };
    // (the Slowdown feature as it is now: before each frame, and again where a replay sets the features or gives them back)
    auto setTiming = [&]() {
        const size_t at = FeatureIndex(ToolkitFeature::Slowdown);
        hw.SetTiming(at < features.size() ? features[at] : 1); // (0: as the board, 1: off, 2: light, 3: lighter)
    };
    // (the board as the replay began, its features set, played from its first frame; false: no replay there, or one of
    // another build or game, and the game as it was. The player's board is kept, and what it holds written out first)
    // (`inside`: its bytes, where it is in another file)
    auto replayPlay = [&](const std::string &path, const std::vector<uint8_t> *inside = nullptr) {
        std::vector<uint8_t> data;
        if (inside) {
            data = *inside;
        } else if (!ReadWholeFile(path, data)) {
            return false;
        }
        Archive ar(data, false);
        const ReplayInfo info = replayInfoOf(ar);
        ReplayRun run;
        std::vector<char> text;
        if (info.ours) {
            std::vector<uint8_t> packed;
            ar.Vec(packed);
            // (a body of a size no replay has, from a file damaged, say: not made room for)
            if (!ar.Ok() || info.bodySize > (uint64_t(1) << 31)) {
                return false;
            }
            std::vector<uint8_t> body(static_cast<size_t>(info.bodySize));
            uLongf bodySize = static_cast<uLongf>(body.size());
            if (uncompress(body.data(), &bodySize, packed.data(), static_cast<uLong>(packed.size())) != Z_OK || bodySize != body.size()) {
                return false;
            }
            Archive bodyAr(body, false);
            bodyAr.Vec(text);
            bodyAr.Vec(run.state);
            std::vector<ReplayControls> controlsRead;
            bodyAr.Vec(controlsRead);
            bodyAr.Pod(run.endHash);
            bodyAr.Vec(run.blocks);
            bodyAr.Vec(run.table);
            std::vector<uint8_t> asksMade;
            std::vector<float> asksAt;
            if (info.ship) {
                bodyAr.Vec(asksMade);
                bodyAr.Vec(asksAt);
                bodyAr.Vec(run.ship);
            }
            if (!bodyAr.Ok() || !scores.Fits(run.table)) {
                return false;
            }
            takeControls(controlsRead, run.frames);
            size_t at = 0;
            for (size_t f = 0; f < asksMade.size() && f < run.frames.size(); f++) {
                ShipAsks &asks = run.frames[f].asks;
                for (int made = asksMade[f] & 15; made && at + 1 < asksAt.size(); made >>= 2, at += 2) {
                    asks.asked[asks.count++] = {asksAt[at], asksAt[at + 1], (made & 2) != 0};
                }
            }
        } else {
            // (0.9.0-beta.1's, format 2: the same body uncompressed after its header, without the check's blocks, so
            // checked only at its end, as it was then)
            Archive old(data, false);
            uint64_t length = 0;
            old.Pod(length);
            std::string header(length < 256 ? length : 0, ' ');
            old.Bytes(header.data(), header.size());
            old.Vec(text);
            old.Vec(run.state);
            std::vector<ReplayControls> controlsRead;
            old.Vec(controlsRead);
            old.Pod(run.endHash);
            old.Vec(run.table);
            if (!old.Ok() || header != port::kReplayMagicV2 + stateHeader || !scores.Fits(run.table)) {
                return false;
            }
            takeControls(controlsRead, run.frames);
        }
        // (the player's own EEPROM, flash and scores written as they are, before the replay's are on the board; started to
        // watch one, --replay, nothing has been played yet, and the board's score RAM is not the game's table yet)
        if (!replayAtLaunch) {
            saveKept();
            saveFlash(true);
            saveScores();
        }
        replayAtLaunch = false;
        std::vector<uint8_t> before; // (kept as it is first, so a state that does not read leaves the game as it was)
        Archive keep(before, true);
        hw.BeforeSave();
        board->Serialize(keep);
        const uint64_t homeFrame = board->frame, homeHash = board->StateHash();
        Archive state(run.state, false);
        board->Serialize(state);
        if (!state.Ok()) {
            Archive back(before, false);
            board->Serialize(back);
            return false;
        }
        endAttract();
        aheadForget();
        hw.AfterLoad();
        hw.ToolsLost();
        homeScores = gadgets.Scores();
        gadgets.ScoresLost();
        booting = false;
        replaying = false;
        run.start = board->frame;
        run.own = features;
        run.stage = ThisGame().stage ? ThisGame().stage(*board) : -1;
        // (where its stages begin, as its ghost has them: the bar's marks, and whether there is a next one)
        spelunk::GhostTrack track;
        std::vector<uint8_t> beside;
        if (!path.empty() && ReadWholeFile(port::GhostKeeper::PathOf(path), beside)) {
            port::ghost_files::TakeExtras(beside);
            if (port::UnpackGhost(gameId, beside, track) && track.frames.size() == run.frames.size()) {
                int last = run.stage;
                for (const auto &begun : track.starts) {
                    const int stage = begun.stage < 0 || !ThisGame().stagePicture ? begun.stage : begun.stage & 0xFF;
                    if (stage >= 0 && stage != last) {
                        last = stage;
                        run.stages.push_back(run.start + begun.at + 1);
                    }
                }
            }
        }
        const std::string kept(text.begin(), text.end());
        for (size_t at = 0; at < kept.size();) {
            const size_t end = std::min(kept.find('\n', at), kept.size()), eq = kept.find('=', at);
            if (eq < end) {
                const size_t i = FeatureIndex(kept.substr(at, eq - at));
                if (i < features.size() && replayKeeps(i)) {
                    features[i] = atoi(kept.substr(eq + 1, end - eq - 1).c_str());
                }
            }
            at = end + 1;
        }
        run.path = path;
        run.playing = true;
        run.home = std::move(before);
        run.homeShip = shipNow();
        shipBack(run.ship);
        run.ownTable = scores.Kept();
        scores.Keep(run.table); // (the game given the table it was given as this was recorded, not the player's now)
        fprintf(stderr, "replay: the player's board kept at frame %llu (%016llx)\n", static_cast<unsigned long long>(homeFrame),
                static_cast<unsigned long long>(homeHash));
        replayRun = std::move(run);
        ghosts.Begin();
        replayShown = true;
        setTiming();
        return true;
    };
    // (watching one is over: its speed and its stop with it)
    auto watchOver = [&]() {
        replayRun.marks.Clear();
        replayRun.toStage = false;
        if (replayRun.ownSpeed >= 0) {
            menu.SetSpeed(replayRun.ownSpeed);
            speed = replayRun.ownSpeed;
            replayRun.ownSpeed = -1;
        }
        if (replayRun.stopped) {
            replayRun.stopped = false;
            paused = false;
        }
    };
    // (recording ended and the file written, or playing ended and the player's board and features given back; `atEnd`:
    // the board is where the replay's last frame left it, so its hash is the replay's end. `home`: false where the board
    // is no longer the replay's (a state loaded), so it stays as it is. A reset or an online match ends the replay first)
    auto replayStop = [&](bool atEnd, bool home = true) {
        if (replayRun.recording) {
            replayRun.recording = false;
            replayRun.endHash = atEnd ? board->StateHash() : 0;
            const bool wrote = replayWrite();
            fprintf(stderr, "replay: %llu frames %s %s\n", static_cast<unsigned long long>(replayRun.frames.size()),
                    wrote ? "written to" : "NOT written to", replayRun.path.c_str());
            if (wrote && ghosts.Write(replayRun.path, gameId, replayRun.frames.size())) {
                fprintf(stderr, "ghost: %llu frames written beside it\n", static_cast<unsigned long long>(replayRun.frames.size()));
            }
            ghostStale = true;
            say(wrote ? "REPLAY SAVED" : "REPLAY NOT SAVED");
        }
        replayRun.playing = false;
        watchOver();
        for (size_t i = 0; i < features.size() && i < replayRun.own.size(); i++) {
            features[i] = replayKeeps(i) ? replayRun.own[i] : features[i];
        }
        if (replayShown) {
            // (played, or taken over and recorded on: the player's board back, or where the game goes on, the player's
            // score table in it; neither in an online match)
            replayShown = false;
            scores.Keep(std::move(replayRun.ownTable));
            if (home && !replayRun.lost && !replayRun.home.empty()) {
                aheadForget();
                Archive back(replayRun.home, false);
                board->Serialize(back);
                shipBack(replayRun.homeShip);
                if (scores.Any()) {
                    scores.PutOver(hw.ScoreRam(scoreBase), scoreBase);
                }
                hw.AfterLoad();
                hw.ToolsLost();
                gadgets.PutScores(homeScores);
                fprintf(stderr, "replay: the player's board back at frame %llu (%016llx)\n", static_cast<unsigned long long>(board->frame),
                        static_cast<unsigned long long>(board->StateHash()));
            } else if ((home || replayRun.lost) && scores.Any()) {
                scores.PutOver(hw.ScoreRam(scoreBase), scoreBase); // (a state loaded in it, a reset, or a run taken over ended)
            }
            replayRun.home.clear();
        }
        setTiming();
        replayRun.own.clear();
        replayRun.lost = false;
        ghosts.End();
    };
    // (one playing taken over by the player)
    auto replayTakeOver = [&]() {
        // (the replay's features kept while the game goes on, the player's own again at a state loaded or a reset)
        replayRun.playing = false;
        replayRun.handOver = replayRun.skipTo = 0;
        watchOver();
        ghosts.End();
        replayRun.home.clear(); // (the game goes on from here, as from a state loaded: the player's score table in it)
        replayShown = false;
        scores.Keep(std::move(replayRun.ownTable));
        if (scores.Any()) {
            scores.PutOver(hw.ScoreRam(scoreBase), scoreBase);
        }
        fprintf(stderr, "replay: taken over at frame %llu\n", static_cast<unsigned long long>(board->frame));
    };
    // ---- Watching a replay ----
    // (the game's own controls, so that a gamepad has all of it: left and right 10 seconds, or stopped a frame; up and down the
    // speed; button 1 stops; button 2 with left or right the stage before or the next; Start takes over. Pause, a frame back, the
    // stages and the bar by Arcade Laoban, from the Switch port)
    auto sayStage = [&](int stage) {
        const auto &names = ThisGame().stageNames;
        say(static_cast<size_t>(stage) < names.size() ? recomp::i18n::Tr(names[static_cast<size_t>(stage)])
                                                      : recomp::i18n::TrFormat("Stage {}", {std::to_string(stage + 1)}));
    };
    auto stoppedWords = [&]() {
        if (!replayRun.playing) {
            return recomp::i18n::TrFormat("STOPPED  FRAME {}", {std::to_string(frameCount)});
        }
        const double seconds = static_cast<double>(board->frame - replayRun.start) * std::chrono::duration<double>(Hw::kFrameTime).count();
        char words[48];
        snprintf(words, sizeof words, "%d:%05.2f", static_cast<int>(seconds) / 60, std::fmod(seconds, 60.0));
        return recomp::i18n::TrFormat("STOPPED  {}", {words});
    };
    auto watchBar = [&]() {
        if (!replayRun.playing || replayRun.handOver || (!paused && !replayRun.barFrames)) {
            return;
        }
        replayRun.barFrames -= replayRun.barFrames > 0;
        const float all = static_cast<float>(std::max<size_t>(replayRun.frames.size(), 1));
        auto place = [&](uint64_t at) { return std::clamp(static_cast<float>(at - std::min(at, replayRun.start)) / all, 0.0f, 1.0f); };
        std::vector<float> begun;
        for (const uint64_t at : replayRun.stages) {
            begun.push_back(place(at));
        }
        if (begun.empty()) {
            for (const auto &m : replayRun.marks.All()) {
                begun.push_back(place(m.at));
            }
        }
        hud.Bar(place(board->frame), begun);
        hud.Text(0.5f, 0.175f, 0, recomp::i18n::Tr(paused ? "LEFT, RIGHT: A FRAME   BUTTON 1: PLAY" : "LEFT, RIGHT: 10 S   UP, DOWN: SPEED   BUTTON 1: STOP"));
        hud.Text(0.5f, 0.175f, 0, recomp::i18n::Tr("BUTTON 2 + LEFT, RIGHT: STAGE   START: TAKE OVER"));
    };
    // (the board as a mark has it, or as the replay began)
    auto watchPut = [&](const port::ReplayMarks::Mark *mark) {
        std::vector<uint8_t> state = mark ? port::ReplayMarks::State(*mark) : std::vector<uint8_t>();
        const bool kept = !state.empty();
        if (!kept) {
            state = replayRun.state;
        }
        Archive ar(state, false);
        board->Serialize(ar);
        shipBack(kept ? mark->ship : replayRun.ship);
        hw.AfterLoad();
        hw.ToolsLost();
        aheadForget();
    };
    // (to a frame: by rewind's moments where they reach, else from the last mark before it, and on from there unseen. The frame
    // after it is the one shown)
    auto watchTo = [&](uint64_t to) {
        to = std::clamp(to, replayRun.start, replayRun.start + replayRun.frames.size());
        const port::ReplayMarks::Mark *mark = replayRun.marks.Before(to);
        const char *how = "on";
        if (to < board->frame) {
            how = "rewind's moments";
            while (board->frame > to && momentBack()) {
            }
            if (board->frame > to) {
                how = mark ? "a stage's start" : "its start";
                watchPut(mark);
            }
        } else if (mark && mark->at > board->frame) {
            how = "a stage's start";
            watchPut(mark);
        }
        const int stage = ThisGame().stage ? ThisGame().stage(*board) : -1;
        mark = replayRun.marks.Before(board->frame);
        replayRun.stage = stage >= 0 ? stage : mark ? mark->stage : -1;
        fprintf(stderr, "replay: at frame %llu (%s), on to %llu\n", static_cast<unsigned long long>(board->frame), how, static_cast<unsigned long long>(to));
        replayRun.toStage = false;
        replayRun.skipTo = board->frame < to ? to : 0;
        steps = paused && !replayRun.skipTo ? 1 : 0;
        if (audio) {
            SDL_ClearAudioStream(audio);
        }
    };
    auto watchStage = [&](bool on) {
        if (!on) {
            // (this stage's start, or within three seconds of it the one before's)
            const uint64_t now = board->frame;
            const port::ReplayMarks::Mark *mark = now > 180 ? replayRun.marks.Before(now - 181) : nullptr;
            const int stage = mark ? mark->stage : -1;
            watchTo(mark ? mark->at : replayRun.start);
            if (stage >= 0) {
                sayStage(stage);
            } else {
                say("FROM THE START");
            }
        } else if (const port::ReplayMarks::Mark *mark = replayRun.marks.After(board->frame)) {
            const int stage = mark->stage;
            watchTo(mark->at);
            sayStage(stage);
        } else if (!replayRun.stages.empty() && replayRun.stages.back() <= board->frame) {
            say("NO LATER STAGE");
        } else {
            // (not been there yet: run on until one begins; kept where it is, to come back to if none does)
            std::vector<uint8_t> state;
            Archive ar(state, true);
            hw.BeforeSave();
            board->Serialize(ar);
            replayRun.back = std::move(state);
            replayRun.backShip = shipNow();
            replayRun.toStage = true;
            replayRun.skipTo = replayRun.start + replayRun.frames.size();
            steps = 0;
            fprintf(stderr, "replay: on from frame %llu to the next stage\n", static_cast<unsigned long long>(board->frame));
        }
    };
    size_t replayKeyAt = 0, replayKeyWait = 0;
    auto replayWatch = [&]() {
        if (replayRun.toStage && board->frame + 1 >= replayRun.start + replayRun.frames.size()) {
            Archive ar(replayRun.back, false);
            board->Serialize(ar);
            shipBack(replayRun.backShip);
            hw.AfterLoad();
            hw.ToolsLost();
            aheadForget();
            replayRun.stage = ThisGame().stage(*board);
            replayRun.toStage = false;
            replayRun.skipTo = 0;
            steps = paused ? 1 : 0;
            say("NO LATER STAGE");
        }
        SDL_PumpEvents();
        const bool *keys = SDL_GetKeyboardState(nullptr);
        uint32_t host = port::BoundBits(table, bindings, 0, keys, controls.pads[0]) | port::BoundBits(table, bindings, 1, keys, controls.pads[1]) |
                        controls.scripted[0] | controls.scripted[1]; // (a check's --press too, as the tools' buttons)
        if (frameCount >= replayKeysFrom && replayKeyAt < replayKeys.size() && !replayRun.skipTo && !steps && ++replayKeyWait >= 20) {
            // (a check's --replay-keys: l r u d as the stick, p button 1, b n button 2 with left and right, s Start, . nothing)
            replayKeyWait = 0;
            const char key = replayKeys[replayKeyAt++];
            host |= key == 'l' ? 0x04u : key == 'r' ? 0x08u : key == 'u' ? 0x01u : key == 'd' ? 0x02u : key == 'p' ? 0x10u : key == 'b' ? 0x24u : key == 'n' ? 0x28u
                : key == 's' ? port::kStartBit : 0u;
            fprintf(stderr, "replay keys: %c at frame %llu hash %016llx\n", key, static_cast<unsigned long long>(board->frame),
                    static_cast<unsigned long long>(board->StateHash()));
        }
        uint32_t pressed = host & ~replayRun.hostBefore;
        replayRun.hostBefore = host;
        if (replayRun.handOver) {
            return; // (Play against the ghost, on its way there)
        }
        replayRun.stepHeld = paused && !(host & 0x20) && (host & 0x0C) ? replayRun.stepHeld + 1 : 0;
        if (replayRun.stepHeld > 24 && replayRun.stepHeld % 4 == 0 && !replayRun.skipTo) {
            pressed |= host & 0x0C; // (held: frame after frame)
        }
        if (pressed & (0x3F | port::kStartBit)) {
            replayRun.barFrames = 240;
        }
        const uint64_t jump = static_cast<uint64_t>(10 / std::chrono::duration<double>(Hw::kFrameTime).count()), now = board->frame;
        if (pressed & port::kStartBit) {
            replayTakeOver();
            say("YOURS FROM HERE");
        } else if (pressed & 0x10) {
            // (on the way somewhere: stopped here)
            const bool onTheWay = replayRun.skipTo != 0;
            replayRun.skipTo = 0;
            replayRun.toStage = false;
            stop(onTheWay || !paused);
            replayRun.stopped = paused;
            steps = onTheWay ? 1 : 0;
        } else if ((pressed & 0x0C) && (host & 0x20)) {
            watchStage((pressed & 0x08) != 0);
        } else if ((pressed & 0x0C) && paused) {
            if (pressed & 0x08) {
                steps++;
            } else {
                watchTo(now > replayRun.start + 2 ? now - 2 : replayRun.start);
            }
        } else if (pressed & 0x08) {
            watchTo((replayRun.toStage ? now : std::max(replayRun.skipTo, now)) + jump); // (pressed again: 10 s more)
            say("+10 S");
        } else if (pressed & 0x04) {
            watchTo(now > replayRun.start + jump ? now - jump : replayRun.start);
            say("-10 S");
        } else if (pressed & 0x03) {
            if (replayRun.ownSpeed < 0) {
                replayRun.ownSpeed = speed;
            }
            speed = std::clamp(speed + (pressed & 0x01 ? 1 : -1), 0, recomp::layout::kSpeedCount - 1);
            menu.SetSpeed(speed);
            say(std::string("SPEED ") + recomp::layout::SpeedOf(speed).name);
        }
    };
    // (Play against the ghost: what to tell the player)
    auto ghostStart = [&]() -> const char * {
        if (!ghostShown.On()) {
            return "CHOOSE A GHOST FIRST";
        }
        const size_t fromAt = FeatureIndex("ghost_from");
        const int64_t first = ghostShown.From(fromAt < features.size() ? features[fromAt] : 0);
        if (first < 0) {
            return "THE GHOST HAS NO SUCH STAGE";
        }
        // (the replay inside its file, or the slot's, or one put beside it with the same name)
        const std::string file = ghostPath(ghostRead);
        if (!(ghostShown.Replay().empty() ? replayPlay(file.substr(0, file.size() - 6) + ".bin") : replayPlay("", &ghostShown.Replay()))) {
            return "THE GHOST HAS NO REPLAY WITH IT (OR ONE FROM ANOTHER VERSION)";
        }
        if (replayRun.frames.size() != ghostShown.Frames()) {
            replayStop(false);
            return "THE REPLAY WITH IT IS NOT THE GHOST'S";
        }
        replayRun.handOver = replayRun.skipTo = replayRun.start + static_cast<uint64_t>(first);
        return "GOING TO WHERE THE GHOST STARTS";
    };
    // The loading screen, while the game is run unseen to where something begins: drawn a few times a second whatever the
    // speed the frames go at (called after any of them)
    auto loadingShown = std::chrono::steady_clock::time_point{};
    int loadingStep = 0;
    auto loading = [&](bool dark = false) {
        const auto now = std::chrono::steady_clock::now();
        const auto since = now - loadingShown;
        if (since < std::chrono::milliseconds(66)) {
            return;
        }
        loadingStep = since > std::chrono::seconds(1) ? 3 : loadingStep + 1; // (a new one: from its beginning)
        loadingShown = now;
        int w = 0, h = 0;
        canvasSize(w, h);
        // (upright on a monitor turned on its side, as the words over the picture are)
        const int turn = recomp::turn::Normal(menuTurnNow());
        int uw = w, uh = h;
        if (turn) {
            recomp::turn::TurnedSize(turn, w, h, uw, uh);
        }
        std::vector<uint32_t> upright(static_cast<size_t>(uw) * uh, 0xFF000000u);
        if (!dark) {
            port::DrawLoading(upright.data(), uw, uh, compactMenu(), loadingStep, recomp::i18n::Tr("Loading"));
        }
        shown.resize(static_cast<size_t>(w) * h);
        if (turn) {
            recomp::turn::TurnPixels(upright.data(), uw, uh, turn, shown.data());
        } else {
            shown = upright;
        }
        show(shown, w, h);
    };
    // (an online match: the boot run here and now on both sides, from the power-on both have, before the match's first
    // frame; the other side kept told this one is still here)
    auto bootUnseen = [&](port::Netplay *keepAlive) {
        if (!skipBoot()) {
            return;
        }
        const uint32_t none[3] = {0, 0, 0};
        const uint32_t *forcedBefore = controls.forced;
        controls.forced = none;
        while (board->frame < titleFrame) {
            controls.readThisFrame = false;
            beforeFrame();
            hw.NetFrame();
            hw.Sound().clear();
            if (!controls.readThisFrame) {
                controls.Read();
            }
            if (ThisGame().afterFrame) {
                ThisGame().afterFrame(*board, features);
            }
            if (keepAlive && board->frame % 30 == 0) {
                keepAlive->KeepAlive();
            }
            loading(darkBoot());
        }
        controls.forced = forcedBefore;
        booting = false;
    };

    // ---- Online play (port/netplay.h, port/online.h): Netplay runs the match's frames through netGame ----
    std::unique_ptr<port::Netplay> net;
    fixedForMatch = [&net](size_t i) { return net && i < AllFeatures().size() && !port::Netplay::OwnFeature(AllFeatures()[i]); };
    // (hosting from the in-game menu: the match waited for while the game is the player's own, offline; when someone
    // comes it becomes `net`, and after the match the player's game goes on alone, their features as they were)
    std::unique_ptr<port::Netplay> waitingHost;
    port::Netplay::Settings hostSettings;
    bool hostedFromMenu = false;
    std::vector<int> ownFeatures;
    std::string hostNote;
    uint64_t hostNoteUntil = 0;
    bool netOn = false, localIn = false, netLate = false;
    std::string netEnded;
    port::OnlineScreen netScreen;
    uint64_t tick = 0;
    auto next = std::chrono::steady_clock::now(); // (when the next frame is due)
    bool netCoinHeld = false;
    int netResetsSeen = 0; // (Netplay::Resets, as far as the chat has said)
    int netCoinFrames = 0;
    port::FnGame netGame;
    netGame.id = gameId;
    netGame.title = title;
    {
        // (what both sides must have the same of: the game's config, which names the set's files by their checksums, and the
        // board's state's layout)
        const char *cfg = BuiltInGameConfigText();
        uLong h = crc32(0, reinterpret_cast<const Bytef *>(cfg), static_cast<uInt>(strlen(cfg)));
        h = crc32(h, reinterpret_cast<const Bytef *>(stateHeader.data()), static_cast<uInt>(stateHeader.size()));
        netGame.build = static_cast<uint32_t>(h);
    }
    netGame.frameSeconds = std::chrono::duration<double>(Hw::kFrameTime).count();
    netGame.mostAhead = Hw::kNetMostAhead;
    netGame.features = &features;
    netGame.keep = [&](std::vector<uint8_t> &out) {
        out.clear();
        Archive ar(out, true);
        hw.BeforeSave();
        board->Serialize(ar);
        netScores = gadgets.Scores();
    };
    netGame.putBack = [&](const std::vector<uint8_t> &in) {
        std::vector<uint8_t> data(in);
        Archive ar(data, false);
        board->Serialize(ar);
        if (!ar.Ok()) {
            return false;
        }
        hw.AfterLoad();
        hw.ToolsLost();
        gadgets.PutScores(netScores);
        return true;
    };
    // (someone has come to a match hosted from the menu: it begins from the board's reset, as one hosted from the
    // launcher does)
    netGame.coming = [&]() {
        if (waitingHost) {
            fprintf(stderr, "online: someone joined: the match starts from the board's reset\n");
            endAttract();
            if (replayRun.playing) {
                replayStop(false); // (the match is made from the player's board and features, not the replay's)
            }
            ownFeatures = features;
            menu.Close();
            stop(false);
            speed = recomp::layout::kFull;
            menu.SetSpeed(recomp::layout::kFull);
            replaying = false;
            attempt.clear();
            saveScores();
            scoresOff = true;
            net = std::move(waitingHost); // (Netplay::Waiting goes on, as the match's)
            hostedFromMenu = true;
            setHostRow(false);
        }
        resetBoard();
    };
    // (Reset game, either player's, from Esc's question: both sides at the same frame, from the same board made anew and
    // run to the title as a match begins; Netplay::AskReset)
    netGame.reset = [&]() {
        resetBoard();
        bootUnseen(net.get());
        localIn = false;
    };
    struct {
        uint64_t ns = 0, count = 0;
    } boardTime; // (the board's frames run, the game's own, rollbacks and those ahead, and their time: Auto's measure)
    netGame.keepAt = [&](int which) { hw.NetKeep(which); };
    netGame.back = [&](int which) { hw.NetBack(which); };
    netGame.drop = [&](int which) { hw.NetDrop(which); };
    netGame.keepEarly = [&]() { hw.EarlyKeep(); };
    netGame.backEarly = [&]() { hw.EarlyBack(); };
    netGame.dropEarly = [&]() { hw.EarlyDrop(); };
    netGame.hash = [&]() {
        const uint64_t h = board->StateHash();
        return static_cast<uint32_t>(h ^ (h >> 32));
    };
    // A frame of the match: player 1's and 2's controls (their stick and buttons, Start and the coin), shown and heard
    // or run unseen and unheard (its sound dropped)
    netGame.step = [&](const uint16_t *players, bool shown) {
        // (autofire, each player's own, put in here on both sides alike by the board's frame: the controls sent are as
        // held, so the other side's guesses of them stay right; Netplay::TheirFeatures)
        const int me = net ? net->Local() : 0;
        static const std::vector<int> none;
        const std::vector<int> &theirs = net ? net->TheirFeatures() : none;
        const uint32_t forced[3] = {Autofire(players[0] & kBoardBits, board->frame, me == 0 ? features : theirs),
                                    Autofire(players[1] & kBoardBits, board->frame, me == 1 ? features : theirs),
                                    ((players[0] & port::kStartBit) ? kSysStart1 : 0u) | ((players[1] & port::kStartBit) ? kSysStart2 : 0u) |
                                        ((players[0] & port::kCoinBit) ? kSysCoin1 : 0u) | ((players[1] & port::kCoinBit) ? kSysCoin2 : 0u)};
        controls.forced = forced;
        controls.readThisFrame = false;
        beforeFrame();
        const uint64_t netBoardFrom = SDL_GetTicksNS();
        if (shown) {
            hw.BeforeFrame();
            board->RunFrame();
            netLate = hw.AfterFrame(false);
        } else {
            const size_t sound = hw.Sound().size();
            hw.NetFrame();
            hw.Sound().resize(sound);
        }
        boardTime.ns += SDL_GetTicksNS() - netBoardFrom;
        boardTime.count++;
        if (!controls.readThisFrame) {
            controls.Read();
        }
        if (ThisGame().afterFrame) {
            ThisGame().afterFrame(*board, features);
        }
        controls.forced = nullptr;
    };
    // This side's player's controls for the match: player 1's (keys and player 1's gamepad), whichever side it plays
    auto netControls = [&]() -> uint16_t {
        SDL_PumpEvents();
        static const bool none[SDL_SCANCODE_COUNT] = {};
        const bool *keys = netScreen.Typing() || netScreen.leaving ? none : SDL_GetKeyboardState(nullptr);
        uint32_t bits = port::BoundBits(table, bindings, 0, keys, controls.pads[0]) | controls.scripted[0];
        bits |= (controls.scriptedSystem & (kSysStart1 | kSysStart2)) ? port::kStartBit : 0;
        bits |= (controls.scriptedSystem & (kSysCoin1 | kSysCoin2)) ? port::kCoinBit : 0;
        const bool coin = (bits & port::kCoinBit) != 0;
        if (coin && !netCoinHeld) {
            netCoinFrames = 4; // (a coin is a pulse a few frames long)
        }
        netCoinHeld = coin;
        bits &= ~port::kCoinBit;
        if (netCoinFrames > 0) {
            netCoinFrames--;
            bits |= port::kCoinBit;
        }
        localIn = localIn || (bits & port::kStartBit);
        return static_cast<uint16_t>(bits & (0x3FFu | port::kRapidBit | port::kRapid2Bit));
    };
    FILE *netHashes = online.hashes.empty() ? nullptr : fopen(online.hashes.c_str(), "w");
    FILE *netLog = online.log.empty() ? nullptr : fopen(online.log.c_str(), "w");
    auto netBegin = [&](const port::Netplay::Settings &settings) {
        saveScores();
        scoresOff = true;
        net = std::make_unique<port::Netplay>(settings);
        net->hashFile = netHashes;
        net->controlsLog = netLog;
        std::string why;
        if (!net->Begin(netGame, why)) {
            netEnded = why;
            fprintf(stderr, "online: %s\n", why.c_str());
        }
        netOn = false;
    };
    if (online.wanted) {
        netBegin(online.net);
    }
    // The player's own name for the lobby: --net-name's, else the launcher's Online page's (its launcher.ini, beside
    // settings.ini or a folder up, in a collection)
    auto launcherName = [&]() -> std::string {
        if (!online.net.name.empty() || settingsPath.empty()) {
            return online.net.name;
        }
        namespace fs = std::filesystem;
        fs::path at = fs::path(settingsPath).parent_path();
        for (int up = 0; up < 3 && !at.empty(); up++, at = at.parent_path()) {
            std::error_code error;
            if (fs::exists(at / "launcher.ini", error)) {
                recomp::Ini prefs((at / "launcher.ini").string());
                prefs.load();
                if (!prefs.get("online", "name").empty()) {
                    return prefs.get("online", "name");
                }
            }
        }
        return "";
    };
    auto stopHosting = [&]() {
        waitingHost.reset(); // (the socket closed: the code stops working)
        setHostRow(false);
        fprintf(stderr, "online: stopped hosting\n");
    };
    auto startHosting = [&](const port::Netplay::Settings &settings) {
        waitingHost = std::make_unique<port::Netplay>(settings);
        waitingHost->hashFile = netHashes;
        waitingHost->controlsLog = netLog;
        std::string why;
        if (!waitingHost->Begin(netGame, why)) {
            waitingHost.reset();
            fprintf(stderr, "online: %s\n", why.c_str());
            hostNote = recomp::i18n::TrFormat("COULDN'T HOST: {}", {recomp::i18n::Tr(why)});
            hostNoteUntil = tick + 300;
            setHostRow(false);
            return;
        }
        hostSettings = settings;
        setHostRow(true);
    };
    // The menu's row: hosting begun (the game plays on), or stopped
    auto hostFromMenu = [&]() {
        if (waitingHost) {
            stopHosting();
            return;
        }
        endAttract(); // (the match's features are the player's own)
        if (net) {
            return; // (online already)
        }
        port::Netplay::Settings settings = online.net;
        settings.hosting = true;
        settings.solo = true;
        settings.address.clear();
        settings.name = launcherName();
        settings.listed = !settings.name.empty();
        settings.renewCode.clear();
        settings.renewSecret.clear();
        settings.invite.clear();
        settings.inviteName.clear();
        startHosting(settings);
        if (waitingHost) {
            fprintf(stderr, "online: hosting from the menu; playing alone until someone joins\n");
        }
    };
    // After a match hosted from the menu (or the wait for its player given up): the player's game alone again, as the
    // match left it, with their own features; still hosted with the same code if the other player left or dropped
    auto backToSolo = [&](bool stillHosting) {
        port::Netplay::Settings settings = hostSettings;
        if (net) {
            if (!net->code.empty()) {
                settings.renewCode = net->code.substr(0, 3) + net->code.substr(4);
                settings.renewSecret = net->Secret();
            }
            if (netOn && net->ended.empty()) {
                net->Leave();
                net->Report(true);
            }
        }
        net.reset(); // (the socket closed: the port is free for hosting again)
        netOn = false;
        netEnded.clear();
        netScreen.leaving = false;
        netGuest = false;
        if (scoresOff) {
            scoresOff = false;
            if (scores.Any()) {
                scores.PutOver(hw.ScoreRam(scoreBase), scoreBase); // (the player's own table again, not the match's)
            }
        }
        if (!ownFeatures.empty()) {
            features = ownFeatures;
            ownFeatures.clear();
        }
        hostedFromMenu = false;
        next = std::chrono::steady_clock::now();
        fprintf(stderr, "online: playing alone again%s\n", stillHosting ? ", still hosting" : "");
        if (stillHosting) {
            startHosting(settings);
        } else {
            setHostRow(false);
        }
    };
    // While no match is on (waiting, or after one has ended): the wait, the code, or why it ended, on black
    auto netWaitScreen = [&]() {
        int w = 0, h = 0;
        canvasSize(w, h);
        hud.Begin(w, h, menuTurnNow(), compactMenu());
        hud.Opacity(overlayOpacity());
        overlayFont();
        hud.Size(overlaySize());
        netScreen.Wait(hud, net.get(), netEnded, tick);
        hud.Changed();
        shown.assign(static_cast<size_t>(w) * h, 0xFF000000u);
        hud.Over(shown.data());
        show(shown, w, h);
    };

    // The board's picture made ready to show (read back, and turned with the tools' writing over it, where it is shown
    // by the CPU's way: wantPixels), and shown: by the frame's run, and again while stopped (pauseShown)
    bool shadeReading = false; // (the picture is on its way to the shader's thread: hw.StartShadeRead)
    std::vector<uint32_t> shadePicture(Hw::kWidth * Hw::kHeight); // (that thread's, between shading->Wait()s; `standing` too)
    struct ShadeDone {
        std::unique_ptr<port::Shading> &shading;
        ~ShadeDone() {
            if (shading) {
                shading->Wait(); // (the pictures it draws from go before it does)
            }
        }
    } shadeDone{shading};
    auto turnPicture = [&](bool wantPixels) {
        // (a shader with a thread of its own: the picture only asked for here, once the one before is shown, and waited
        // for there)
        shadeReading = shading && shading->Threaded() && useGpu && !wantPixels;
        if (shading) {
            shading->Wait();
        }
        if (shadeReading) {
            hw.StartShadeRead();
        } else if (wantPixels || shading) {
            readScreen(picture.data());
        }
        if (wantPixels) {
            if (hud.Any()) {
                // (with words over it, the picture is made their size, in the shape shown)
                turnedW = hud.width;
                turnedH = hud.height;
                TurnTo(picture.data(), turnNow(), turnedW, turnedH, turned);
                hud.Over(turned.data());
            } else {
                Turn(picture.data(), turnNow(), 1, turned, turnedW, turnedH);
            }
        }
    };
    auto presentPicture = [&]() {
        if (shading) {
            // Through the shader: the board's picture as it sends it, the shader's drawing then stood up (the lines
            // along the game's own, as on the cabinet's turned monitor); or (Scanline direction: Horizontal, or Auto on
            // a screen wider than tall) stood up first, so the lines run across the screen. The tools' writing over it, not through the shader
            const int turn = turnNow();
            touchLayer();
            shading->Wait();
            shading->keepLast = !windowShotNow.empty();
            // (Auto: across on a screen wider than tall, the cabinet's way on one shaped like the cabinet's)
            int ow = 0, oh = 0;
            SDL_GetWindowSizeInPixels(window, &ow, &oh);
            const int lines = features[linesAt];
            const bool across = lines == 2 || (lines == 1 && ow > oh); // (Vertical 0, Auto 1, Horizontal 2)
            const bool stand = across && turn;
            if (!shadeReading) {
                shadePicture = picture;
            }
            shading->ShowLater(
                [&, stand, turn, reading = shadeReading](int &w, int &h) -> const uint32_t * {
                    if (reading && !hw.EndShadeRead(shadePicture.data())) {
                        return nullptr;
                    }
                    if (stand) {
                        Turn(shadePicture.data(), turn, 1, standing, w, h);
                        return standing.data();
                    }
                    w = Hw::kWidth;
                    h = Hw::kHeight;
                    return shadePicture.data();
                },
                place(), stand ? 0 : turn / 90);
            shadeReading = false;
            if (!windowShotNow.empty()) {
                shadedShot();
            }
        } else if (useGpu) {
            touchLayer();
            hw.PresentScreen(turnNow(), place());
        } else {
            show(turned, turnedW, turnedH);
        }
    };
    auto presentRepeat = [&]() {
        if (shading) {
            shading->Repeat();
        } else if (useGpu) {
            hw.PresentScreen(turnNow(), place());
        } else if (renderer && texture) {
            const SDL_FRect to = place();
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_RenderTexture(renderer, texture, nullptr, &to);
            if (touchTexture) {
                SDL_RenderTexture(renderer, touchTexture, nullptr, nullptr);
            }
            SDL_RenderPresent(renderer);
        }
    };
    auto presentBlack = [&](bool sync) {
        if (shading) {
            shading->ShowBlack(sync);
        } else if (useGpu) {
            hw.gpu.PresentBlack();
        } else if (renderer) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_RenderPresent(renderer);
        }
    };
    FILE *pictures = pictureLog.empty() ? nullptr : fopen(pictureLog.c_str(), "w");
    FILE *inputs = inputLog.empty() ? nullptr : fopen(inputLog.c_str(), "w");
    FILE *states = stateLog.empty() ? nullptr : fopen(stateLog.c_str(), "w");
    const auto frameTime = Hw::kFrameTime;
    // (for pipelined BFI: the black subframes for the previous lit frame are presented right before the next lit frame,
    // so the game's CPU/GPU work runs during the lit refresh and the presenter/shader runs during the black refresh)
    bool bfiNeedBlack = false;
    // (the host's own time a frame, port/host_time.h: game.log a minute at a time, and the speed readout's second number)
    port::HostTime hostTime(std::chrono::duration<double, std::milli>(frameTime).count());
    double hostShown = 0;
    next = std::chrono::steady_clock::now();
    // The FPS counter (Display): frames handed to the screen, counted over the last half second (as Soulcalibur II's)
    const size_t fpsAt = FeatureIndex("fps_counter");
    const size_t vsyncAt = FeatureIndex("display_vsync");
    uint64_t fpsFrom = SDL_GetTicksNS();
    unsigned fpsFrames = 0;
    double fpsRate = 0;
    uint64_t lastShownAt = 0; // (the last frame handed to the screen at the board's pace, for the FPS gadget)
    // The open menu answers a finger itself, the touch controls on or off (with them off and no gamepad, it is the only
    // way back to them): a finger put down on it chooses the row under it, lifted where it went down does what a click
    // does there, and slid up or down moves through the rows a row at a time. A finger on one of the touch controls'
    // buttons is still theirs (Menu closes it, the first two choose and go back). What it chose is done in the loop,
    // not where the finger was read (which can be in the game's read of its controls)
    std::vector<recomp::Menu::Chosen> menuTaps;
    struct MenuFinger {
        SDL_FingerID id = 0;
        bool down = false, slid = false;
        float x0 = 0, y0 = 0, stepY = 0;
    } menuFinger;
    touch.before = [&](const SDL_Event &e, float windowX, float windowY) {
        const recomp::sdl::MenuPlace at = menuPlace();
        // (where the finger is in the menu's own picture, through its turn: a slide is up or down the menu as it stands)
        float x = 0, y = 0;
        at.ToMenu(windowX, windowY, x, y);
        auto tell = [&](recomp::MenuMouse what) {
            if (at.w > 0 && at.h > 0) {
                menuTaps.push_back(menu.Mouse(what, x, y));
            }
        };
        if (e.type == SDL_EVENT_FINGER_DOWN) {
            if (net || !menu.IsOpen() || touch.OnButton(windowX, windowY)) {
                return false;
            }
            menuFinger = {e.tfinger.fingerID, true, false, x, y, y};
            tell(recomp::MenuMouse::Move);
            return true;
        }
        if (!menuFinger.down || e.tfinger.fingerID != menuFinger.id) {
            return false;
        }
        if (e.type == SDL_EVENT_FINGER_MOTION) {
            // (a row's worth of sliding, about a twentieth of the menu's height, is a row)
            const float row = std::max(1.0f, at.height / 20.0f);
            menuFinger.slid = menuFinger.slid || std::hypot(x - menuFinger.x0, y - menuFinger.y0) > row * 0.5f;
            for (; menu.IsOpen() && menuFinger.slid && y - menuFinger.stepY <= -row; menuFinger.stepY -= row) {
                tell(recomp::MenuMouse::WheelDown);
            }
            for (; menu.IsOpen() && menuFinger.slid && y - menuFinger.stepY >= row; menuFinger.stepY += row) {
                tell(recomp::MenuMouse::WheelUp);
            }
            return true;
        }
        menuFinger.down = false;
        if (e.type == SDL_EVENT_FINGER_UP && !menuFinger.slid && menu.IsOpen()) {
            tell(recomp::MenuMouse::Click);
        }
        return true;
    };
    const bool aheadKeep = !getenv("SPELUNK_NO_AHEAD_KEEP");
    // ---- Run-ahead's Auto (port/auto_ahead.h): the frames ahead as this machine keeps up, from 0 to 2, chosen at
    // each frame's end for the frames from the next on. SPELUNK_AHEAD_LOG=1: each change said, with why;
    // SPELUNK_AHEAD_FORCE_CYCLE=N (a check's): the level 0, 2, 1, 0, 1, 2 by turns, changed every N frames, whatever
    // the time
    spelunk::AutoAhead autoAhead(std::chrono::duration<double, std::milli>(Hw::kFrameTime).count());
    bool autoWas = false;
    const int aheadCycle = getenv("SPELUNK_AHEAD_FORCE_CYCLE") ? atoi(getenv("SPELUNK_AHEAD_FORCE_CYCLE")) : 0;
    const bool aheadLog = getenv("SPELUNK_AHEAD_LOG") != nullptr;
    uint64_t boardNsTop = 0, boardNsSeen = 0, boardCountSeen = 0;
    const size_t earlyFrameAt = FeatureIndex(ToolkitFeature::EarlyFrame);
    auto earlyFrameOn = [&]() { return earlyFrameAt < features.size() && features[earlyFrameAt] != 0; };
    auto hideable = [&]() { return lag.game > 0 ? lag.game - 1 : -1; };
    // (the frames ahead as set: the setting's, or Auto's level, capped at what can be hidden)
    auto aheadSet = [&]() {
        const int set = features[FeatureIndex(ToolkitFeature::RunAhead)];
        return spelunk::AheadFrames(set, autoAhead.Level(), hideable());
    };
    struct Early {
        bool started = false, pending = false;
        uint64_t before = 0, read = 0;
        uint32_t readPads[3] = {};
        uint16_t netRead = 0;
        size_t attemptSize = 0, replaySize = 0;
        uint64_t frames = 0, agains = 0;
        uint64_t aheadNs = 0; // (how long before its turn the frame being run was started)
    } early;
    auto earlySettle = [&]() {
        if (early.pending) {
            early.pending = false;
            hw.EarlyDrop();
        }
        if (net) {
            net->SendHeld();
        }
    };
    auto anyAutofire = [&]() {
        const auto &all = AllFeatures();
        for (size_t i = 0; i < features.size() && i < all.size(); i++) {
            if (features[i] != 0 && all[i].name.rfind("autofire_", 0) == 0) {
                return true;
            }
        }
        return false;
    };
    auto earlyMay = [&]() {
        return !checkVideo && !paused && !menu.IsOpen() && speed == recomp::layout::kFull && !booting &&
               !(ThisGame().unseen && ThisGame().unseen(*board, features) >= 0) &&
               !replaying && !replayRun.playing && !rollbackTest && !attract &&
               !(controls.touch && controls.touch->Shown()) && !anyAutofire();
    };
    // (the scripted controls, --press and --system, as they are at frame `f`: checks)
    auto scriptAt = [&](uint64_t f) {
        controls.scripted[0] = controls.scripted[1] = controls.scriptedSystem = 0;
        for (const Held &h : held) {
            if (f >= h.from && f < h.from + h.count) {
                (h.player < 0 ? controls.scriptedSystem : controls.scripted[h.player]) |= h.bits;
            }
        }
    };
    // (whether the board may run on kept: run-ahead 1 or 2 and nothing else wanting the game's own frames, or the board)
    auto aheadKeepable = [&]() {
        const bool toolsOn = features[FeatureIndex(ToolkitFeature::PracticePoint)] || features[FeatureIndex(ToolkitFeature::Rewind)] ||
                             features[FeatureIndex(ToolkitFeature::FastForward)];
        return aheadKeep && (aheadSet() == 1 || aheadSet() == 2) && !earlyFrameOn() && !checkVideo && !paused && !menu.IsOpen() &&
               speed == recomp::layout::kFull && !toolsOn && !lag.look && !rollbackTest && !replaying && !net && !waitingHost &&
               !replayWanted && !replayRun.recording && !replayRun.playing &&
               !attract && !booting && !(ThisGame().unseen && ThisGame().unseen(*board, features) >= 0);
    };
    // (one frame ahead run as the game's own would be, kept before it is run: aheadKept)
    double aheadFrameNs = 0; // (a frame ahead's time, as run lately: whether there is time for them before the frame)
    auto aheadRun = [&](const uint32_t held[3]) {
        const auto from = std::chrono::steady_clock::now();
        AheadKept::Frame f;
        f.place = aheadKept.frames.empty() ? 0 : 1 - aheadKept.frames.back().place;
        std::copy(held, held + 3, f.held);
        hw.NetKeep(f.place);
        uint32_t given[3] = {held[0], held[1], held[2]};
        controls.forced = given;
        controls.forcedAutofire = true;
        controls.readThisFrame = false;
        beforeFrame();
        const size_t soundBefore = hw.Sound().size();
        hw.BeforeFrame();
        board->RunFrame();
        f.late = hw.AfterFrame(false);
        if (states) {
            f.frame = board->frame;
            f.hash = board->StateHash();
        }
        if (!controls.readThisFrame) {
            controls.Read();
        }
        if (ThisGame().afterFrame) {
            ThisGame().afterFrame(*board, features);
        }
        f.scored = port::Gadgets::ReadScores(ThisGame(), *board);
        f.seen = ghosts.Look(*board);
        controls.forced = nullptr;
        controls.forcedAutofire = false;
        f.sound.assign(hw.Sound().begin() + static_cast<std::ptrdiff_t>(soundBefore), hw.Sound().end());
        hw.Sound().resize(soundBefore);
        aheadKept.frames.push_back(std::move(f));
        const double ns = static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - from).count());
        aheadFrameNs = aheadFrameNs == 0 ? ns : std::max(ns, aheadFrameNs * 0.9 + ns * 0.1); // (a busy frame counts at once)
        boardTime.ns += static_cast<uint64_t>(ns);
        boardTime.count++;
    };
    // ---- Run-ahead's frames run again early (SPELUNK_NO_AHEAD_EARLY=1: never): in the wait for the next frame, the
    // controls are looked at every half millisecond; when they are no longer those the frames ahead were run with, and
    // there is time before the frame to run them all again, the board is put back and they are run again with the
    // controls as they are now, as the next frame would have to. At that frame, if the controls are still those, its
    // frame is taken as kept and only the one frame more is run: a change of the stick costs one frame's work at the
    // frame, not run-ahead's frames and one more. The same frames, picture and sound: they are what the next frame
    // would run with those controls, and are run again there as ever if the controls have changed once more
    const bool aheadEarlyOn = !getenv("SPELUNK_NO_AHEAD_EARLY");
    // (SPELUNK_AHEAD_EARLY_LATE=1, a check's: the controls looked at only in the wait's last millisecond, and the frames
    // run again there whatever the time: nearly every early run goes past the frame's time)
    const bool aheadEarlyLateTest = getenv("SPELUNK_AHEAD_EARLY_LATE") != nullptr;
    uint64_t aheadEarly = 0, aheadEarlyLate = 0;
    uint64_t aheadPastNs = 0; // (an early run's time past the frame's: the frame's own time, as the port's)
    auto waitAhead = [&](std::chrono::steady_clock::time_point until) {
        const int ahead = aheadSet();
        const auto slice = std::chrono::microseconds(500);
        for (;;) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= until) {
                return;
            }
            if (aheadEarlyOn && !aheadKept.frames.empty() && static_cast<int>(aheadKept.frames.size()) == ahead &&
                (!aheadEarlyLateTest || now + std::chrono::milliseconds(1) >= until)) {
                scriptAt(frameCount);
                uint32_t held[3] = {};
                if (controls.Sample(held) && aheadKeepable() && !std::equal(held, held + 3, aheadKept.frames.front().held)) {
                    // (time for them all, or for all but one: one frame's work past the frame's time still saves the
                    // rest of what the frame would run, and the frame waits for it: counted in its time)
                    const auto need = std::chrono::nanoseconds(static_cast<int64_t>(aheadFrameNs * (ahead * 1.25 - 1)));
                    if (aheadFrameNs > 0 && (now + need < until || aheadEarlyLateTest)) {
                        hw.NetBack(aheadKept.frames.front().place);
                        for (const AheadKept::Frame &f : aheadKept.frames) {
                            hw.NetDrop(f.place);
                        }
                        aheadKept.frames.clear();
                        for (int i = 0; i < ahead; i++) {
                            aheadRun(held);
                        }
                        aheadEarly++;
                        const auto done = std::chrono::steady_clock::now();
                        if (done > until) {
                            aheadEarlyLate++;
                            aheadPastNs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(done - until).count());
                        }
                        continue;
                    }
                }
            }
            const auto to = std::min(until, std::chrono::steady_clock::now() + slice);
            if (awake::Mode() >= 2 || (awake::Mode() == 1 && to > until - std::chrono::milliseconds(3))) {
                awake::SpinWhile([&]() { return std::chrono::steady_clock::now() >= to; });
            } else {
                std::this_thread::sleep_until(to);
            }
        }
    };
    // The CRT picture (the menu's command: recomp-common's crt_picture.h): a test grid in place of the game, which doesn't
    // run meanwhile; the player's presses its own
    recomp::sdl::CrtPictureAdjust crtPicture;
    std::vector<uint32_t> crtGrid;
    auto crtPress = [&](recomp::sdl::CrtAction action) {
        using Result = recomp::sdl::CrtPictureAdjust::Result;
        const Result result = crtPicture.Press(action, SDL_GetTicksNS());
        if (result == Result::Kept) {
            recomp::sdl::SaveCrtGeometry(crtPicture.Now());
            if (crtPicture.Applied() != crtPicture.Now()) {
                arcade.SetGeometry(crtPicture.Now());
            }
        } else if (result == Result::Cancelled && crtPicture.Applied() != crtPicture.Was()) {
            arcade.SetGeometry(crtPicture.Was());
        }
        if (result != Result::Open) {
            next = std::chrono::steady_clock::now();
            arcade.Menu(); // (its time not the game's)
        }
    };
    // (an event of the CRT picture's: true where it took it)
    auto crtEvent = [&](const SDL_Event &ev) {
        using recomp::sdl::CrtAction;
        if (ev.type == SDL_EVENT_KEY_DOWN) {
            switch (ev.key.scancode) {
            case SDL_SCANCODE_LEFT: crtPress(CrtAction::Left); break;
            case SDL_SCANCODE_RIGHT: crtPress(CrtAction::Right); break;
            case SDL_SCANCODE_UP: crtPress(CrtAction::Up); break;
            case SDL_SCANCODE_DOWN: crtPress(CrtAction::Down); break;
            case SDL_SCANCODE_Q: crtPress(CrtAction::Narrower); break;
            case SDL_SCANCODE_E: crtPress(CrtAction::Wider); break;
            case SDL_SCANCODE_DELETE: case SDL_SCANCODE_BACKSPACE: crtPress(CrtAction::Reset); break;
            case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: if (!ev.key.repeat) crtPress(CrtAction::Keep); break;
            case SDL_SCANCODE_ESCAPE: if (!ev.key.repeat) crtPress(CrtAction::Cancel); break;
            default: break;
            }
            return true;
        }
        if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
            switch (ev.gbutton.button) {
            case SDL_GAMEPAD_BUTTON_DPAD_LEFT: crtPress(CrtAction::Left); break;
            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: crtPress(CrtAction::Right); break;
            case SDL_GAMEPAD_BUTTON_DPAD_UP: crtPress(CrtAction::Up); break;
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN: crtPress(CrtAction::Down); break;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: crtPress(CrtAction::Narrower); break;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: crtPress(CrtAction::Wider); break;
            case SDL_GAMEPAD_BUTTON_WEST: crtPress(CrtAction::Reset); break;
            case SDL_GAMEPAD_BUTTON_SOUTH: crtPress(CrtAction::Keep); break;
            case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_BACK: crtPress(CrtAction::Cancel); break;
            default: break;
            }
            return true;
        }
        return ev.type == SDL_EVENT_KEY_UP || ev.type == SDL_EVENT_GAMEPAD_BUTTON_UP || ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION ||
               ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP || ev.type == SDL_EVENT_TEXT_INPUT;
    };
    recomp::QuitPress quitPress; // (Quit to launcher: true once as its key or button goes down)
    recomp::QuitPress menuPress; // (Open the menu, the same way: the player's own key or button for it)
    // Set up buttons (recomp-common's button_panel.h; the Controls page's command): the panel over the picture, the menu
    // open beneath; drawn each frame (what is held lights up, the button asked for blinks)
    recomp::sdl::ButtonSetup buttonSetup;
    auto drawSetup = [&]() {
        if (menuTurnNow() != menuTurn) {
            standMenu();
        }
        if (!menuTurn) {
            shown = frozen;
            buttonSetup.Draw(shown.data(), frozenW, frozenH, SDL_GetTicks(), compactMenu());
            return;
        }
        menuOwn = menuUnder;
        buttonSetup.Draw(menuOwn.data(), menuW, menuH, SDL_GetTicks(), compactMenu());
        shown.resize(frozen.size());
        recomp::turn::TurnPixels(menuOwn.data(), menuW, menuH, menuTurn, shown.data());
    };
    // The steps: the stick's four ways, the game's buttons (as many as game.cfg's `buttons` names, by those
    // names; the board's four without them), Start, and the coin, each by its place in the table
    auto buttonSetupSteps = [&]() {
        const auto at = [&](const char *name) {
            for (int i = 0; i < table.table.count; i++) {
                if (!strcmp(table.table.actions[i].name, name)) {
                    return i;
                }
            }
            return -1;
        };
        const std::string named = config.count("buttons") ? config["buttons"] : "";
        const int count = named.empty() ? port::kButtons
                                        : std::min<int>(port::kButtons, static_cast<int>(std::count(named.begin(), named.end(), '|')) + 1);
        std::vector<std::string> names, labels;
        std::vector<int> buttons;
        for (int b = 0; b < count; b++) {
            const int action = at(port::kBoundActions[port::kFirstButton + b].name);
            const std::string name = action >= 0 ? table.table.actions[action].title : "";
            // (on the key, in capitals: a word of up to five letters whole, a longer one's first four, two words or more
            // their first letters as a fighting game's LP and MP: Full auto FA, Guard barrier GB; Button C as C)
            std::string label;
            if (name.compare(0, 7, "Button ") == 0) {
                label = name.substr(7);
            } else if (name.find(' ') == std::string::npos) {
                label = name.size() <= 5 ? name : name.substr(0, 4);
            } else {
                for (size_t w = 0; w < name.size(); w = name.find(' ', w) == std::string::npos ? name.size() : name.find(' ', w) + 1) {
                    label += name[w];
                }
            }
            for (char &c : label) {
                c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
            }
            names.push_back(name);
            labels.push_back(label);
            buttons.push_back(action);
        }
        const int directions[4] = {at("up"), at("down"), at("left"), at("right")};
        return std::make_pair(recomp::sdl::SixButtonSteps(names, labels, directions, buttons, at("start"), at("coin")), count);
    };
    // (whose a gamepad is: the players' own; a check's made-up one is the first player's)
    constexpr SDL_JoystickID kTestPad = 4242;
    auto setupPlayerOf = [&](SDL_JoystickID id) {
        for (int p = 0; p < 2; p++) {
            if (controls.pads[p] && SDL_GetGamepadID(controls.pads[p]) == id) {
                return p;
            }
        }
        return !setupTests.empty() && id == kTestPad ? 0 : -1;
    };
    auto startButtonSetup = [&]() {
        auto [steps, count] = buttonSetupSteps();
        buttonSetup.Start(
            std::move(steps), 2, setupPlayerOf,
            [&](int player, bool gamepad, int action) {
                return gamepad ? recomp::sdl::PanelInput{bindings.pad[player][action].button, bindings.pad[player][action].axis, SDL_SCANCODE_UNKNOWN}
                               : recomp::sdl::PanelInput{-1, -1, bindings.key[player][action]};
            },
            // (up to three in one row, as on the cabinet's panel; a fourth under the first, as on a Japanese cabinet's two
            // rows of three, so that the keys keep the width for their names)
            count <= 3 ? recomp::sdl::PanelLayout{std::max(count, 1), 1} : recomp::sdl::PanelLayout{});
    };
    // (an event while it is open: true where it took it. What it sets goes into the bindings at once and into settings.ini,
    // as the launcher's Controllers page keeps it)
    auto buttonSetupEvent = [&](const SDL_Event &ev) {
        switch (ev.type) {
        case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: case SDL_EVENT_TEXT_INPUT:
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP: case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        case SDL_EVENT_MOUSE_MOTION: case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_MOUSE_WHEEL:
            break;
        default:
            return false; // (a window's, a gamepad coming or going, quitting: as always)
        }
        const recomp::sdl::MenuPlace where = menuPlace();
        const recomp::sdl::ButtonSetup::Result result = buttonSetup.Event(ev, window, &where);
        if (result == recomp::sdl::ButtonSetup::Result::Done) {
            const bool gamepad = buttonSetup.Gamepad();
            const auto changed = recomp::sdl::ApplyButtonSetup(bindings, table.table, buttonSetup.Player(), gamepad, buttonSetup.Given());
            if (!changed.empty() && !settingsPath.empty()) {
                recomp::Ini file(settingsPath);
                file.load();
                for (const auto &[player, action] : changed) {
                    file.set(recomp::BindingSection(gamepad, player), table.table.actions[action].name,
                             gamepad ? recomp::PadText(bindings.pad[player][action]) : recomp::KeyText(bindings.key[player][action]));
                }
                file.save();
            }
            menu.Note(changed.empty() ? "Your buttons are as they were." : "Your buttons are set.");
        }
        return true;
    };
    recomp::StatePresses statePresses; // (Save state, Load state, the slot before and after: the player's keys or buttons)
    // (one of those, or F5, F9, F6 and F7: as the menu's rows, and a word on the picture of the slot it was)
    auto stateKey = [&](unsigned press) {
        if (!menuConfigured) {
            ownMenuRow();
            shaderSettingsRows();
            menu.Configure(menuConfig); // (the menu's slot words need its slotInfo, before it is first opened)
            menuConfigured = true;
        }
        auto upper = [](std::string words) { // (the picture's writing has capitals alone)
            for (char &c : words) {
                c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
            }
            return words;
        };
        const int slot = menu.Slot();
        if (press & recomp::kStateSave) {
            saveState(slot);
            menu.ForgetSlots();
            say(recomp::i18n::TrFormat("STATE SAVED  SLOT {}", {std::to_string(slot)}));
        } else if (press & recomp::kStateLoad) {
            say(recomp::i18n::TrFormat(loadState(slot) ? "STATE LOADED  SLOT {}" : "NO STATE IN SLOT {}", {std::to_string(slot)}));
        } else if (press & (recomp::kStateSlotPrev | recomp::kStateSlotNext)) {
            menu.SetSlot(slot + (press & recomp::kStateSlotNext ? 1 : -1));
            say(upper(menu.SlotLine(menu.Slot())));
        }
    };
    // (the states written since the last look: what the menu says of their slots read again, and one that could not be
    // written, a full disk's, said)
    auto stateResults = [&]() {
        for (const port::StateSaver::Result &result : stateSaver.Results()) {
            menu.ForgetSlots();
            if (!result.saved) {
                stateScores.erase(result.slot);
                say("STATE NOT SAVED");
                if (menu.IsOpen()) {
                    menu.Note("The state could not be saved.");
                }
            }
        }
    };
    // The mouse pointer hidden while it is still (recomp-common's idle_cursor.h), kept while something takes the mouse
    recomp::sdl::IdleMouse idleMouse;
    // The countdown over the held picture, for the menu's and rewind's: draws it, shows it and waits a frame's time, the
    // game's own clock started over (this time is not the game's)
    auto showResuming = [&](uint64_t left) {
        touch.Read(false); // (a tap in the countdown is over with it, as it would be in play)
        lag.pressedAt = 0; // (a press in it waits for the game, not for the port)
        int w = 0, h = 0;
        canvasSize(w, h);
        hud.Begin(w, h, menuTurnNow(), compactMenu());
        hud.Opacity(overlayOpacity());
        overlayFont();
        hud.Size(overlaySize());
        hud.Text(0.5f, 0.45f, 0, recomp::i18n::TrFormat("RESUMING IN {}", {std::to_string(left)}), 0xFFB469FFu); // (pink: red in the low byte)
        hud.Changed();
        showWords(true, true);
        turnPicture(!useGpu && !shading);
        presentPicture();
        SDL_Delay(16);
        next = std::chrono::steady_clock::now();
        arcade.Menu(); // (held: as the menu's time)
    };
    // The GPU's device lost (GpuBase::DeviceLost: the driver was reset): the picture's way into the window let go of, the
    // renderer set up again on a new device and given what the board holds, and the window made again; the game itself
    // has not noticed. Lost twice, or with no device to be had: the Software renderer for the rest of this run, so a GPU
    // that cannot do the work does not stop the game again and again. (Before a frame only, as followShader)
    int gpuLosses = 0;
    bool overlayLost = false; // (the tools' writing to be given to the new renderer)
    auto recoverGpu = [&]() {
        gpuLosses++;
        closePresenter();
        hw.gpu.Shutdown();
        bool back = false;
        // (a driver just reset can take a moment to give a device again)
        for (int i = 0; i < 10 && gpuLosses < 2 && !back; i++) {
            SDL_Delay(i ? 200 : 0);
            back = hw.Init(nullptr, false, checkVideo);
        }
        if (!back) {
            hw.Init(nullptr, true, checkVideo);
        }
        useGpu = back;
        hw.Attach();
        hw.MakeTools();
        overlayLost = true;
        lag.look = 0; // (a look under way: let go)
        if (!remakeWindow(!preset.empty()) || !openPresenter()) {
            fprintf(stderr, "SDL: %s\n", SDL_GetError());
            running = false;
        }
        fprintf(stderr, "gpu: lost by frame %llu; going on with %s\n", static_cast<unsigned long long>(frameCount),
                back ? "a new device" : "the Software renderer");
        say(back ? "GRAPHICS DRIVER RESET" : "GRAPHICS DRIVER RESET: SOFTWARE RENDERER");
        noteFrames = 300;
        next = std::chrono::steady_clock::now();
    };
    // (checks: SPELUNKOMP_TEST_GPU_LOST_AT_FRAME=N or N,M: the device lost, as far as the port can tell, after those frames)
    std::vector<uint64_t> loseGpuAt;
    if (const char *v = getenv("SPELUNKOMP_TEST_GPU_LOST_AT_FRAME")) {
        for (const char *p = v; *p;) {
            char *end = nullptr;
            loseGpuAt.push_back(strtoull(p, &end, 10));
            p = *end == ',' ? end + 1 : end + strlen(end);
        }
    }
    while (running) {
        idleMouse.Frame(menu.IsOpen() || buttonSetup.IsOpen() || crtPicture.IsOpen() || netScreen.leaving || netScreen.Typing());
        const uint64_t workFrom = SDL_GetTicksNS() - aheadPastNs; // (with an early run's time past the frame's)
        aheadPastNs = 0;
        // (Processor between frames, port/keep_awake.h: Full (0), Light (1), Off (2); Light is Full with run-ahead's 2
        // frames or more, and with Auto, whatever its level: its measure is the machine at its speed, port/auto_ahead.h)
        {
            static const size_t keepAwakeAt = FeatureIndex(std::string("keep_awake"));
            const int chosen = keepAwakeAt < features.size() ? features[keepAwakeAt] : 0;
            const int runAhead = features[FeatureIndex(ToolkitFeature::RunAhead)];
            awake::Use(chosen == 2 ? 0 : chosen == 0 || (net == nullptr && (spelunk::RunAheadFrames(runAhead) >= 2 || runAhead == spelunk::kRunAheadAuto)) ? 2 : 1);
        }
        boardNsTop = boardTime.ns; // (the board's frames run in this frame's time: Auto's)
        // (run-ahead's kept frame: taken as the game's next, or the board put back, before anything else of the loop
        // can touch the board)
        if (!aheadKept.frames.empty()) {
            scriptAt(frameCount);
            uint32_t now[3] = {};
            const bool quiet = controls.Sample(now);
            AheadKept::Frame &first = aheadKept.frames.front();
            if (quiet && aheadKeepable() && std::equal(now, now + 3, first.held)) {
                hw.NetDrop(first.place); // (the game's own frame is now the one after it)
                aheadKept.took = std::move(first);
                aheadKept.frames.pop_front();
                aheadKept.taken = true;
                aheadKept.kept++;
            } else {
                hw.NetBack(first.place); // (the game's own frame, as it was before the first frame ahead)
                for (const AheadKept::Frame &f : aheadKept.frames) {
                    hw.NetDrop(f.place);
                }
                aheadKept.frames.clear();
                aheadKept.again++;
            }
        }
        // (another preset chosen in the open menu: its Shader settings rows, now that the menu has done with the choice)
        if (shaderRowsStale && menu.IsOpen()) {
            shaderSettingsRows();
            menu.Configure(menuConfig);
        }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (preview) {
                running = running && e.type != SDL_EVENT_QUIT; // (a preview takes no keys or buttons: they are the launcher's)
                continue;
            }
            idleMouse.Event(e);
            if (net && e.type != SDL_EVENT_QUIT && e.type != SDL_EVENT_GAMEPAD_ADDED && e.type != SDL_EVENT_GAMEPAD_REMOVED &&
                e.type != SDL_EVENT_JOYSTICK_ADDED) {
                // (online: the chat and Esc's "Leave the match?" in a match; Esc gives up the wait, or closes after it)
                if (netOn) {
                    bool leave = false;
                    netScreen.Event(e, *net, window, tick, leave);
                    if (netScreen.resetAsked) {
                        netScreen.resetAsked = false;
                        net->AskReset();
                    }
                    if (leave && hostedFromMenu) {
                        backToSolo(false); // (a match hosted from the menu: the player's game goes on alone)
                    } else if (leave) {
                        running = false;
                    }
                } else if ((e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) ||
                           (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST)) {
                    if (hostedFromMenu) {
                        backToSolo(false);
                    } else {
                        running = false;
                    }
                }
                continue;
            }
            if (buttonSetup.IsOpen() && buttonSetupEvent(e)) {
                continue; // (Set up buttons: every key and gamepad event its own until it closes)
            }
            if (touch.Event(e)) {
                continue; // (a finger: the touch controls')
            }
            if (crtPicture.IsOpen() && crtEvent(e)) {
                continue;
            }
            // Hotkeys: while the menu asks for one (H or Y on an option's row) the key or button pressed is the answer, any
            // but those that play the game or this program's own; in the game (not online: the match decides its options)
            // a hotkey steps its option, as a change in the menu does (the Shader, the Screen follow at this frame's end)
            if (menu.IsOpen() && menu.Listening() >= 0) {
                bool changed = false;
                const bool answered = recomp::sdl::HotkeyListen(e, menu, hotkeys, hotkeyIds, hotkeyTaken, changed);
                if (changed && !settingsPath.empty()) {
                    recomp::Ini ini(settingsPath);
                    ini.load();
                    ini.set("menu", "hotkeys", hotkeys.Save());
                    ini.save();
                }
                if (answered) {
                    continue;
                }
            } else if (kHotkeys && !menu.IsOpen() && !net && hotkeys.Any() && !hotkeys.Find(recomp::sdl::HotkeyOf(e)).empty()) {
                if (!menuConfigured) {
                    ownMenuRow();
                    shaderSettingsRows();
                    menu.Configure(menuConfig); // (the menu's options, for Step, before it is first opened)
                    menuConfigured = true;
                }
                std::string said = recomp::sdl::HotkeyPress(e, menu, hotkeys, hotkeyIds);
                if (!said.empty()) {
                    for (char &c : said) {
                        c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
                    }
                    fprintf(stderr, "hotkey: %s\n", said.c_str());
                    say(said);
                    continue;
                }
            }
            recomp::Menu::Chosen clicked;
            if (e.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (menu.IsOpen() && recomp::sdl::MouseEvent(e, window, menuPlace(), menu, clicked)) {
                handleChosen(clicked); // (the mouse over the menu: the menu's picture shown into place())
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !menu.IsOpen() && recomp::sdl::EscQuits(e.key.scancode)) {
                running = false; // (started from the launcher's Big Picture: Esc goes back to it)
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && recomp::sdl::MenuKey(e.key.scancode, tabFree)) {
                toggleMenu();
            } else if (e.type == SDL_EVENT_KEY_DOWN && menu.IsOpen()) {
                // (the menu's buttons are asked as held, below)
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat &&
                       (e.key.scancode == SDL_SCANCODE_F11 || (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT)))) {
                if (shading) {
                    shading->Wait();
                }
                goFullScreen(window, !isFullScreen(window));
            } else if (e.type == SDL_EVENT_KEY_DOWN && keyBound(e.key.scancode)) {
                // (a key the player has given to the game does only that)
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_P) {
                stop(!paused);
            } else if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_O) {
                if (paused) {
                    steps++; // (held: frame after frame)
                } else {
                    stop(true);
                }
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F5) {
                stateKey(recomp::kStateSave);
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F9) {
                stateKey(recomp::kStateLoad);
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F8) {
                replayAsk(e.key.mod & SDL_KMOD_SHIFT ? 2 : 1); // (F8: Record replay or its end; Shift+F8: Play replay)
            } else if (e.type == SDL_EVENT_KEY_DOWN && (e.key.scancode == SDL_SCANCODE_F6 || e.key.scancode == SDL_SCANCODE_F7)) {
                stateKey(e.key.scancode == SDL_SCANCODE_F7 ? recomp::kStateSlotNext : recomp::kStateSlotPrev);
            } else if (e.type == SDL_EVENT_KEY_DOWN && (e.key.scancode == SDL_SCANCODE_MINUS || e.key.scancode == SDL_SCANCODE_EQUALS)) {
                // (slower, faster: the menu's Speed row's speeds)
                const int now = menu.Speed() < 0 ? recomp::layout::kFull : menu.Speed();
                menu.SetSpeed(std::clamp(now + (e.key.scancode == SDL_SCANCODE_EQUALS ? 1 : -1), 0, recomp::layout::kSpeedCount - 1));
                speed = menu.Speed() < 0 ? recomp::layout::kFull : menu.Speed();
                say(std::string("SPEED ") + recomp::layout::SpeedOf(speed).name);
            } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F12) {
                if (e.key.mod & SDL_KMOD_SHIFT) {
                    saveScene(); // (Shift+F12: the scene export's Save scene)
                } else if (e.key.mod & SDL_KMOD_CTRL) {
                    sceneClip(); // (Ctrl+F12: Record clip, or its end)
                } else {
                    screenshot();
                }
            } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                if (recomp::sdl::MenuButton(static_cast<SDL_GamepadButton>(e.gbutton.button))) {
                    toggleMenu();
                }
            } else if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
                seatPad(e.gdevice.which);
            } else if (e.type == SDL_EVENT_JOYSTICK_ADDED) {
                // (one SDL has no mapping for, given a generic one: a gamepad from now on, SDL may not say so itself)
                if (recomp::MapUnknownJoystick(e.jdevice.which) || SDL_IsGamepad(e.jdevice.which)) {
                    seatPad(e.jdevice.which);
                }
            } else if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
                for (auto &p : seats) {
                    if (p && SDL_GetGamepadID(p) == e.gdevice.which) {
                        SDL_CloseGamepad(p);
                        p = nullptr;
                    }
                }
                seated();
            }
            if (((e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) && !menu.IsOpen() && !lag.pressedAt &&
                lagOn()) {
                lag.pressedAt = e.common.timestamp; // (the input lag readout: the port's part)
            }
        }
        // (the menu's taps, taken with the fingers: menuFinger)
        for (const recomp::Menu::Chosen &chosen : menuTaps) {
            handleChosen(chosen);
        }
        menuTaps.clear();
        // Quit to launcher, a key or button of the Controllers page's (nothing until one is chosen): quits as the menu's
        // Quit game does (not while the menu asks for a hotkey: that press is the answer)
        {
            int keyCount = 0;
            const bool *quitKeys = SDL_GetKeyboardState(&keyCount);
            if (quitPress.Step(!(menu.IsOpen() && menu.Listening() >= 0) && !buttonSetup.IsOpen() &&
                               recomp::QuitHeld(bindings, table.table, quitKeys, keyCount, controls.pads))) {
                keepPicture();
                running = false;
            }
            // (Open the menu, a key or button of the Controllers page's too: opens and closes it as Esc does)
            if (menuPress.Step(!(menu.IsOpen() && menu.Listening() >= 0) && !buttonSetup.IsOpen() &&
                               recomp::MenuActionHeld(bindings, table.table, quitKeys, keyCount, controls.pads))) {
                toggleMenu();
            }
            // (Save state, Load state, the slot before and after: alone, not online nor with the menu open)
            const unsigned statePress = statePresses.Step(bindings, table.table, quitKeys, keyCount, controls.pads);
            if (statePress && !net && !menu.IsOpen()) {
                stateKey(statePress);
            }
            stateResults();
        }
        // (what the game's buttons are before the menu's are asked: a press that closes it is not among the last frame's)
        const uint32_t heldBefore[2] = {menu.IsOpen() ? controls.HostBits(0) : 0u, menu.IsOpen() ? controls.HostBits(1) : 0u};
        // The menu's buttons (not in an online match's screens, which have the events above): Start and Select together
        // open it and close it; in it, what is newly pressed, and the arrows again and again while held
        if (!net) {
            // (the touch controls' Menu opens it, and closes it)
            if (buttonSetup.IsOpen()) {
                menuRepeat.Step(menuHeld()); // (the panel has its own buttons: the menu's are not asked, nor its chord)
            } else if (touch.TakeMenuPress()) {
                toggleMenu();
            } else if (chord.Step(controls.pads, 2)) {
                toggleMenu();
            } else if (menu.IsOpen() && !chord.held) {
                if (const unsigned pressed = menuRepeat.Step(menuHeld())) {
                    handleChosen(menu.Buttons(pressed));
                }
            }
        } else if (netOn && !netScreen.Typing() && chord.Step(controls.pads, 2)) {
            // (in a match, Start and Select together ask "Leave the match?" as Esc does, and take it back: a gamepad whose
            // Guide Steam has, with no other menu button, can still leave)
            netScreen.leaving = !netScreen.leaving;
        }
        if (useGpu && hw.gpu.DeviceLost()) {
            recoverGpu();
        }
        followShader();
        if (!shaderProblem.empty()) {
            // (a preset that couldn't be drawn: why, over the picture for ten seconds, and in the menu if it is open)
            say(shaderProblem);
            noteFrames = 600;
            if (menu.IsOpen()) {
                menu.Note(shaderProblem);
            }
            shaderProblem.clear();
        }
        followShape();
#ifndef __ANDROID__
        // (the Arcade monitor page's screen or resolution, or the Display page's Full screen as, changed: the menu can put
        // the first back to off; the window to that screen, full screen in that mode: ArcadeScreen::Follow's work, with the
        // borderless window too)
        {
            static recomp::sdl::ArcadeChoices shown = arcadeChoices();
            static bool shownBorderless = borderlessChosen();
            const recomp::sdl::ArcadeChoices now = arcadeChoices();
            if (now.screen != shown.screen || now.mode != shown.mode || now.switchres != shown.switchres || now.monitor != shown.monitor ||
                borderlessChosen() != shownBorderless) {
                const bool full = isFullScreen(window);
                goFullScreen(window, false);
                if (now.screen != shown.screen) {
                    recomp::sdl::CentreOnScreen(window, now.screen);
                }
                arcade.SetFullscreen(window, now, false); // (the mode kept for full screen; a mode Switchres made taken back)
                goFullScreen(window, full);
                SDL_SyncWindow(window);
                shown = now;
                shownBorderless = borderlessChosen();
            }
        }
#endif
        bfi.Follow(window, bfiMode(), arcadeChoices().mode != recomp::sdl::ArcadeMode::Off);
        if (!running) {
            break;
        }
        if (rendererAt < features.size() && features[rendererAt] != rendererNoted) {
            rendererNoted = features[rendererAt];
            if (rendererNoted != rendererAtStart) {
                say("RENDERER: WHEN THE GAME STARTS AGAIN"); // (the menu's change, used at the next start)
            }
        }
        if (beginNowAt && frameCount == beginNowAt) {
            beginNowAt = 0;
            beginWanted = true;
        }
        if (commandAt && frameCount == commandAt && ThisGame().command) {
            commandAt = 0;
            gameCommandWanted = commandAtWhich;
        }
        const bool attractNow = attractWanted || (attractAt && frameCount == attractAt);
        if (replayRun.playing && !netOn && (beginWanted || gameCommandWanted >= 0 || resetWanted || attractNow)) {
            replayStop(false); // (the new board is made from the player's, with their EEPROM, flash and features, not the replay's)
        }
        if (beginWanted && !netOn) {
            if (ThisGame().command) {
                ThisGame().command(-1); // (the game itself at the stage: no mode)
            }
            ThisGame().beginNow(); // (the board made anew is run on unseen to the stage: Game::unseen)
            resetWanted = true;
        }
        beginWanted = false;
        if (gameCommandWanted >= 0 && !netOn) {
            ThisGame().command(gameCommandWanted); // (an alternative mode begun: the board made anew is run to it)
            resetWanted = true;
        }
        gameCommandWanted = -1;
        if (replayWanted == 3 && netOn) {
            replayWanted = 0; // (Record from power-on: not online)
        }
        // (the test switch of a board that looks at it only at power-on. Any other reset asked for at once goes first)
        const bool testStart = controls.testAsked && !netOn && !resetWanted;
        controls.testAsked = false;
        if (testStart && ThisGame().command) {
            ThisGame().command(-1);
        }
        resetWanted = resetWanted || replayWanted == 3 || testStart;
        if (resetWanted) {
            resetWanted = false;
            endAttract();
            resetBoard();
            if (testStart) {
                controls.testFrames = controls.kTestStartFrames;
                booting = false; // (the test menu, not the title)
                say("THE BOARD STARTS AGAIN IN ITS TEST MENU  RESET GAME LEAVES IT");
            }
        }
        if (exportAt && frameCount == exportAt && hasPictures) {
            wantExport();
        }
        if (attractNow && !netOn) {
            // (attract mode: no other mode, the board started again with no coin in)
            if (ThisGame().command) {
                ThisGame().command(-1);
            }
            endAttract();
            beginAttract();
            resetBoard();
            say("ATTRACT MODE  START OR A COIN ENDS IT");
        }
        attractWanted = false;
        tick++;
        // Hosting from the menu: the row chosen (or --net-menu-host's frame), and the wait for a player kept going while
        // the game is played (when one comes, netGame.coming makes the wait the match's: `net`)
        if (hostWanted || (netMenuHostAt && frameCount == netMenuHostAt && !net && !waitingHost)) {
            hostWanted = false;
            hostFromMenu();
        }
        if (waitingHost) {
            std::string why;
            port::Netplay *host = waitingHost.get();
            if (host->Waiting(netGame, why) < 0 && waitingHost.get() == host) {
                fprintf(stderr, "online: stopped hosting: %s\n", why.c_str());
                hostNote = recomp::i18n::TrFormat("STOPPED HOSTING: {}", {recomp::i18n::Tr(why)});
                hostNoteUntil = tick + 300;
                stopHosting();
            }
        }
        if (net && !netOn && hostedFromMenu && !net->Found() && netEnded.empty()) {
            // (the one who came went quiet before the match began: the player's own game again, still hosted)
            fprintf(stderr, "online: the other player went quiet before the match began; still hosting\n");
            waitingHost = std::move(net);
            scoresOff = false; // (no match was played: the board is the player's, made anew)
            hostedFromMenu = false;
            if (!ownFeatures.empty()) {
                features = ownFeatures;
                ownFeatures.clear();
            }
            setHostRow(true);
        }
        if (net && !netOn) {
            // (the wait for the other player; the match begins when Waiting says so)
            std::string why;
            const int state = netEnded.empty() ? net->Waiting(netGame, why) : 0;
            if (state == 0 && netEnded.empty() && net->Hosting() && !net->Crossed().empty() && !net->Found()) {
                // (the invited player had invited this one to the same game at about the same moment: their match is
                // joined, this one let go, so that the two don't both wait for the other)
                port::Netplay::Settings joining = online.net;
                joining.hosting = false;
                joining.address = net->Crossed();
                joining.invite.clear();
                joining.from.clear();
                joining.inviteName.clear();
                joining.listed = false;
                joining.renewCode.clear();
                joining.renewSecret.clear();
                online.net = joining;
                net.reset(); // (the socket closed, and the service's question about the code no longer asked)
                netBegin(joining);
                continue;
            }
            if (state < 0 && hostedFromMenu) {
                fprintf(stderr, "online: %s\n", why.c_str());
                hostNote = recomp::i18n::TrFormat("STOPPED HOSTING: {}", {recomp::i18n::Tr(why)});
                hostNoteUntil = tick + 300;
                backToSolo(false);
                continue;
            } else if (state < 0) {
                netEnded = why;
                fprintf(stderr, "online: %s\n", why.c_str());
            } else if (state > 0) {
                netOn = true;
                netResetsSeen = 0;
                netGuest = !net->Hosting();
                bootUnseen(net.get()); // (straight to the title, as the host has it: both sides alike)
                // (the room of both moments rollback keeps, made now: the second is first needed when the other side's
                // controls first come late, and making it then, 64 MB of VRAM on a CV1000, held a phone's picture 80 ms)
                for (const int which : {0, 1}) {
                    hw.NetKeep(which);
                    hw.NetDrop(which);
                }
                localIn = false;
                frameCount = 0;
                // (this player wanted a side and hasn't it: the other wanted it too, and the host picked at random)
                if (const int wanted = net->SideWanted(); wanted && net->SidesByPreference() && net->Local() != wanted - 1) {
                    netScreen.Told(wanted == 1 ? "Both players wanted player 1, so the sides were picked at random: you're player 2."
                                               : "Both players wanted player 2, so the sides were picked at random: you're player 1.",
                                   tick);
                }
                fprintf(stderr, "online: player 1 %s, player 2 %s\n", net->Name(0).empty() ? "(no name)" : net->Name(0).c_str(),
                        net->Name(1).empty() ? "(no name)" : net->Name(1).c_str());
            }
            if (!netOn) {
                if (stopAfter && !netEnded.empty()) {
                    running = false;
                }
                netWaitScreen();
                SDL_Delay(16);
                next = std::chrono::steady_clock::now();
                continue;
            }
            next = std::chrono::steady_clock::now();
        }
        if (netOn) {
            netScreen.Hear(*net, tick);
            if (!online.say.empty() && frameCount == online.sayAt) {
                netScreen.Said(*net, online.say, tick);
            }
            if (!net->Ready()) {
                if (!net->ended.empty()) {
                    // (the match is over: a host waits for the other player again with the same code, and a joiner whose
                    // connection dropped goes back to the host; the two then begin again from the board's reset)
                    fprintf(stderr, "online: %s\n", net->ended.c_str());
                    net->Report(true);
                    if (hostedFromMenu) {
                        // (a match hosted from the menu: the player's game goes on alone, still hosted if the other
                        // player left or dropped)
                        hostNote = net->ended;
                        hostNoteUntil = tick + 300;
                        backToSolo(net->left || net->lost);
                        continue;
                    }
                    const bool again = !stopAfter && (net->Hosting() ? net->left || net->lost : net->lost);
                    if (again) {
                        port::Netplay::Settings settings = online.net;
                        if (net->Hosting() && !net->code.empty()) {
                            settings.renewCode = net->code.substr(0, 3) + net->code.substr(4);
                            settings.renewSecret = net->Secret();
                        }
                        net.reset(); // (the socket closed: the port is free again)
                        if (settings.hosting) {
                            resetBoard();
                        }
                        netBegin(settings);
                    } else {
                        netEnded = net->ended;
                        netOn = false;
                    }
                    continue;
                }
                // (waiting a tick: the other side's controls are too far behind, or this side is ahead of it in time)
                next += frameTime;
                std::this_thread::sleep_until(next);
                continue;
            }
        }
        // Set up buttons asked for in the menu: over it, the menu open beneath (the game stands still)
        if (buttonSetupAsked) {
            buttonSetupAsked = false;
            if (!net && menu.IsOpen()) {
                startButtonSetup();
            }
        }
        if (buttonSetup.IsOpen() && (net || !menu.IsOpen())) {
            buttonSetup = recomp::sdl::ButtonSetup(); // (the menu gone from under it: a match begun, say)
        }
        // The CRT picture asked for in the menu: the menu closed, the grid in place of the game (which doesn't run)
        if (crtPictureAsked) {
            crtPictureAsked = false;
            if (menu.IsOpen()) {
                menu.Close();
            }
            if (net) {
                say("NOT IN AN ONLINE MATCH"); // (the game goes on under the menu there: no grid in its place)
            } else {
                crtPicture.Start(arcade.Geometry());
            }
        }
        if (crtPicture.IsOpen()) {
            recomp::sdl::CrtGeometry due;
            if (crtPicture.Due(SDL_GetTicksNS(), due)) {
                arcade.SetGeometry(due);
            }
            crtGrid.assign(static_cast<size_t>(Hw::kWidth) * Hw::kHeight, 0);
            crtPicture.Draw(crtGrid.data(), Hw::kWidth, Hw::kHeight);
            show(crtGrid, Hw::kWidth, Hw::kHeight);
            SDL_Delay(8);
            next = std::chrono::steady_clock::now();
            arcade.Menu();
            continue;
        }
        if (menu.IsOpen()) {
            setVsync(false);
            bfiNeedBlack = false;
            controls.menuHeld[0] = heldBefore[0];
            controls.menuHeld[1] = heldBefore[1];
            menuWasOpen = true;
            if (buttonSetup.IsOpen()) {
                drawSetup();
            } else {
                drawMenu();
            }
            followSideArt(); // (Side art and its rows changed in the menu: seen at once, beside it)
            show(shown, frozenW, frozenH);
            SDL_Delay(16);
            next = std::chrono::steady_clock::now();
            arcade.Menu(); // (the menu's time is not the game's: the rates measured, and the frame delay, start again)
            pauseShown = !paused; // (stopped, the picture comes back from under the menu)
            continue;
        }
        if (menuWasOpen) {
            menuWasOpen = false;
            controls.MenuClosed();
            const int seconds = resumeCountdownAt < features.size() ? features[resumeCountdownAt] : 0;
            resumeAt = seconds > 0 ? SDL_GetTicksNS() + static_cast<uint64_t>(seconds) * 1000000000ull : 0;
            resumeAfterRewind = false; // (after the menu, its own countdown alone)
        }
        controls.FollowHeldOver();
        if (netOn || paused || board->frame == 0) {
            resumeAt = 0; // (nothing to be ready for: a match, which waits for nobody, a game stopped, a board just made anew)
        }
        if (resumeAt && resumeAfterRewind) {
            // (rewind's countdown ends where the player does something with the game: rewind again, which goes on
            // further back, a tool, or the board moved by a state loaded or the like)
            SDL_PumpEvents();
            const bool *keys = SDL_GetKeyboardState(nullptr);
            const uint32_t toolBits = controls.scripted[0] | controls.scripted[1] |
                                      (port::BoundBits(table, bindings, 0, keys, controls.pads[0]) & ~controls.heldOver[0]) |
                                      (port::BoundBits(table, bindings, 1, keys, controls.pads[1]) & ~controls.heldOver[1]);
            if ((toolBits & (port::kRewindBit | port::kPointBackBit | port::kPointSetBit | port::kReplayBit | port::kFastBit)) ||
                board->frame != resumeFrame || replayRun.playing) {
                resumeAt = 0;
            }
        }
        if (resumeAt) {
            const uint64_t now = SDL_GetTicksNS();
            if (now < resumeAt) {
                showResuming((resumeAt - now + 999999999ull) / 1000000000ull); // (the seconds still to wait)
                continue;
            }
            resumeAt = 0;
        }
        if (!resumeAt) {
            resumeAfterRewind = false;
        }
        if (replayRun.playing && !netOn) {
            replayWatch();
        }
        if (stepTestAt && frameCount == stepTestAt && !paused) {
            fprintf(stderr, "step test: stopped at frame %llu, %llu frames on one at a time\n", static_cast<unsigned long long>(frameCount),
                    static_cast<unsigned long long>(stepTestLeft));
            stop(true);
        }
        if (paused) {
            // (--step-test: a frame on at a time, then on as before)
            if (stepTestAt && !steps) {
                if (stepTestLeft) {
                    stepTestLeft--;
                    steps = 1;
                } else {
                    fprintf(stderr, "step test: on again at frame %llu\n", static_cast<unsigned long long>(frameCount));
                    stop(false);
                    stepTestAt = 0;
                }
            }
            // (fast forward's controls go on by a frame while stopped: held, frame after frame after a moment)
            SDL_PumpEvents();
            const bool *keys = SDL_GetKeyboardState(nullptr);
            const bool stepping = ((port::BoundBits(table, bindings, 0, keys, controls.pads[0]) |
                                    port::BoundBits(table, bindings, 1, keys, controls.pads[1])) & port::kFastBit) != 0;
            stepHeld = stepping ? stepHeld + 1 : 0;
            if (stepHeld == 1 || (stepHeld > 24 && stepHeld % 4 == 0)) {
                steps++;
            }
        }
        if (paused && !steps && !replayRun.skipTo && (!stopAfter || stepTestAt || !replayKeys.empty())) {
            if (!pauseShown) {
                // (the frame shown again, with its number: the game's own frame, as run-ahead's are not shown stopped)
                pauseShown = true;
                int w = 0, h = 0;
                canvasSize(w, h);
                hud.Begin(w, h, menuTurnNow(), compactMenu());
                hud.Opacity(overlayOpacity());
                overlayFont();
                hud.Size(overlaySize());
                hud.Note(stoppedWords().c_str());
                watchBar();
                hud.Changed();
                showWords(true, true);
                turnPicture(!useGpu && !shading);
                presentPicture();
            }
            SDL_Delay(16);
            next = std::chrono::steady_clock::now();
            arcade.Menu(); // (stopped: as the menu's time)
            continue;
        }
        steps -= steps > 0 && !replayRun.skipTo;

        if (!drags.empty()) {
            int ow = 0, oh = 0;
            SDL_GetWindowSizeInPixels(window, &ow, &oh);
            for (const Drag &d : drags) {
                const uint64_t end = d.from + d.count + d.hold;
                if (frameCount >= d.from && frameCount <= end) {
                    const float t = std::min(1.0f, static_cast<float>(frameCount - d.from) / static_cast<float>(d.count));
                    const float x = (d.x0 + (d.x1 - d.x0) * t) * ow, y = (d.y0 + (d.y1 - d.y0) * t) * oh;
                    touch.Scripted(frameCount == d.from ? SDL_EVENT_FINGER_DOWN : frameCount == end ? SDL_EVENT_FINGER_UP : SDL_EVENT_FINGER_MOTION, x,
                                   y);
                }
            }
            if (const std::string steering = touch.Steering(); !steering.empty()) {
                printf("drag %llu: %s%s\n", static_cast<unsigned long long>(frameCount), steering.c_str(), touchAutoShot ? (" [" + touch.TopLabel() + "]").c_str() : "");
            }
        }
        controls.scripted[0] = controls.scripted[1] = controls.scriptedSystem = 0;
        for (const Held &h : held) {
            if (frameCount >= h.from && frameCount < h.from + h.count) {
                (h.player < 0 ? controls.scriptedSystem : controls.scripted[h.player]) |= h.bits;
            }
        }
        // (attract mode: ended by Start or a coin, before the frame, so that the frame reads them as the game's)
        if (attract) {
            SDL_PumpEvents();
            const bool *keys = SDL_GetKeyboardState(nullptr);
            const uint32_t bits = port::BoundBits(table, bindings, 0, keys, controls.pads[0]) | port::BoundBits(table, bindings, 1, keys, controls.pads[1]) |
                                  (controls.touch ? controls.touch->Read(false) : 0u);
            if ((bits & (port::kStartBit | port::kCoinBit)) || controls.coinFrames > 0 ||
                (controls.scriptedSystem & (kSysStart1 | kSysStart2 | kSysCoin1))) {
                endAttract();
                say("ATTRACT MODE ENDED");
            }
        }
        controls.attract = attract || preview;
        // The training tools' buttons (either player's), each only with its feature on
        const bool pointOn = features[FeatureIndex(ToolkitFeature::PracticePoint)] != 0;
        const bool rewindOn = features[FeatureIndex(ToolkitFeature::Rewind)] != 0;
        const bool fastOn = features[FeatureIndex(ToolkitFeature::FastForward)] != 0;
        uint32_t tools = controls.scripted[0] | controls.scripted[1];
        if (pointOn || rewindOn || fastOn) {
            SDL_PumpEvents();
            const bool *keys = SDL_GetKeyboardState(nullptr);
            tools |= (port::BoundBits(table, bindings, 0, keys, controls.pads[0]) & ~controls.heldOver[0]) |
                     (port::BoundBits(table, bindings, 1, keys, controls.pads[1]) & ~controls.heldOver[1]);
        }
        const uint32_t toolsAll = tools;
        tools &= (pointOn ? port::kPointBackBit | port::kPointSetBit : 0) | (rewindOn ? port::kRewindBit : 0) | (fastOn ? port::kFastBit : 0);
        tools |= pointOn ? toolsAll & port::kReplayBit : 0;
        // A game being run unseen to where a mode begins (the game says so, and with what controls): the loading
        // screen in its place, no sound, as fast as the machine goes
        const int unseenBits = ThisGame().unseen ? ThisGame().unseen(*board, features) : -1;
        const bool unseen = unseenBits >= 0;
        if (unseen) {
            unseenControls = {{static_cast<uint32_t>(unseenBits) & 0xFFFFu, 0,
                                (unseenBits & kUnseenStart ? kSysStart1 : 0u) | (unseenBits & kUnseenCoin ? kSysCoin1 : 0u)}};
            if (unseenFrames++ == 0 && audio) {
                SDL_ClearAudioStream(audio);
            }
        } else if (unseenFrames) {
            // (there: this is where practice begins)
            unseenFrames = 0;
            if (pointOn) {
                pointSet();
                pointScores = gadgets.Scores();
                attempt.clear();
                say("PRACTICE POINT SET HERE");
            }
            next = std::chrono::steady_clock::now();
        }
        // (straight to the title: until the board's frame there; turned off meanwhile, the picture comes back at once)
        if (booting && (netOn || !skipBoot() || board->frame >= titleFrame)) {
            booting = false;
            next = std::chrono::steady_clock::now();
        }
        const uint32_t bootControls[3] = {controls.scripted[0], controls.scripted[1], controls.scriptedSystem};
        if (paused) {
            tools &= ~port::kFastBit; // (stopped, fast forward's controls go on by a frame: not faster)
        }
        const bool fast = (tools & port::kFastBit) != 0;
        if (fast && !unseen) {
            note = recomp::i18n::Tr("FAST FORWARD");
            noteFrames = 2;
        }
        const uint32_t toolsPressed = tools & ~toolsBefore;
        toolsBefore = tools;
        if (!rewindOn && !replayRun.playing && timeline.Begun()) {
            timeline.Clear();
        }
        if (!pointOn && point.IsSet()) {
            point.Clear();
        }
        if (toolsPressed & port::kPointSetBit) {
            timed("point set", pointSet);
            pointScores = gadgets.Scores();
            attempt.clear();
            replaying = false;
            say("PRACTICE POINT SET");
        }
        if ((toolsPressed & port::kReplayBit) && point.IsSet()) {
            // (the attempt just made, or the one being replayed again)
            if (!replaying) {
                replay.swap(attempt);
            }
            pointBack();
            gadgets.PutScores(pointScores, true);
            attempt.clear();
            replayAt = 0;
            replaying = !replay.empty();
            if (audio) {
                SDL_ClearAudioStream(audio);
            }
        }
        if (toolsPressed & port::kPointBackBit) {
            if (point.IsSet()) {
                timed("point back", pointBack);
                gadgets.PutScores(pointScores, true);
                if (audio) {
                    SDL_ClearAudioStream(audio);
                }
                if (!replaying && !attempt.empty()) {
                    replay.swap(attempt);
                }
                attempt.clear();
                replaying = false;
                say("BACK TO THE PRACTICE POINT");
            } else {
                say("NO PRACTICE POINT SET YET");
            }
        }
        // Rewind: while held, a moment further back every other frame (three times the speed of play, backwards)
        const bool rewinding = (tools & port::kRewindBit) != 0;
        if (rewinding) {
            if (rewindHeld++ % 2 == 0) {
                bool went = false;
                timed("step back", [&] { went = momentBack(); });
                rewoundMoments += went && rewindHeld > 1;
            }
            char words[48];
            snprintf(words, sizeof words, "REWIND  -%.1f s", rewoundMoments * kMomentFrames / 60.0);
            note = words;
            noteFrames = 2;
            if (audio) {
                SDL_ClearAudioStream(audio);
            }
            hw.Sound().clear();
        } else {
            // (let go after rewinding: the countdown, if the Training page has one, before the game goes on; not online,
            // not in a replay file's playback, not stopped. The frame this pass would run waits for it)
            const int choice = rewindCountdownAt < features.size() ? features[rewindCountdownAt] : 0;
            static const int kRewindCountdownSeconds[] = {0, 1, 3, 5};
            const int seconds = choice > 0 && choice < 4 ? kRewindCountdownSeconds[choice] : 0;
            const bool countdown = rewindHeld > 0 && seconds > 0 && rewindOn && !netOn && !paused && !replayRun.playing;
            rewindHeld = rewoundMoments = 0;
            if (countdown) {
                resumeAt = SDL_GetTicksNS() + static_cast<uint64_t>(seconds) * 1000000000ull;
                resumeAfterRewind = true;
                resumeFrame = board->frame;
                continue;
            }
        }

#if (!defined(SPELUNK_CAVE68K) && !defined(SPELUNK_SH2) && !defined(SPELUNK_INTERPRETED_ONLY)) || defined(SPELUNK_VOICE_VOLUMES)
        setMusic(); // also picks up Reset all options and the player's settings after a match
#endif
        setTiming();
        bool aheadTook = false; // (this frame is one run ahead before: aheadKept.took)
        if (!rewinding) {
        // (a replay file: a check's, at its frame; online, none)
        if (replayRecordAt && frameCount >= replayRecordAt) {
            replayRecordAt = 0;
            replayWanted = 1;
            replayWantedPath = replayRecordFile;
        }
        if (ghostStartAt && frameCount >= ghostStartAt) {
            ghostStartAt = 0;
            replayWanted = 4;
        }
        if (replayPlayAt && frameCount >= replayPlayAt) {
            replayPlayAt = 0;
            replayWanted = 2;
            replayWantedPath = replayPlayFile;
        }
        if (netOn && (replayWanted || replayRun.recording || replayRun.playing)) {
            replayWanted = 0;
            replayStop(false, false);
        }
        if (replaying && replayAt >= replay.size()) {
            replaying = false;
            say("YOURS FROM HERE");
        }
        // (the input lag readout's look at the game, in play, now and then: also runs when Run-ahead is on so its cap knows the game's lag)
        const bool lagSearchOn = lagOn() || features[FeatureIndex(ToolkitFeature::RunAhead)] != 0;
        const bool oneFrameLessNow = hw.OneFrameLess();
        if (lagSearchOn != lag.wasOn || oneFrameLessNow != lag.wasOneFrameLess) {
            lag = {};
            lag.wasOn = lagSearchOn;
            lag.wasOneFrameLess = oneFrameLessNow;
            hw.LookDrop();
        }
        if (lag.wasOn && !unseen && !booting && !replaying && !replayRun.playing && !fast && !checkVideo) {
            const bool inPlay = !ThisGame().playing || ThisGame().playing(*board);
            if (inPlay && lag.away >= kLagAway) {
                lag.nextAt = std::min(lag.nextAt, frameCount); // (back in play after a while out of it: a look soon)
            }
            lag.away = inPlay ? 0 : lag.away + 1;
            if (lag.look) {
                lagStep();
            } else if (frameCount >= lag.nextAt && inPlay) {
                lag.nextAt = frameCount + (lag.tries < kLagTries || !lagSteady() ? kLagEvery : kLagSteadyEvery);
                lagBegin();
            }
        }
        bool lateFrame = false;
        const bool earlyRun = early.started && earlyMay();
        early.started = false;
        earlySettle();
        const bool frameTaken = aheadKept.taken && !netOn;
        aheadTook = frameTaken;
        if (frameTaken) {
            // (the frame ahead, run last time, is this one: its sound now)
            aheadKept.taken = false;
            lateFrame = aheadKept.took.late;
            hw.Sound().insert(hw.Sound().end(), aheadKept.took.sound.begin(), aheadKept.took.sound.end());
        } else if (netOn) {
            early.netRead = netControls();
            net->Frame(netGame, early.netRead, earlyRun); // (online: rollback first if a guess was wrong, then the frame: netGame.step)
            if (earlyRun) {
                early.pending = true;
            }
            if (net->Resets() != netResetsSeen) {
                // (Reset game was done before this frame, on both sides alike: who asked, said where the chat is)
                netResetsSeen = net->Resets();
                const std::string by = net->Name(net->ResetBy());
                netScreen.Told((by.empty() ? "Player " + std::to_string(net->ResetBy() + 1) : by) + " reset the game", tick);
                fprintf(stderr, "online: player %d reset the game\n", net->ResetBy() + 1);
            }
            lateFrame = netLate;
        } else {
        // (a replay file begun, ended or played as asked, with the board as the game's own frame left it; then where
        // one being played is)
        if (replayRun.lost) {
            replayStop(false, false);
        }
        if (replayWanted) {
            const int wanted = replayWanted;
            replayWanted = 0;
            const bool wasRecording = replayRun.recording;
            if (wanted == 1 && replayRun.playing) {
                // (recording while one plays: taken over, and recorded on from here, the replay's frames before kept, into
                // the Replay slot's file; its features as they are, the player's own again at its end)
                const uint64_t done = board->frame - replayRun.start;
                replayRun.frames.resize(std::min<uint64_t>(done, replayRun.frames.size()));
                replayRun.parts.resize(std::min<uint64_t>(done, replayRun.parts.size()));
                replayRun.features = features;
                replayRun.playing = false;
                replayRun.home.clear(); // (the game goes on from here; its scores and EEPROM not kept until the recording ends)
                replayRun.recording = true;
                replayRun.endHash = 0;
                replayRun.skipTo = 0;
                watchOver();
                replayRun.path = replayWantedPath;
                fprintf(stderr, "replay: taken over at frame %llu, recorded on\n", static_cast<unsigned long long>(board->frame));
                say("YOURS FROM HERE  RECORDING");
            } else {
                replayStop(true);
                if (wanted == 2) {
                    say(replayPlay(replayWantedPath) ? "REPLAY" : "NO REPLAY IN THAT SLOT (OR ONE FROM ANOTHER VERSION)");
                } else if (wanted == 4) {
                    say(ghostStart());
                } else if (wanted == 3) {
                    replayBegin(replayWantedPath); // (the board just made anew: the replay begins at power-on)
                    say("RECORDING FROM POWER-ON");
                } else if (!wasRecording) {
                    replayBegin(replayWantedPath);
                    say("RECORDING A REPLAY");
                }
            }
        }
        if (replayRun.playing) {
            if (replayRun.handOver && board->frame >= replayRun.handOver) {
                const bool differs = replayRun.differs;
                replayTakeOver();
                say(differs ? "YOURS FROM HERE  (THE REPLAY DID NOT RUN AS RECORDED)" : "YOURS FROM HERE");
            }
        }
        if (replayRun.skipTo && (!replayRun.playing || board->frame >= replayRun.skipTo)) {
            replayRun.skipTo = 0;
        }
        const bool replayFrame = replayRun.playing && board->frame >= replayRun.start && board->frame - replayRun.start < replayRun.frames.size();
        if (replayRun.playing && !replayFrame) {
            // (its end, or the game taken back before its start: its last frame's hash says whether it went as recorded)
            const bool atEnd = board->frame == replayRun.start + replayRun.frames.size() && replayRun.endHash != 0;
            const bool exact = atEnd && board->StateHash() == replayRun.endHash;
            fprintf(stderr, "replay: ended at frame %llu%s\n", static_cast<unsigned long long>(board->frame),
                    !atEnd ? "" : exact ? ", exactly as recorded" : ", NOT as recorded");
            say(!atEnd ? "REPLAY ENDED" : exact ? "REPLAY ENDED" : "REPLAY ENDED  (NOT AS RECORDED)");
            // (one recorded before replays had ghosts: made now that all of it has been played)
            if (exact && !replayRun.path.empty() && ghosts.Write(replayRun.path, gameId, replayRun.frames.size(), true)) {
                fprintf(stderr, "ghost: made of the replay played\n");
                ghostStale = true;
            }
            replayStop(false);
        }
        replayCorner.clear();
        if (replayFrame) {
            const double seconds = std::chrono::duration<double>(Hw::kFrameTime).count();
            const int at = static_cast<int>((board->frame - replayRun.start) * seconds), all = static_cast<int>(replayRun.frames.size() * seconds);
            // (Replay time: in the middle at the top as the notes are (0), in the top left corner (1), or not shown (2))
            const size_t clockAt = FeatureIndex("replay_clock");
            const int where = clockAt < features.size() ? features[clockAt] : 0;
            char words[64];
            snprintf(words, sizeof words, "REPLAY  %d:%02d / %d:%02d", at / 60, at % 60, all / 60, all % 60);
            if (where == 1) {
                replayCorner = words;
            }
            if (noteFrames <= 2) {
                if (where == 0) {
                    note = words;
                    noteFrames = 2;
                }
            }
        }
        if (replayRun.recording) {
            // (while it records, how long so far: after the note that it began, until it ends; where Recording time
            // puts it: at the top as the notes are (0), in the top left corner (1), or not shown (2))
            const size_t clockAt = FeatureIndex("record_clock");
            const int where = clockAt < features.size() ? features[clockAt] : 0;
            const int at = static_cast<int>(replayRun.frames.size() * std::chrono::duration<double>(Hw::kFrameTime).count());
            char words[32];
            snprintf(words, sizeof words, "REC  %d:%02d", at / 60, at % 60);
            if (where == 1) {
                replayCorner = words;
            } else if (where == 0 && noteFrames <= 2) {
                note = words;
                noteFrames = 2;
            }
        }
        const FrameControls *replayed = replaying     ? &replay[replayAt++]
                                        : replayFrame ? &replayRun.frames[board->frame - replayRun.start]
                                                      : nullptr;
        controls.forced = unseen ? unseenControls.held : replayed ? replayed->held : booting ? bootControls : nullptr;
        if (replaying) {
            note = "REPLAY";
            noteFrames = 2;
        }
        if (rollbackTest) {
            // (--rollback-test: the frame run first unseen with the controls changed, as a wrong guess of online play's,
            // and the game put back: what follows must be as if it had never been)
            const uint32_t *before = controls.forced;
            const uint32_t wrong[3] = {board->inputs[0] ^ 0x1D, board->inputs[1] ^ 0x3B, board->system ^ kSysStart2};
            hw.NetKeep(0);
            controls.forced = wrong;
            controls.readThisFrame = false;
            beforeFrame();
            const size_t sound = hw.Sound().size();
            hw.NetFrame();
            hw.Sound().resize(sound);
            hw.NetBack(0);
            hw.NetDrop(0);
            controls.forced = before;
        }
        controls.forcedAsks = replayed && !unseen ? &replayed->asks : nullptr;
        if (earlyRun) {
            hw.EarlyKeep();
            early.attemptSize = attempt.size();
            early.replaySize = replayRun.frames.size();
            early.pending = true;
        }
        controls.readThisFrame = false;
        controls.asks.count = 0;
        beforeFrame();
        const uint64_t boardFrom = SDL_GetTicksNS();
        hw.BeforeFrame();
        board->RunFrame();
        lateFrame = hw.AfterFrame(rewindOn || replayRun.playing);
        boardTime.ns += SDL_GetTicksNS() - boardFrom;
        boardTime.count++;
        }
        early.before = early.read;
        early.readPads[0] = board->inputs[0];
        early.readPads[1] = board->inputs[1];
        early.readPads[2] = board->system;
        early.read = port::PackEarlyControls(board->inputs[0], board->inputs[1]);
        // (the game's own speed: whether it had a new picture this frame, over the last second)
        lateFrames -= late[lateAt];
        late[lateAt] = lateFrame;
        boardBusy = lateFrame;
        lateFrames += late[lateAt];
        lateAt = (lateAt + 1) % 60;
        if (inputs) {
            fprintf(inputs, "%llu %02X %02X %03X\n", static_cast<unsigned long long>(board->frame), board->inputs[0], board->inputs[1], board->system);
        }
        if (states && !netOn) {
            // (the game's frame just run, or the one ahead taken as it: its frame and hash as they were after it)
            const uint64_t f = frameTaken ? aheadKept.took.frame : board->frame, h = frameTaken ? aheadKept.took.hash : board->StateHash();
            fprintf(states, "%llu %016llx\n", static_cast<unsigned long long>(f), static_cast<unsigned long long>(h));
        }
        if (point.IsSet() && attempt.size() < 60 * 60 * 30) {
            attempt.push_back({{board->inputs[0], board->inputs[1], board->system}, controls.asks});
        }
        if (replayRun.recording && !netOn && !frameTaken) {
            // (taken back by rewind or the practice point: what came after is no longer what led here)
            const uint64_t at = board->frame - replayRun.start - 1;
            if (board->frame <= replayRun.start) {
                replayStop(false); // (taken back before its start: what it had)
            } else {
                replayRun.frames.resize(std::min<uint64_t>(at, replayRun.frames.size()));
                if (at == replayRun.frames.size()) {
                    replayRun.frames.push_back({{board->inputs[0], board->inputs[1], board->system}, controls.asks});
                } else {
                    replayStop(false); // (a frame missed: the replay is what it was before it)
                }
            }
            for (size_t i = 0; replayRun.recording && i < features.size(); i++) {
                if (replayKeeps(i) && features[i] != replayRun.features[i]) {
                    replayStop(true); // (a feature that changes the game changed: the replay up to here)
                }
            }
        }
        if ((replayRun.recording || replayRun.playing) && !netOn && !frameTaken && board->frame > replayRun.start &&
            board->frame - replayRun.start <= replayRun.frames.size()) {
            // (the check: a part of RAM hashed for this frame, 0 for any not hashed; playing, each block compared)
            const uint64_t k = board->frame - replayRun.start - 1;
            replayRun.parts.resize(k, 0);
            replayRun.parts.push_back(board->StateHashPart(static_cast<uint32_t>(k % kReplayParts), kReplayParts));
            const uint64_t b = k / kReplayBlock;
            if (replayRun.playing && !replayRun.differs && (k + 1) % kReplayBlock == 0 && b < replayRun.blocks.size() && replayRun.blocks[b]) {
                uint64_t h = 0xCBF29CE484222325ull;
                bool known = true;
                for (uint64_t i = b * kReplayBlock; i <= k; i++) {
                    known = known && replayRun.parts[i];
                    h = (h ^ replayRun.parts[i]) * 0x100000001B3ull;
                }
                if (known && h != replayRun.blocks[b]) {
                    replayRun.differs = true;
                    const int at = static_cast<int>(b * kReplayBlock * std::chrono::duration<double>(Hw::kFrameTime).count());
                    fprintf(stderr, "replay: not as recorded from frame %llu\n", static_cast<unsigned long long>(replayRun.start + b * kReplayBlock));
                    say(recomp::i18n::TrFormat("NOT AS RECORDED FROM {}", {std::to_string(at / 60) + ":" + (at % 60 < 10 ? "0" : "") + std::to_string(at % 60)}));
                }
            }
        }
        if (const int stage = replayRun.playing && !netOn && ThisGame().stage ? ThisGame().stage(*board) : -1; stage >= 0 && stage != replayRun.stage) {
            // (a stage begun: the board kept, to go to at once)
            replayRun.stage = stage;
            if (!replayRun.marks.Near(board->frame)) {
                std::vector<uint8_t> state;
                Archive ar(state, true);
                hw.BeforeSave();
                board->Serialize(ar);
                replayRun.marks.Add(board->frame, stage, shipNow(), std::move(state));
            }
            if (replayRun.toStage) {
                replayRun.toStage = false;
                replayRun.skipTo = 0;
                sayStage(stage);
            }
        }
        hw.CheckFrame(frameCount);
        if (!netOn && !frameTaken && !controls.readThisFrame) {
            controls.Read(); // (a frame in which the game read nothing: the switches still follow the host)
            // (and the ship may have been put: kept with this frame, after which a replay asks it too)
            for (auto [kept, on] : {std::pair{&attempt, point.IsSet()}, std::pair{&replayRun.frames, replayRun.recording}}) {
                if (on && !kept->empty()) {
                    // (and what was read is what the next frame finds: kept as it is now, or a Start pressed here is a frame late)
                    kept->back().held[0] = board->inputs[0];
                    kept->back().held[1] = board->inputs[1];
                    kept->back().held[2] = board->system;
                    if (controls.asks.count) {
                        kept->back().asks = controls.asks;
                    }
                }
            }
        }
        controls.forcedAsks = nullptr;
        if (!netOn && !frameTaken && ThisGame().afterFrame) {
            ThisGame().afterFrame(*board, features);
        }
        if (!netOn && !rollbackTest) {
            if (const std::string wanted = ghostAt < features.size() && features[ghostAt] ? ghostName : ""; wanted != ghostRead || ghostStale) {
                const bool again = wanted == ghostRead; // (its replay recorded anew)
                ghostRead = wanted;
                ghostStale = false;
                ghostShown.None();
                if (!wanted.empty() && !ghostShown.Choose(ghostPath(wanted), gameId)) {
                    if (!again) {
                        say("THE GHOST COULD NOT BE READ");
                    }
                } else if (!wanted.empty() && !again && !ghostShown.Player().empty()) {
                    say(recomp::i18n::TrFormat("GHOST BY {}", {ghostShown.Player()}));
                }
                ghosts.watched = ghostShown.On();
            }
            const port::GhostKeeper::Seen seen = frameTaken ? std::move(aheadKept.took.seen) : ghosts.Look(*board);
            ghosts.Ran(seen);
            if (const char *told = ghostShown.Ran(seen, ghosts); *told && !attract && !unseen && !booting) {
                say(told);
            }
            if (ghostLog && ghostShown.On()) {
                fprintf(stderr, "ghost: frame %llu stage %d %s %lld ship %d,%d\n", static_cast<unsigned long long>(seen.frame), seen.stage,
                        ghostShown.Known() ? "at" : "-", static_cast<long long>(ghostShown.At(0)), seen.ship.x, seen.ship.y);
            }
            if ((replayRun.recording || replayRun.playing) && !frameTaken && board->frame > replayRun.start &&
                board->frame - replayRun.start <= replayRun.frames.size()) {
                ghosts.Keep(seen, board->frame - replayRun.start - 1, replayRun.playing);
            }
        }
        } // (not rewinding)
        frameCount++;
        if (std::find(loseGpuAt.begin(), loseGpuAt.end(), frameCount) != loseGpuAt.end()) {
            hw.gpu.TestLose();
        }
        port::TestCrashAt(frameCount); // (only with SPELUNKOMP_TEST_CRASH_AT_FRAME set: port/crash_log.h)
        if (frameCount % 300 == 0) {
            saveKept();
            saveFlash(false);
            saveScores();
        }
#ifdef __ANDROID__
        // (a phone's speed, in game.log every ten seconds: the frames the port ran a second, and the longest frame)
        {
            static uint64_t speedFrom = SDL_GetTicksNS(), speedFrames = 0, longest = 0, before = SDL_GetTicksNS();
            const uint64_t now = SDL_GetTicksNS();
            longest = std::max(longest, now - before);
            before = now;
            if (++speedFrames >= 600) {
                printf("speed: %.1f frames a second, longest frame %.1f ms\n", speedFrames * 1e9 / static_cast<double>(now - speedFrom),
                       longest / 1e6);
                speedFrom = now;
                speedFrames = longest = 0;
            }
        }
#endif

        // Run-ahead: the game run on unseen for the picture a few frames from now (the controls as they are), then put
        // back as it was
        // (a replay's jump forward: the last picture kept, and the loading screen only once it has been a while)
        if (!replayRun.skipTo) {
            jumpSince = {};
        } else if (jumpSince == std::chrono::steady_clock::time_point{}) {
            jumpSince = std::chrono::steady_clock::now();
        }
        if ((unseen || replayRun.skipTo) && !sideArtAt.count(frameCount) && !shots.count(frameCount) && !windowShots.count(frameCount) &&
            !gpuWindowShots.count(frameCount) && !(pictures && (unseen ? unseenFrames : board->frame) % 20 == 1)) {
            // (a side art moment is made even in a frame not shown, and a check's picture of one)
            hw.Sound().clear();
            if (unseen || std::chrono::steady_clock::now() - jumpSince > std::chrono::milliseconds(200)) {
                loading();
            }
            continue;
        }
        if (booting && !pictures && !shots.count(frameCount) && !sideArtAt.count(frameCount) && !windowShots.count(frameCount) && !ramDumps.count(frameCount) &&
            std::none_of(menuTests.begin(), menuTests.end(), [&](const MenuTest &t) { return t.frame == frameCount; })) {
            hw.Sound().clear();
            if (stopAfter && frameCount >= stopAfter && !waitingHost) {
                running = false;
            }
            loading(darkBoot()); // (the boot takes a few seconds even so)
            continue; // (straight to the title: the boot not shown; a check's picture of a frame of it still is)
        }
        // (nor stopped, a frame on at a time, slowed or faster: there the frame shown is the game's own, as cps2recomp's)
        const bool aheadMay = !(checkVideo || rewinding || unseen || booting || paused || replayRun.skipTo || speed != recomp::layout::kFull);
        const int ahead = aheadMay ? aheadSet() : 0;
        const bool wantPixels = (!useGpu && !shading) || pictures || shots.count(frameCount) || sideArtAt.count(frameCount);
        // (the score by stage is the game's own frame's: one ahead may show a score that is then not made)
        const port::StageScores::Reading scored = aheadTook ? aheadKept.took.scored : port::Gadgets::ReadScores(ThisGame(), *board, netOn);
        uint32_t aheadHeld[3] = {};
        const bool keepAhead = (ahead == 1 || ahead == 2) && !netOn && controls.Sample(aheadHeld) && aheadKeepable() &&
                               static_cast<int>(aheadKept.frames.size()) <= ahead;
        if (!keepAhead && !aheadKept.frames.empty()) {
            // (run-ahead 2's second frame still ahead, and now not to be kept: the board back to the game's own)
            hw.NetBack(aheadKept.frames.front().place);
            aheadForget();
        }
        bool aheadBegun = false;
        size_t aheadSound = 0; // (the sound before the frames ahead: theirs is never heard)
        std::vector<uint8_t> aheadShip; // (what the game kept of the ship put, before them)
        if (keepAhead) {
            // (the frames ahead run as the game's own, each kept before it is run, and the board left at the last:
            // aheadKept. Those still ahead from the last frame are kept as they are: their controls are these)
            while (static_cast<int>(aheadKept.frames.size()) < ahead) {
                aheadRun(aheadHeld);
            }
        } else if (ahead > 0) {
            uint16_t netShown[2] = {};
            if (!netOn || net->ShownFrame(netShown)) {
                aheadSound = hw.Sound().size();
                hw.BeginAhead();
                aheadShip = shipNow();
                aheadBegun = true;
                for (int i = 0; i < ahead; i++) {
                    uint32_t forcedNet[3];
                    const uint32_t *forcedWas = controls.forced;
                    if (netOn) {
                        const int me = net->Local();
                        const std::vector<int> &theirs = net->TheirFeatures();
                        forcedNet[0] = Autofire(netShown[0] & kBoardBits, board->frame, me == 0 ? features : theirs);
                        forcedNet[1] = Autofire(netShown[1] & kBoardBits, board->frame, me == 1 ? features : theirs);
                        forcedNet[2] = ((netShown[0] & port::kStartBit) ? kSysStart1 : 0u) | ((netShown[1] & port::kStartBit) ? kSysStart2 : 0u) |
                                       ((netShown[0] & port::kCoinBit) ? kSysCoin1 : 0u) | ((netShown[1] & port::kCoinBit) ? kSysCoin2 : 0u);
                        controls.forced = forcedNet;
                        controls.readThisFrame = false;
                    }
                    beforeFrame();
                    const uint64_t from = SDL_GetTicksNS();
                    hw.AheadFrame();
                    boardTime.ns += SDL_GetTicksNS() - from;
                    boardTime.count++;
                    if (netOn) {
                        controls.forced = forcedWas;
                    }
                }
            }
        }
        // What is written over the picture (the tools' notes), from the frame shown (with run-ahead, the frame ahead)
        {
            int canvasW = 0, canvasH = 0;
            canvasSize(canvasW, canvasH);
            hud.Begin(canvasW, canvasH, menuTurnNow(), compactMenu());
            hud.Opacity(overlayOpacity());
            overlayFont();
            hud.Size(overlaySize());
            if (paused) {
                hud.Note(stoppedWords().c_str()); // (a frame on: which it is)
            } else if (noteFrames > 0) {
                noteFrames--;
                hud.Note(note.c_str());
            }
            watchBar();
            // (what was pressed, while a replay plays: Replay controls' to say, not the player's own Input display)
            if (replayRun.playing ? features[FeatureIndex("replay_controls")] == 0 : features[FeatureIndex(ToolkitFeature::InputDisplay)] != 0) {
                hud.Inputs(board->inputs[0]);
            }
            if (const int readout = features[FeatureIndex(ToolkitFeature::SpeedReadout)]) {
                char words[40];
                if (readout == 2) {
                    // (the host's time as the last second's mean, changed once a second as the percentage is read)
                    if (frameCount % 60 == 0 || hostShown == 0) {
                        hostShown = hostTime.RecentMs();
                    }
                    snprintf(words, sizeof words, "%3u%%  HOST %.1f MS", (60 - lateFrames) * 100 / 60, hostShown);
                } else {
                    snprintf(words, sizeof words, "%3u%%", (60 - lateFrames) * 100 / 60);
                }
                hud.Corner(words);
            }
            if (lagOn() && !replaying && !replayRun.playing) {
                hud.Line(lagLine(ahead, features[FeatureIndex(ToolkitFeature::RunAhead)] == spelunk::kRunAheadAuto).c_str());
            }
            if ((replayRun.playing || replayRun.recording) && !replayCorner.empty()) {
                hud.Text(0.015f, 0.015f, -1, replayCorner); // (a replay's or recording's time, where Replay time or
                                                             // Recording time puts it: a corner)
            }
            if (fpsAt < features.size() && features[fpsAt]) {
                char words[16];
                snprintf(words, sizeof words, "%.0f FPS", fpsRate);
                hud.Text(0.985f, 0.015f, 1, words);
            }
            // (a picture of the game's own over the board's: a mode's counter)
            if (ThisGame().drawOver) {
                static std::vector<uint32_t> over, overTurned;
                over.assign(static_cast<size_t>(Hw::kWidth) * Hw::kHeight, 0);
                if (ThisGame().drawOver(*board, over)) {
                    int w = 0, h = 0;
                    Turn(over.data(), turnNow(), 1, overTurned, w, h);
                    hud.Under(overTurned, w, h);
                }
            }
            if (hitBoxesAt < features.size() && features[hitBoxesAt] && ThisGame().hitBoxes) {
                MarkHitBoxes(hud, *board, turnNow(), features);
            }
            if (ghostShown.On() && !netOn && !attract) {
                DrawGhost(hud, ghostShown, *board, turnNow(), rotate,
                          static_cast<port::GhostShown::Shows>(ghostShowsAt < features.size() ? features[ghostShowsAt] : 1));
            }
            // (the scoring readouts: the game's hidden counters, down the left side (1) or the right (2), under the
            // tools' notes and the FPS)
            if (const size_t at = FeatureIndex("readouts"); at < features.size() && features[at]) {
                const bool right = features[at] == 2;
                float y = 0.10f;
                for (const Readout &r : ThisGame().readouts) {
                    if (const std::string value = r.value(*board); !value.empty()) {
                        hud.Text(right ? 0.985f : 0.015f, y, right ? 1 : -1, std::string(r.name) + " " + value, 0xFFFFFFFFu, port::Hud::kReadout);
                        y += compactMenu() ? 0.06f : 0.045f; // (the large letters' rows: compactMenu)
                    }
                }
            }
            // (an alternative mode's readout: Dodge training's pattern and hits, over the boss's life bar, clear of the tools' notes)
            if (ThisGame().readout) {
                if (const std::string words = ThisGame().readout(*board); !words.empty()) {
                    hud.Text(0.5f, 0.036f, 0, words, 0xFFFFFFFFu, port::Hud::kReadout);
                }
            }
            // (hosting from the menu, the game the player's own meanwhile: the match's code to give; or why it stopped)
            if (waitingHost) {
                const std::string &code = waitingHost->code;
                hud.Text(0.5f, 0.955f, 0,
                         code.empty() ? recomp::i18n::TrFormat("HOSTING  UDP PORT {}", {std::to_string(hostSettings.port)})
                                      : recomp::i18n::TrFormat(waitingHost->Listed() ? "HOSTING  CODE {}  IN THE LOBBY" : "HOSTING  CODE {}", {code}),
                         0xFF78E660u);
            } else if (!netOn && tick < hostNoteUntil) {
                hud.Text(0.5f, 0.955f, 0, hostNote, 0xFF40FFFFu);
            }
            if (netOn) {
                auto on = [&](const char *name) { return FeatureIndex(name) < features.size() && features[FeatureIndex(name)] != 0; };
                netScreen.Match(hud, *net, localIn, on("online_ping"), on("online_delay"), on("online_hide_names"), tick, frameCount);
            }
            // (the gadgets beside the picture: port/gadgets.h)
            if (AnyGadget(features)) {
                int ow = 0, oh = 0;
                SDL_GetWindowSizeInPixels(window, &ow, &oh);
                // (a game that does not count towards the player's bests: not theirs alone, gone back in, slowed or gone on
                // by a frame at a time, an alternative mode's, or with a training feature that makes it easier)
                auto on = [&](const char *name) { return FeatureIndex(name) < features.size() && features[FeatureIndex(name)] != 0; };
                // (SPELUNK_COUNT_HELPED: a check's, whose played stages are out of harm)
                static const bool countHelped = getenv("SPELUNK_COUNT_HELPED") != nullptr;
                const bool helped = !countHelped && (netOn || replaying || replayRun.playing || rewinding || paused || speed < recomp::layout::kFull ||
                                    (ThisGame().readout && !ThisGame().readout(*board).empty()) || on("out_of_harm") || on("endless_ships") ||
                                    on("endless_bombs") || on("to_boss") || on("start_stage") ||
                                    std::any_of(ThisGame().easier.begin(), ThisGame().easier.end(), [&](const std::string &name) { return on(name.c_str()); }));
                if (gadgets.Frame(ThisGame(), *board, board->inputs[0], static_cast<int>((60 - lateFrames) * 100 / 60), place(), ow, oh, features,
                                  overlayOpacity(), menuTurnNow(), helped, &scored)) {
                    gadgetsStale = true;
                }
                saveBests();
            } else if (gadgets.Off()) {
                gadgetsStale = true;
            }
            followSideArt();
            const bool changed = hud.Changed();
            showWords(changed, paused, overlayStale || overlayLost);
            overlayStale = overlayLost = false;
        }

        // (a scene clip's frame: the picture as shown, run-ahead's too, taken apart; and what the clip's writers say)
        if (sceneExport.Recording()) {
            port::Scene scene;
            if (takeScene(scene, port::kSceneEntryMap)) {
                sceneExport.Frame(std::move(scene));
            } else {
                sceneExport.Missed();
            }
            hw.WantScene(sceneExport.Recording()); // (a new board at a reset told too; and its end)
        }
        if (std::string said; sceneExport.TakeSaid(said)) {
            say(said);
        }
        if (const auto it = sceneShots.find(frameCount); it != sceneShots.end()) {
            if (it->second) {
                sceneClip();
            } else {
                saveScene();
            }
        }
        turnPicture(wantPixels);
        if (pictures) {
            uint64_t h = 0xCBF29CE484222325ull;
            for (uint32_t p : picture) {
                h = (h ^ p) * 0x100000001B3ull;
            }
            fprintf(pictures, "%llu %016llx\n", static_cast<unsigned long long>(frameCount), static_cast<unsigned long long>(h));
        }
        if (const auto it = windowShots.find(frameCount); it != windowShots.end()) {
            windowShotNow = it->second;
        }
        if (const auto it = gpuWindowShots.find(frameCount); it != gpuWindowShots.end() && useGpu && !shading) {
            hw.gpu.SetWindowShot(it->second);
        }
        if (useGpu && !shading && !windowShotNow.empty()) {
            int shotW = 0, shotH = 0;
            canvasSize(shotW, shotH);
            hw.WindowShot(windowShotNow, turnNow(), shotW, shotH);
            windowShotNow.clear();
        }
        // Paced by the screen (full screen at an arcade monitor's mode, Keep the board's pace off, not online; at the
        // board's speed, not a check's run): the picture waits for the screen's refresh, and the frame delay then holds
        // the next frame, its controls read where the game reads them, as late before its refresh as the work allows
        const bool paced = !bfi.OwnsFullscreenMode() && arcade.Paced(window, arcadeChoices(), net != nullptr) && !fast &&
                           speed == recomp::layout::kFull && !(stopAfter && !realTime);
#ifdef __APPLE__
        // macOS WindowServer caps windowed/borderless Metal (SDL_GPU) at ~60-70 Hz even on a 120 Hz display;
        // true SDL_WINDOW_FULLSCREEN is required for 120 Hz+ Metal BFI (OpenGL/Shading reaches 120 Hz in both).
        const bool bfiBackendOk = shading != nullptr || !useGpu || ((SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0);
#else
        const bool bfiBackendOk = true;
#endif
        const bool bfiActive = !paced && bfiBackendOk && bfi.Cadence().active() && net == nullptr && !fast &&
                               speed == recomp::layout::kFull && !(stopAfter && !realTime) && !unseen && !booting;
        // (or the Display page's VSync, chosen: every picture waits for the screen's refresh, so it never tears)
        setVsync(paced || bfiActive || (vsyncAt < features.size() && features[vsyncAt]));
        arcade.WorkDone();
        const bool frameCounted = !paused && !menu.IsOpen();
        uint64_t frameWorkNs = 0;
        if (frameCounted) {
            const uint64_t workTo = SDL_GetTicksNS();
            frameWorkNs = workTo - workFrom;
            hostTime.Add(frameWorkNs, workTo);
        }
        if (bfiActive && bfiNeedBlack) {
            const port::BfiCadence &c = bfi.Cadence();
            for (int i = 0; i < c.black; i++) {
                presentBlack(false);
            }
            bfiNeedBlack = false;
        } else if (!bfiActive) {
            bfiNeedBlack = false;
        }
        presentPicture();
        if ((paced || bfiActive) && shading) {
            shading->Wait(); // (the screen's refresh is what paces the game)
        }
        fpsFrames++;
        {
            // (the FPS gadget's: the wall-clock time between presents, at the board's pace only; not the pause, the menu,
            // fast forward, a check's run as fast as it goes)
            // (a frame Early frame started before its turn: as if at its turn. The next keeps the board's clock, up to two
            // frames after it, and is not late)
            const uint64_t shownAt = SDL_GetTicksNS() + early.aheadNs;
            early.aheadNs = 0;
            const bool atPace = frameCounted && !fast && speed == recomp::layout::kFull && !unseen &&
                                !((stopAfter && !realTime && !netOn && !waitingHost));
            const double targetMs = std::chrono::duration<double, std::milli>(frameTime).count();
            gadgets.HostFrame(atPace && lastShownAt ? (static_cast<double>(shownAt) - static_cast<double>(lastShownAt)) / 1e6 : 0.0, targetMs, fpsRate,
                              atPace ? static_cast<double>(frameWorkNs) / 1e6 : 0.0);
            lastShownAt = atPace ? shownAt : 0;
        }
        if (const uint64_t now = SDL_GetTicksNS(); now - fpsFrom >= 500000000ull) {
            fpsRate = fpsFrames * 1e9 / static_cast<double>(now - fpsFrom);
            fpsFrom = now;
            fpsFrames = 0;
        }
        if (lag.pressedAt && !rewinding) {
            // (the frame that read the press is on its way to the screen)
            const double ms = static_cast<double>(SDL_GetTicksNS() - lag.pressedAt) / 1e6;
            lag.pressedAt = 0;
            if (ms >= 0 && ms < 250) {
                lag.portMs = lag.presses ? lag.portMs * 0.9 + ms * 0.1 : ms;
                lag.presses++;
            }
        }
        if (aheadBegun) {
            hw.EndAhead();
            shipBack(std::move(aheadShip));
            if (hw.Sound().size() > aheadSound) {
                hw.Sound().resize(aheadSound);
            }
        }
        // (run-ahead's Auto: its level for the frames from the next on, from this frame's time, port/auto_ahead.h. Only
        // here, between frames: the frames still ahead are kept or put back at the next as at a change in the menu)
        if (features[FeatureIndex(ToolkitFeature::RunAhead)] == spelunk::kRunAheadAuto) {
            if (!autoWas) {
                autoAhead.Reset();
                autoWas = true;
            }
            autoAhead.Cap(spelunk::AutoCap(hideable()));
            const double hostMs = static_cast<double>(frameWorkNs) / 1e6;
            bool changed = false;
            if (aheadCycle > 0) {
                static const int kCycle[] = {0, 2, 1, 0, 1, 2}; // (every change of level: 0-2, 2-1, 1-0, 0-1, 1-2, 2-0)
                changed = autoAhead.Force(kCycle[(frameCount / static_cast<uint64_t>(aheadCycle)) % 6], hostMs);
            } else if (frameCounted && aheadMay && !fast) {
                const double boardFrameMs = std::chrono::duration<double, std::milli>(Hw::kFrameTime).count();
                // Double-buffered OpenGL (Shading) with BFI must finish game work within one display refresh (8.33 ms
                // at 120 Hz) before presenting the black subframe; cap AutoAhead's budget so it never misses a refresh.
                autoAhead.SetFrameMs((bfiActive && shading && bfi.DisplayHz() > 0) ? (1000.0 / bfi.DisplayHz()) : boardFrameMs);
                const double inFrame = static_cast<double>(boardTime.ns - boardNsTop) / 1e6;
                const double each = boardTime.count > boardCountSeen
                                        ? static_cast<double>(boardTime.ns - boardNsSeen) / 1e6 / static_cast<double>(boardTime.count - boardCountSeen)
                                        : -1;
                changed = autoAhead.Frame(hostMs, std::max(0.0, hostMs - inFrame), each);
            }
            if (changed && aheadLog) {
                fprintf(stderr, "run-ahead auto: frame %llu: %s\n", static_cast<unsigned long long>(frameCount), autoAhead.Why());
            }
        } else {
            autoWas = false;
        }
        boardNsSeen = boardTime.ns;
        boardCountSeen = boardTime.count;
        // (a moment of the timeline is kept once the frame is on show, so keeping it never holds the picture up)
        if ((rewindOn || replayRun.playing) && !rewinding && (!timeline.Begun() || timeline.Frames() >= kMomentFrames)) {
            timed("keep", momentKeep);
        }

        if (audio && hw.SampleRate() != audioRate) {
            openAudio();
        }
        // Sound (docs/LAG.md's Sound): the frame's, handed to SDL the moment the frame is run. The game makes it at the
        // board's pace and the device takes it at its own, and the two clocks never quite agree: so the stream is played
        // a touch faster when sound piles up and a touch slower when it runs short (half a percent at most: not heard),
        // which keeps kAudioWaiting of it waiting as each frame's comes, no gaps and no growing delay. With more than
        // kAudioMost waiting (the game catching up after the host held it up) the frame's sound is left out. Slowed or
        // faster (the Speed row) it is played slower or faster by as much, as cps2recomp does; stopped, a frame on plays
        // its own frame's.
        const recomp::layout::Speed rate = recomp::layout::SpeedOf(speed);
        if (lateEvery > 0 && frameCount % static_cast<uint64_t>(lateEvery) == 0) {
            SDL_DelayNS(25000000);
        }
        if (audio && !muted && !fast && !unseen && !booting) {
            // (a device taking bigger blocks, Android's, needs more waiting: a block must find what it takes)
            const double audioBase = audioFrames > 256 ? 0.006 + audioFrames / 48000.0 : 0.010;
            const double kAudioWaiting = audioBase + audioMore, kAudioMost = std::max(0.045, kAudioWaiting + 0.035);
            const double bfiScale = bfiActive && bfi.Cadence().effectiveHz > 0 ? bfi.Cadence().effectiveHz / kArcadeBoard.rate : 1.0;
            const double pace = paused ? 1.0 : static_cast<double>(rate.frames) / rate.ticks * bfiScale;
            const double waiting = SDL_GetAudioStreamQueued(audio) / (2.0 * audioRate) / pace;
            const uint64_t audioNow = SDL_GetTicksNS();
            const bool gap = audioSteady > 60 && audioDryAt && audioNow > audioDryAt;
            audioSeen.empty += gap;
            if (gap) {
                audioMore = std::min(audioMore + 0.005, 0.030);
                audioClean = 0;
                if (audioLog) {
                    fprintf(stderr, "audio: frame %llu: ran dry, %.0f ms waits from now\n", static_cast<unsigned long long>(frameCount),
                            (audioBase + audioMore) * 1000);
                }
            } else if (audioMore > 0 && ++audioClean >= 3600) {
                audioMore = std::max(0.0, audioMore - 0.005);
                audioClean = 0;
            }
            if (waiting > kAudioMost) {
                audioSeen.dropped++;
            } else {
                const double trim = std::clamp((waiting - kAudioWaiting) * 0.5, -0.005, 0.005);
                SDL_SetAudioStreamFrequencyRatio(audio, static_cast<float>((1.0 + trim) * pace));
                soundFilter.Apply(hw.Sound().data(), hw.Sound().size(), features[soundFilterAt], audioRate);
                SDL_PutAudioStreamData(audio, hw.Sound().data(), static_cast<int>(hw.Sound().size() * 2));
            }
            audioDryAt = audioNow + static_cast<uint64_t>(SDL_GetAudioStreamQueued(audio) / (2.0 * audioRate) / pace * 1e9);
            audioSeen.least = std::min(audioSeen.least, waiting);
            audioSeen.most = std::max(audioSeen.most, waiting);
            audioSeen.sum += waiting;
            audioSeen.frames++;
            audioSteady = paused ? 0 : audioSteady + 1;
        } else {
            audioSteady = 0;
            audioDryAt = 0;
        }
        if (!soundLog.empty()) {
            static FILE *soundFile = fopen(soundLog.c_str(), "wb");
            if (soundFile && !hw.Sound().empty()) {
                fwrite(hw.Sound().data(), 2, hw.Sound().size(), soundFile);
                fflush(soundFile);
            }
        }
        if (audioLog && audioSeen.frames >= 60) {
            fprintf(stderr, "audio: frame %llu, waiting %.1f ms (least %.1f, most %.1f), %d left out, %d ran dry\n",
                    static_cast<unsigned long long>(frameCount), audioSeen.sum * 1000 / audioSeen.frames, audioSeen.least * 1000,
                    audioSeen.most * 1000, audioSeen.dropped, audioSeen.empty);
            audioSeen = {};
        }
        hw.Sound().clear();

        if (const auto it = ramDumps.find(frameCount); it != ramDumps.end()) {
            if (FILE *f = fopen(it->second.c_str(), "wb")) {
                fwrite(board->ram.data(), 1, board->ram.size(), f);
                fclose(f);
            }
        }
        if (const auto it = shots.find(frameCount); it != shots.end()) {
            WritePng(it->second.c_str(), turned.data(), static_cast<uint32_t>(turnedW), static_cast<uint32_t>(turnedH));
        }
        if (preview && !booting && (frameCount & 1) == 0 && turnedW > 0 && turnedH > 0 &&
            !previewOut.Write(turned.data(), static_cast<uint32_t>(turnedW), static_cast<uint32_t>(turnedH))) {
            running = false; // (the launcher has done with it)
        }
        for (auto [it, end] = sideArtAt.equal_range(frameCount); it != end; ++it) {
            // (a part of VRAM: the bitmap as the game holds it, turned as the screen is)
            std::vector<uint32_t> art;
            int artW = 0, artH = 0;
            port::SideArtMoment whole = *it->second;
            whole.x = whole.y = whole.w = whole.h = 0;
            const bool wantsVram = !it->second->vram.empty();
            const bool fromVram = wantsVram && hw.VramArt(it->second->vram, turnNow(), art, artW, artH);
            // (some of the board's layers: drawn alone, turned as the screen is, then cut as a whole picture is)
            std::vector<uint32_t> layers;
            const bool wantsLayers = !it->second->layers.empty();
            const bool fromLayers = wantsLayers && hw.LayerArt(it->second->layers, layers);
            if (fromLayers) {
                Turn(layers.data(), turnNow(), 1, art, artW, artH);
            }
            if (wantsVram && !fromVram) {
                fprintf(stderr, "side art: %s wants VRAM that is not there (a CV1000's alone)\n", it->second->file.c_str());
            } else if (wantsLayers && !fromLayers) {
                fprintf(stderr, "side art: %s wants layers this board does not draw apart (a PGM's, and Seibu's V30 boards')\n", it->second->file.c_str());
            } else if (fromLayers ? port::SaveSideArt(sideArtOut, *it->second, art, artW, artH) : (fromVram ? port::SaveSideArt(sideArtOut, whole, art, artW, artH) : port::SaveSideArt(sideArtOut, *it->second, turned, turnedW, turnedH))) {
                sideArtSaved++;
            } else {
                fprintf(stderr, "side art: %s not written\n", it->second->file.c_str());
            }
        }
        // (--setup-test: the menu's Set up buttons played with the events given, as a player would, and its panel shot)
        for (const SetupTest &test : setupTests) {
            if (test.frame != frameCount) {
                continue;
            }
            openMenu();
            startButtonSetup();
            for (size_t from = 0; from < test.events.size();) {
                const size_t comma = test.events.find(',', from);
                const std::string ev = test.events.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
                from = comma == std::string::npos ? test.events.size() : comma + 1;
                const auto key = [&](const std::string &name, bool down) {
                    SDL_Event k{};
                    k.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                    k.key.scancode = SDL_GetScancodeFromName(name.c_str());
                    if (k.key.scancode == SDL_SCANCODE_UNKNOWN) {
                        fprintf(stderr, "setup-test: no key %s\n", name.c_str());
                    }
                    buttonSetupEvent(k);
                };
                if (ev.compare(0, 1, "k") == 0 && ev.size() > 1) {
                    key(ev.substr(1), true);
                    key(ev.substr(1), false);
                } else if (ev.compare(0, 1, "d") == 0 && ev.size() > 1) {
                    key(ev.substr(1), true);
                } else if (ev.compare(0, 1, "b") == 0 && ev.size() > 1) {
                    SDL_Event g{};
                    g.gbutton.which = kTestPad;
                    g.gbutton.button = static_cast<Uint8>(SDL_GetGamepadButtonFromString(ev.c_str() + 1));
                    g.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
                    buttonSetupEvent(g);
                    g.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
                    buttonSetupEvent(g);
                } else if (ev.compare(0, 4, "shot") == 0) {
                    drawSetup();
                    const std::string file = test.prefix + "-" + ev.substr(4) + ".png";
                    WritePng(file.c_str(), shown.data(), static_cast<uint32_t>(frozenW), static_cast<uint32_t>(frozenH));
                } else if (ev.compare(0, 5, "proof") == 0 || ev.compare(0, 4, "feed") == 0) {
                    // (what the game makes of that key held: its own reading of the controls, with the bindings as they are now)
                    static bool keys[SDL_SCANCODE_COUNT];
                    memset(keys, 0, sizeof(keys));
                    const std::string name = ev.substr(ev[0] == 'p' ? 5 : 4);
                    keys[SDL_GetScancodeFromName(name.c_str())] = true;
                    const uint32_t bits = port::BoundBits(table, bindings, 0, keys, nullptr);
                    fprintf(stderr, "setup-test: %s held: the game is given controls 0x%03X of player 1\n", name.c_str(), bits);
                    if (ev[0] == 'f') {
                        held.push_back({frameCount + 1, 3, bits & 0x3FFu, 0});
                    }
                }
            }
            buttonSetup = recomp::sdl::ButtonSetup();
            menu.Close();
        }
        for (const MenuTest &test : menuTests) {
            if (test.frame != frameCount) {
                continue;
            }
            openMenu();
            int windowShotsTaken = 0;
            for (char k : test.keys) {
                // (w: the window as it is shown with the menu open, beside it what Side art shows then, written beside
                // the menu's shot as <shot>-window-N.png: --software)
                if (k == 'w') {
                    windowShotNow = test.shot + "-window-" + std::to_string(++windowShotsTaken) + ".png";
                    drawMenu();
                    followSideArt();
                    show(shown, frozenW, frozenH);
                    windowShotNow.clear();
                    continue;
                }
                if (k >= '0' && k <= '9') {
                    // (a finger's tap, half way across and at that tenth of the way down the window: the menu's taps)
                    int ow = 0, oh = 0;
                    SDL_GetWindowSizeInPixels(window, &ow, &oh);
                    drawMenu();
                    touch.Layout(ow, oh, place());
                    const float y = (static_cast<float>(k - '0') + 0.5f) / 10 * static_cast<float>(oh);
                    touch.Scripted(SDL_EVENT_FINGER_DOWN, ow / 2.0f, y);
                    touch.Scripted(SDL_EVENT_FINGER_UP, ow / 2.0f, y);
                    for (const recomp::Menu::Chosen &chosen : menuTaps) {
                        handleChosen(chosen);
                    }
                    menuTaps.clear();
                    if (!menu.IsOpen()) {
                        break;
                    }
                    continue;
                }
                // (h: a hotkey for the option chosen, k: F4 given as the key it asked for, g: the menu closed and F4 pressed in
                // the game, which says what it did on stderr)
                if (k == 'k' || k == 'g') {
                    SDL_Event f3{};
                    f3.type = SDL_EVENT_KEY_DOWN;
                    f3.key.scancode = SDL_SCANCODE_F4;
                    if (k == 'k') {
                        bool changed = false;
                        recomp::sdl::HotkeyListen(f3, menu, hotkeys, hotkeyIds, hotkeyTaken, changed);
                        if (changed && !settingsPath.empty()) {
                            recomp::Ini ini(settingsPath);
                            ini.load();
                            ini.set("menu", "hotkeys", hotkeys.Save());
                            ini.save();
                        }
                    } else {
                        menu.Close();
                        fprintf(stderr, "hotkey: %s\n", recomp::sdl::HotkeyPress(f3, menu, hotkeys, hotkeyIds).c_str());
                        break;
                    }
                    drawMenu();
                    continue;
                }
                const unsigned b = k == 'h' ? recomp::kMenuHotkey : k == 'u' ? recomp::kMenuUp : k == 'd' ? recomp::kMenuDown : k == 'l' ? recomp::kMenuLeft
                                 : k == 'r' ? recomp::kMenuRight
                                 : k == 'n' ? recomp::kMenuTabNext : k == 'p' ? recomp::kMenuTabPrev : k == 'c' ? recomp::kMenuConfirm : recomp::kMenuBack;
                drawMenu();
                handleChosen(menu.Buttons(b));
                if (!menu.IsOpen()) {
                    break;
                }
            }
            if (menu.IsOpen()) {
                drawMenu();
            }
            WritePng(test.shot.c_str(), shown.data(), static_cast<uint32_t>(frozenW), static_cast<uint32_t>(frozenH));
            menu.Close();
        }
        if (stopAfter && frameCount >= stopAfter && !unseen && (!waitingHost || frameCount >= stopAfter + 3600)) {
            running = false; // (a check's run ends once a game run unseen is where it was going; hosting from the menu,
                             // once the match has had its frames, or a minute on if nobody came)
        }
        if ((stopAfter && !realTime && !netOn && !waitingHost) || unseen || previewFast) {
            continue; // (checks run as fast as the machine goes, but --real-time's; an online match's at the board's speed)
        }
        if (bfiActive) {
            const port::BfiCadence &c = bfi.Cadence();
            for (int i = 1; i < c.lit; i++) {
                presentRepeat();
            }
            bfiNeedBlack = true;
            // Safeguard: if VSync did not block (e.g. window minimized/occluded or driver forced VSync off),
            // sleep out the remaining frame time so the game never runs away uncapped.
            const auto expected = std::chrono::nanoseconds(static_cast<int64_t>(1e9 / c.effectiveHz));
            const auto now = std::chrono::steady_clock::now();
            if (now - next < expected * 3 / 4) {
                std::this_thread::sleep_until(next + expected);
                next = std::chrono::steady_clock::now();
            } else {
                next = now;
            }
            continue;
        }
        if (paced) {
            arcade.Shown(); // (the frame delay's wait)
            next = std::chrono::steady_clock::now();
            continue;
        }
        if (fast || speed != recomp::layout::kFull) {
            arcade.Menu(); // (not the board's pace: nothing measured)
        } else {
            arcade.BoardPace(onArcade()); // (in an arcade mode, the rate as measured goes in the log)
        }
        next += fast ? frameTime / 6 : frameTime * rate.ticks / rate.frames;
        const auto now = std::chrono::steady_clock::now();
        if (next > now) {
            if (earlyFrameOn() && !fast && speed == recomp::layout::kFull) {
                // Early frame (port/early_frame.h): start the next frame as soon as the controls change (at most a
                // frame early, keeping the board's clock), and run an early frame again if chords arrive before due
                const auto earliest = next - frameTime;
                const auto slice = std::chrono::microseconds(500);
                for (auto at = now; at < next; at = std::chrono::steady_clock::now()) {
                    const bool due = at >= earliest;
                    if (due || early.pending) {
                        uint32_t sampled[3] = {};
                        const bool sampledOk = controls.Sample(sampled);
                        const uint64_t heldPacked = sampledOk ? port::PackEarlyControls(sampled[0], sampled[1]) : early.read;
                        const port::EarlyStep step = port::EarlyLook(early.before, early.read, heldPacked, early.pending, due, sampledOk && earlyMay());
                        if (step == port::EarlyStep::Again) {
                            const uint64_t amended = port::EarlyAmendedAll(early.before, early.read, heldPacked);
                            if (amended != early.read) {
                                uint32_t players[3] = {static_cast<uint32_t>(amended & 0xFFu),
                                                       static_cast<uint32_t>((amended >> 16) & 0xFFu), early.readPads[2]};
                                early.read = amended;
                                early.readPads[0] = players[0];
                                early.readPads[1] = players[1];
                                early.agains++;
                                const size_t soundBefore = hw.Sound().size();
                                if (netOn) {
                                    const uint16_t netCtrl = static_cast<uint16_t>((early.netRead & ~0xFFu) | (players[net->Local()] & 0xFFu));
                                    early.netRead = netCtrl;
                                    net->Amend(netGame, netCtrl);
                                    hw.Sound().resize(soundBefore);
                                } else {
                                    hw.EarlyBack();
                                    const uint32_t *forcedWas = controls.forced;
                                    controls.forced = players;
                                    controls.readThisFrame = false;
                                    beforeFrame();
                                    hw.BeforeFrame();
                                    board->RunFrame();
                                    hw.AfterFrame(false);
                                    if (!controls.readThisFrame) {
                                        controls.Read();
                                    }
                                    if (ThisGame().afterFrame) {
                                        ThisGame().afterFrame(*board, features);
                                    }
                                    controls.forced = forcedWas;
                                    hw.Sound().resize(soundBefore);
                                    if (attempt.size() > early.attemptSize) {
                                        attempt.back() = {{players[0], players[1], players[2]}, {}};
                                    }
                                    if (replayRun.recording && replayRun.frames.size() > early.replaySize) {
                                        replayRun.frames.back() = {{players[0], players[1], players[2]}, {}};
                                        ghosts.Keep(ghosts.Look(*board), replayRun.frames.size() - 1); // (run again: as it is now)
                                    }
                                }
                                bool amendAheadBegun = false;
                                size_t amendSound = 0;
                                if (ahead > 0) {
                                    uint16_t netShown[2] = {};
                                    if (!netOn || net->ShownFrame(netShown)) {
                                        amendSound = hw.Sound().size();
                                        hw.BeginAhead();
                                        amendAheadBegun = true;
                                        for (int i = 0; i < ahead; i++) {
                                            uint32_t forcedNet[3];
                                            const uint32_t *forcedWas = controls.forced;
                                            if (netOn) {
                                                const int me = net->Local();
                                                const std::vector<int> &theirs = net->TheirFeatures();
                                                forcedNet[0] = Autofire(netShown[0] & kBoardBits, board->frame, me == 0 ? features : theirs);
                                                forcedNet[1] = Autofire(netShown[1] & kBoardBits, board->frame, me == 1 ? features : theirs);
                                                forcedNet[2] = ((netShown[0] & port::kStartBit) ? kSysStart1 : 0u) | ((netShown[1] & port::kStartBit) ? kSysStart2 : 0u) |
                                                               ((netShown[0] & port::kCoinBit) ? kSysCoin1 : 0u) | ((netShown[1] & port::kCoinBit) ? kSysCoin2 : 0u);
                                                controls.forced = forcedNet;
                                                controls.readThisFrame = false;
                                            }
                                            beforeFrame();
                                            hw.AheadFrame();
                                            if (netOn) {
                                                controls.forced = forcedWas;
                                            }
                                        }
                                    }
                                }
                                turnPicture(wantPixels);
                                presentPicture();
                                if (amendAheadBegun) {
                                    hw.EndAhead();
                                    if (hw.Sound().size() > amendSound) {
                                        hw.Sound().resize(amendSound);
                                    }
                                }
                                boardNsSeen = boardTime.ns;
                                boardCountSeen = boardTime.count;
                            }
                            if (due) {
                                earlySettle();
                            }
                            continue;
                        }
                        if (due && early.pending) {
                            earlySettle();
                        }
                        if (step == port::EarlyStep::Start) {
                            early.frames++;
                            early.started = true;
                            early.aheadNs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(next - at).count());
                            break;
                        }
                    }
                    const auto to = std::min(next, std::chrono::steady_clock::now() + slice);
                    if (awake::Mode() >= 2 || (awake::Mode() == 1 && to > next - std::chrono::milliseconds(3))) {
                        awake::SpinWhile([&]() { return std::chrono::steady_clock::now() >= to; });
                    } else {
                        std::this_thread::sleep_until(to);
                    }
                }
            } else if (!aheadKept.frames.empty() && aheadEarlyOn) {
                waitAhead(next); // (the same, and the frames ahead run again early if the controls change)
            } else {
                awake::PaceUntil(next); // (slept, or the last of it spun: Processor between frames, port/keep_awake.h)
            }
        } else if (now - next > frameTime * 4) {
            next = now; // (fell behind: start again from now)
        }
    }
    earlySettle();
    if (early.frames) {
        fprintf(stderr, "early frame: %llu frames started early by a press (%llu amended)\n",
                static_cast<unsigned long long>(early.frames), static_cast<unsigned long long>(early.agains));
    }
    arcade.Close(); // (the desktop's mode as it was)
    sceneExport.StopClip(true); // (a scene clip still recording: its frames so far kept, its writers done before the end)
    if (net && netOn) {
        net->Leave();
        net->Report(true);
    }
    if (netHashes) {
        fclose(netHashes);
    }
    if (netLog) {
        fclose(netLog);
    }
    if (sideArtMaking) {
        SDL_KillProcess(sideArtMaking, true);
        SDL_DestroyProcess(sideArtMaking);
    }
    if (!sideArtOut.empty()) {
        // (all the moments' pictures, or the run failed: side-art.txt only for a whole set, so it is tried again)
        if (sideArtSaved != sideArtAt.size()) {
            fprintf(stderr, "side art: %zu of %zu pictures made\n", sideArtSaved, sideArtAt.size());
            return 1;
        }
        // (a pixel's shape: the picture as the player sees it is a 4:3 monitor's, stood up or not)
        const double shown = turnedH > turnedW ? 3.0 / 4.0 : 4.0 / 3.0;
        const double aspect = turnedW > 0 ? shown * turnedH / turnedW : 1.0;
        if (sideArtRun >= 0) {
            // (one run of several: its pictures, and their shape for the side-art.txt the first run's caller writes)
            if (FILE *f = fopen((sideArtOut + "/.pixel-shape").c_str(), "w")) {
                fprintf(f, "%.6f\n", aspect);
                fclose(f);
            }
            printf("side art: run %d, %zu pictures\n", sideArtRun, sideArtSaved);
            return 0;
        }
        port::FinishSideArt(sideArtOut, sideArtPlan, aspect);
        printf("side art: %zu pictures in %s\n", sideArtSaved, sideArtOut.c_str());
        return 0;
    }
    if (replayRun.playing) {
        replayStop(false); // (quitting in a replay: the player's board back first, so what is kept is the player's)
    }
    // The window's place and size for the next start: only from a window (not full screen, maximised, minimised or
    // hidden, where its rectangle is not the player's own), and written only when one of them changed
    if (keepWindow && window) {
        const SDL_WindowFlags flags = SDL_GetWindowFlags(window);
        if (!isFullScreen(window) && !(flags & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN))) {
            int x = 0, y = 0, w = 0, h = 0;
            SDL_GetWindowPosition(window, &x, &y);
            SDL_GetWindowSize(window, &w, &h);
            if (w >= port::kWindowLeast && h >= port::kWindowLeast) {
                recomp::Ini ini(settingsPath);
                ini.load();
                const std::string xs = std::to_string(x), ys = std::to_string(y);
                const std::string ws = std::to_string(w), hs = std::to_string(h);
                if (ini.get("window", "x") != xs || ini.get("window", "y") != ys || ini.get("window", "width") != ws ||
                    ini.get("window", "height") != hs || ini.get("window", "shape") != windowShapeNow) {
                    ini.set("window", "x", xs);
                    ini.set("window", "y", ys);
                    ini.set("window", "width", ws);
                    ini.set("window", "height", hs);
                    ini.set("window", "shape", windowShapeNow);
                    ini.save();
                }
            }
        }
    }
    saveKept();
    saveFlash(true);
    saveScores();
    stateSaver.Flush();
    gadgets.Over();
    saveBests();
    if (inputs) {
        fclose(inputs);
    }
    if (states) {
        fclose(states);
    }
    if (pictures) {
        fclose(pictures);
    }
    hostTime.Report(SDL_GetTicksNS());
#ifdef SPELUNK_SHADOW_TIMING
    // (the shadow check's runs of the game program, as the headless runner says it: port/headless.cpp)
    fprintf(stderr, "shadow: %llu events compared with the reference model, all the same; %llu poll-loop skips (%llu turns) the same as the turns run, "
            "%llu of them worked out all at once and the same turn by turn\n",
            static_cast<unsigned long long>(board->cpu.shadowEvents), static_cast<unsigned long long>(board->cpu.shadowSkips),
            static_cast<unsigned long long>(board->cpu.shadowSkipTurns), static_cast<unsigned long long>(board->cpu.shadowAtOnce));
#endif
    if (!aheadKept.frames.empty()) {
        hw.NetBack(aheadKept.frames.front().place); // (the game's own frame, for what is said and kept at the end)
        aheadForget();
    }
    replayStop(true); // (a replay being recorded is written as it is: quitting ends it)
    autoAhead.Report(stdout);
    if (aheadKept.kept + aheadKept.again) {
        printf("run-ahead: %llu frames kept, %llu run again\n", static_cast<unsigned long long>(aheadKept.kept),
               static_cast<unsigned long long>(aheadKept.again));
        if (aheadEarly) {
            printf("run-ahead: %llu times run again early, in the wait (%llu of them past the frame's time)\n",
                   static_cast<unsigned long long>(aheadEarly), static_cast<unsigned long long>(aheadEarlyLate));
        }
    }
    const int result = hw.Report();
    if (getenv("SPELUNK_REPORT_INPUT")) {
        fprintf(stderr, "input: %llu reads in %llu frames\n", static_cast<unsigned long long>(controls.reads), static_cast<unsigned long long>(frameCount));
    }
    return result;
}

// The features as the launcher has them (--list-features here, RecompListFeatures on Android: port/android.cpp), those
// it shows marked: kInLauncher's and kInBoth's. (Android's list once had none marked, so its launcher showed none of
// them, Slowdown among them: the user's testers, 2026-12-09)
std::string port::LauncherFeatureList() {
    std::vector<recomp::FeatureInfo> list = AllFeatures();
    for (recomp::FeatureInfo &f : list) {
        if (std::any_of(std::begin(kInLauncher), std::end(kInLauncher), [&f](const char *name) { return f.name == name; }) ||
            std::any_of(std::begin(kInBoth), std::end(kInBoth), [&f](const char *name) { return f.name == name; })) {
            f.flags |= recomp::kFeatureLauncher;
        }
    }
    return FeatureListFor(list);
}

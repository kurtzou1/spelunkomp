// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
// The toolkit's own features, after the game's and before the game program's (game.h)
#include "game.h"

#include <cctype>
#include <cstdio>
#include <set>

#include "../recomp-common/menu_turn.h"
#include "board_settings.h"
#include "romset.h"

namespace spelunk {

namespace {
    const std::vector<recomp::FeatureInfo> &ToolkitFeatures() {
        static const std::vector<recomp::FeatureInfo> features = [] {
        std::vector<recomp::FeatureInfo> all = {
            {"screen", "Display", "Rotate screen",
             "Turns the game and its menu, for a screen on its side. With CRT output on, the game is always on its side.",
             0, {"Upright", "Turned right", "Turned left"}},
            // (the menu, the tools' notes and the readouts turned with the picture for a monitor on its side:
            // recomp-common/menu_turn.h; port/main.cpp's menuTurnNow, port/hud.h)
            {"menu_orientation", "Display", recomp::turn::kTitle, recomp::turn::kDescription, 0, recomp::turn::Choices()},
            {"scaling", "Display", "Scaling",
             "How large the board's picture is shown. Whole pixels: the largest whole multiple of the board's 320 x 240 that "
             "fits the window, every pixel the same size and sharp, with a border. A fixed multiple: that size exactly (the "
             "largest that fits, if the window is smaller). Fill the window: as large as fits, with pixels of uneven sizes.",
             0, {"Whole pixels (largest that fits)", "Fill the window", "1x", "2x", "3x", "4x", "5x", "6x", "7x", "8x"}},
            // (shader: port/shading.h; its presets kShaderPresets in port/main.cpp, in shaders/ beside the program: the
            // same list and words as cps2recomp's Display page, with CRT Newpixie among the CRTs; tools/librashader.sh.
            // Your own's presets: recomp-common/own_shaders.h, and its own row under this one in the menu and the
            // launcher. Kept by name, kShaderIds (shader_id, and beside it shader = its number in the order of the
            // releases before the names, kShaderNumbered: CRT Newpixie was 13, after Your own), so the list's order
            // is free)
            {"shader", "Display", "Shader",
             "The picture drawn through one of RetroArch's shaders. CRT Geom: a curved arcade monitor. CRT "
             "Lottes and CRT Guest: flat monitors, sharp and bright. CRT Royale: the closest to a real "
             "monitor's glass and the slowest. CRT Light: lines and a faint mask, for a slow computer. "
             "CRT Newpixie: a light CRT look with chromatic aberration, ghosting, a little curvature and scanlines. "
             "Cathode (by Jeffrey Wilbur): a good slot-mask TV, which blends dithered shadows as one did. "
             "CRT DOS (by Retro Crisis, for a 4K screen): a sharp computer monitor, "
             "clean, dirty (softer, the colours bleeding) or with scanlines. "
             "Scanlines: the lines alone, light, strong, as an OSSC draws them, or dark (a black line "
             "between each two, best with Whole pixels). xBRZ and ScaleFX: the pixels' edges made smooth "
             "lines and curves. Your own: a .slangp preset of yours, chosen under Your own preset, from the "
             "shaders folder every game shares (the launcher's Open shaders folder opens it) or the game's "
             "own. The launcher chooses which of these the menu goes through. The picture's "
             "shape and size stay as set; the shader draws its pixels in place of Scaling.",
             recomp::kFeatureMenuChoices,
             {"Off", "CRT Geom", "CRT Lottes", "CRT Royale", "CRT Guest", "CRT Light", "CRT Newpixie",
              "Cathode", "CRT DOS: clean", "CRT DOS: dirty", "CRT DOS: scanlines", "Scanlines: light",
              "Scanlines: strong", "Scanlines: OSSC", "Scanlines: dark", "xBRZ", "ScaleFX", "Your own"},
             {kShaderIds, kShaderIds + kShaderCount},
             {kShaderNumbered, kShaderNumbered + sizeof kShaderNumbered / sizeof kShaderNumbered[0]}},
            // (kept by name. Vertical is the default again (the user, 2026-12-16: the lines should run as on the
            // cabinet); Auto, the default from #28 to 0.12.0's betas, took its id "auto" with it, so a file that says auto
            // (which is every file that never chose: the default was written out) is read by its number, 0, which has
            // always meant Vertical; Auto chosen from now on is "by-screen", which an older build reads as its own default)
            {"scanline_direction", "Display", "Scanline direction",
             "Which way a shader's lines run in a game made for a monitor on its side. Vertical (the default): as on the "
             "cabinet, whose monitor was turned on its side, so its lines run up and down the picture (the shader draws the "
             "board's picture as it sends it, and that is then stood up). Auto: as the screen is shaped. The picture stood "
             "up on a screen wider than tall, the lines run across it, as on an ordinary monitor; on a screen taller than "
             "wide (one turned on its side, a phone held upright) or As the cabinet, they run as on the cabinet. "
             "Horizontal: always the picture stood up first and then shaded, so the lines run across the screen. A game "
             "made for an upright monitor (Akai Katana, Deathsmiles) is the same any way.",
             0, {"Vertical", "Auto", "Horizontal"}, {"vertical", "by-screen", "horizontal"}, {"vertical", "horizontal"}},
            // (kept by name: before Auto the numbers were Off and the frames, 0 to 4, and they still are; Auto is written
            // with no number, which an older build reads as its default, Off. port/auto_ahead.h)
            {"run_ahead", kInputLatencyPage, "Run-ahead",
             "Takes out lag the game itself has. These games show the result of a press some frames after it; with run-ahead "
             "the port runs the game that many frames further each frame, unseen, and shows that picture, so the screen answers "
             "sooner. The game plays exactly the same (the same frames, scores and slowdown); only the picture is ahead. "
             "Never more frames than the game's own lag less one (the input lag readout finds it in play), so the first frame "
             "of a press is never skipped. Costs processor time, on the CV1000 with Slowdown on Arcade perfect a lot; Cave's "
             "68000 board and the PGM take any. Auto: as many as this machine has time for, from none to 3 (capped at what can "
             "be hidden): fewer as soon as frames start coming late, more again once a few seconds show the next fits. Online "
             "too, each player's own: the other player's moves in the frames ahead are guessed, and put right as they come.",
             0, {"Off", "Auto", "1 frame", "2 frames", "3 frames", "4 frames"}, {"off", "auto", "1", "2", "3", "4"},
             {"off", "1", "2", "3", "4"}},
            // (early_frame: port/early_frame.h, port/main.cpp)
            {"early_frame", kInputLatencyPage, "Early frame (experimental)",
             "A press or a release starts the game's next frame at once, instead of waiting for the board's next one: up to a "
             "frame (8 ms on average) taken off the input lag, beside what run-ahead takes. The frames after it keep the "
             "board's pace, so the game's speed is the same; the picture before the press is shown for less than a frame. "
             "What is pressed together, buttons and directions, is read together, as on the board. Online too, each player's "
             "own, where the input delay is 0. With VSync off only (with it on, the frame still waits for the screen).",
             0, {}},
            // (one_frame_less: machine/cave68k.cpp, sprites latched and layers drawn at the end of the frame;
            // machine/igs023.h, the list just latched drawn; machine/blitter.h, the window just drawn shown)
#if !defined(SPELUNK_SH2) && (!defined(SPELUNK_INTERPRETED_ONLY) || defined(SPELUNK_SEIBUV30)) && !defined(SPELUNK_SETA)
            // (not on Psikyo's SH-2 boards, or Seta's 68000 ones: their picture is the frame's own already, nothing to take off.
            // Of Seibu's boards only the two-V30 one has it: port/hw_seibuv30.h)
            {"one_frame_less", kInputLatencyPage, "One frame less (experimental)",
#if defined(SPELUNK_PGM)
             "The board holds the sprite list a game has made for a whole frame before it is shown. On, it is shown at once: "
             "a full frame (16.9 ms) less input lag at no extra processor cost, and the game itself runs identically. The "
             "sprites are then in step with the background, which on the board is a frame ahead of them. Not while Hit boxes "
             "are shown. Online too, each player's own.",
#elif defined(SPELUNK_TOAPLAN2)
             "The board copies the sprite list a game has made at the start of the next frame's blank, so the sprites the game "
             "writes during a frame are not shown until the next frame. On, the list is copied and drawn at the end of the "
             "frame instead: a full frame (16.8 ms) less input lag at no extra processor cost, and the game itself runs "
             "identically. Online too, each player's own.",
#elif defined(SPELUNK_PSIKYO)
             "The board copies the sprites a game has made at the start of the next blank, and shows them in the picture after. "
             "On, they are copied and drawn at the end of the frame instead: a full frame (16.7 ms) less input lag at no extra "
             "processor cost, and the game itself runs identically. The sprites are then in step with the background, which on "
             "the board is a frame ahead of them. Online too, each player's own.",
#elif defined(SPELUNK_SEIBUV30)
             "The board copies the sprites a game has made as the next frame begins, so they are shown a frame late. On, the "
             "picture is drawn at the end of the frame with the sprites just made: a full frame (16.8 ms) less input lag at "
             "little extra processor cost, and the game itself runs identically. Online too, each player's own.",
#elif defined(SPELUNK_TAITOF2)
             "The board's sprite chip reads the sprites a game has made during one frame, and shows them in the next. On, they are "
             "shown as soon as they are read: a full frame (16.7 ms) less input lag at no extra processor cost, and the game "
             "itself runs identically. The sprites are then a frame ahead of where the board has them against the background. "
             "Online too, each player's own.",
#elif defined(SPELUNK_LINDA)
             "The board copies the sprites a game has made at the start of the next blank, and shows them in the picture after. "
             "On, they are copied and drawn at the end of the frame instead: a full frame (16.7 ms) less input lag at no extra "
             "processor cost, and the game itself runs identically. The sprites are then in step with the background, which on "
             "the board is a frame ahead of them. Online too, each player's own.",
#elif defined(SPELUNK_CAVE68K)
             "The board normally latches the sprite list at the start of the frame, so the sprites the game writes during the "
             "frame are not shown until the next frame. On, the sprites are latched and drawn at the end of the frame instead: "
             "a full frame (17.4 ms) less input lag at no extra processor cost, and the game itself runs identically. Online "
             "too, each player's own.",
#else
             "The board draws each picture out of sight and shows it when the next frame starts. On, it is shown as soon as it "
             "is drawn: a full frame (16.7 ms) less input lag at no extra processor cost, with the same pictures, and the game "
             "itself runs identically. Online too, each player's own.",
#endif
             0, {}},
#endif
            // (port/keep_awake.h. The first choice, 0, is the default, Full, as Slowdown's On; each machine's own
            // online, port/netplay.cpp. Kept by name: before Full was the default, 0 was Light, the default, 1 Off and
            // 2 Full. An old 0, which a file has whenever another setting was changed, is read as Full, the default
            // now; Light is written with no number, which an older build reads as its default, Light. Off's id is
            // "rest": an id "off" is read as the first choice, recomp-common/settings.cpp)
            {"keep_awake", "Game", "Processor between frames",
             "Between frames this machine waits for the next, and its processor, idle meanwhile, can turn its clock down: the "
             "next frame's work then starts slow, and run-ahead's frames run again above all. Full: all the wait spent busy, "
             "for the most speed; it uses more power, and on a battery more of it. Light: only the last 3 ms before each "
             "frame are spent busy, which keeps the clock up on most machines (a Steam Machine's frames about a fifth "
             "quicker) and gives back battery life: on a Steam Deck, about 1.6 to 2.7 W less, with more frames late. "
             "With run-ahead at 2 frames or more, or Auto, Light is Full. Off: the processor rests as it will. The game plays exactly "
             "the same with any.",
             0, {"Full", "Light", "Off"}, {"full", "light", "rest"}, {"", "rest", "full"}},
            // (port/main.cpp's resumeAt: the choice's number is the seconds)
            {"resume_countdown", "Game", "Countdown after the menu",
             "When the menu closes (a state loaded, or only closed), the game waits this long with a countdown over it before "
             "it goes on, so you are ready. Off: it goes on at once.",
             0, {"Off", "1 second", "2 seconds", "3 seconds", "4 seconds", "5 seconds"}},
            {"input_lag", "Display", "Input lag readout",
             "At the bottom of the picture: how many frames the game itself takes to show a press (found in play, by running "
             "the next frames from one moment with the stick pushed and without, unseen, every few seconds), what run-ahead "
             "takes off that, the port's own time from a key or button going down to handing the frame with it to the screen, "
             "and the sum. Your screen's own delay comes on top. The game plays exactly the same with it on.",
             0, {}},
            {"fps_counter", "Display", "FPS counter",
             "The frames shown each second, in the top right corner: 60 on the CV1000, 59 on the PGM and Toaplan's "
             "second board, 57 on Cave's 68000 board, as the board's own screen. Fewer means this machine is not keeping up (run-ahead's frames, a heavy "
             "shader, a slow processor). The game's own slowdown is not counted here (the board's screen goes on at its "
             "rate): Speed readout shows that.",
             0, {}},
            // (as cps2recomp's display_vsync: port/main.cpp's setVsync; off, a frame is shown the moment it is done)
            {"display_vsync", "Display", "VSync",
             "Shows each frame on the screen's refresh, so the picture never tears. Off: each frame shown as soon as it's ready.",
             0, {}},
            // (as cps2recomp's: port/hud.h's kOverlayOpacity, the boxes behind the words and the words' own)
            {"overlay_opacity", "Display", "Overlay opacity",
             "How solid everything the port draws over the game's picture is: the training tools' readouts and notes, the "
             "input display, the speed, FPS and input lag readouts, the hit boxes, the scoring readouts, Dodge training's "
             "readout and online play's names and notes; and the gadgets' panels beside it. Soft is the default, Faint shows "
             "more of the picture, High contrast the most solid. The game's own graphics and the menu are as they are.",
             0, {"Soft", "Faint", "High contrast"}},
            // (port/hud.h: OverlaySizeOf)
            {"overlay_text", "Display", "Overlay text",
             "The size of what the port writes over the game: online play's names, chat and readings, and the FPS, speed and input lag "
             "readouts. A line that doesn't fit is drawn smaller.",
             0, {"Normal", "Large", "Extra large"}},
            // (recomp-common/overlay_letters.h)
            {"overlay_font", "Display", "Overlay font",
             "The letters of what the port writes over the game: Retro, square dots, or Smooth, the launcher's. "
             "An arcade monitor or a small window keeps the game's own dots.",
             0, {"Retro", "Smooth"}},
#ifdef __ANDROID__
            // (port/touch.h)
            {"touch_controls", "Controls", "Touch controls",
             "The game's buttons on the screen (and a stick, if Touch movement says), with Coin, Start and the menu: beside the picture with the phone "
             "held sideways, under it held upright. They go when a gamepad or a key is used, and come back at a touch; with "
             "nothing touched for a few seconds they are no longer drawn. Off: never shown.",
             0, {"On (until a gamepad is used)", "Off"}},
            {"touch_movement", "Controls", "Touch movement",
             "Follow the finger: no stick; put a finger down anywhere away from the buttons and the ship moves as it moves, "
             "the same distance on the screen, from where the ship is (not to under the finger, so the ship stays in sight), "
             "as some of Cave's own phone ports played. Stick: the stick on the screen, pushed where it is drawn.",
             0, {"Follow the finger", "Stick"}},
#endif
            {"practice_point", kTrainingPage, "Practice point",
             "Any place in the game kept to come back to. Set the point (the \\ key, a gamepad's right shoulder) and the game "
             "as it is that instant is kept in memory; go back to it (Backspace, the left shoulder) and it is there again at "
             "once, as often as you like: a pattern, a boss, a whole stage from its start. Replay (the ] key, a click of the "
             "right stick) shows your last attempt again from the point, and the controls are yours where it ends. The buttons "
             "can be changed on the launcher's Controllers page.",
             0, {}},
            {"rewind", kTrainingPage, "Rewind",
             "Hold the rewind button (R, a gamepad's left trigger) and the game runs backwards through its last minute or "
             "so; let go and play on from there. For taking a pattern again from just before it went wrong.",
             0, {}},
            // (port/main.cpp's rewindCountdownSeconds: the choice's number is an index into 0, 1, 3 and 5 seconds)
            {"rewind_countdown", kTrainingPage, "Countdown after rewind",
             "When you let go of rewind, the game waits this long with a countdown over it before it goes on from there, so "
             "you are ready. Off: it goes on at once.",
             0, {"Off", "1 second", "3 seconds", "5 seconds"}},
            {"fast_forward", kTrainingPage, "Fast forward",
             "Hold the fast forward button (Tab, a gamepad's right trigger) and the game runs several times as fast, without "
             "its sound: for getting through to the part you want to practise.",
             0, {}},
            {"input_display", kTrainingPage, "Input display",
             "The stick and the buttons as the game reads them, drawn in the corner of the picture.", 0, {}},
            // (1 was On when this was on or off: a file's 1 is On still)
            {"speed_readout", kTrainingPage, "Speed readout",
             "How fast the game itself is going, in the corner: 100% at full speed, less where it slows down (the frames of "
             "the last second in which the game was ready with a new picture). Slowdown is part of these games' scoring and "
             "survival; this shows where it is. With the host's time: beside it, how long this machine took to make each "
             "frame over the last second, in milliseconds. A board's frame is about 16.7 ms: a machine near or over that "
             "is too slow for the game, whose slowdown is then the machine's and not the board's.",
             0, {"Off", "On", "On, with the host's time"}},
#if !defined(SPELUNK_CAVE68K) || defined(SPELUNK_PGM)
            // (the PGM's programs are built with SPELUNK_CAVE68K too, a 68000 board: 0.10.1-beta.1 had this as #ifndef
            // SPELUNK_CAVE68K alone, and the PGM games had no Slowdown, so they ran without the board's waits)
            // (value 0 is Arcade perfect: the default, as the board is. The name was "board_slowdown" when it was off
            // unless chosen; a file that kept that one's 0 is not read as off now. The CV1000's and the PGM's are one
            // row, the same words and choices, so a collection's launcher shows one (recomp-common merges rows that
            // match); the PGM plays Light and Lighter as Arcade perfect, its waits costing little: port/hw_pgm.h)
            {"slowdown", "Game", "Slowdown",
             "Arcade perfect: the board's processor waits on its memory as on the board, so busy scenes slow down where "
             "and as much as on a board. Light and Lighter (the CV1000 games): nearly the same slowdown (within about 2% "
             "and 4.5% of a board) for a little over half and about 40% of the processor time, for a Steam Deck, a phone "
             "or an older PC; the PGM and Psikyo games play them as Arcade perfect. None: busy scenes run at full speed, faster than "
             "the board. Takes effect at once.",
             0, {"Arcade perfect", "None", "Light", "Lighter"}},
#endif
            // (each player's own, said in the hello; the host gives the sides from both: Netplay::Waiting, port/side_preference.h)
            {"online_side", "Online", "Preferred side",
             "The side you play in a match of two, hosting or joining. If only one player picks a side, they get it; if both "
             "pick the same one, it's chosen at random. With No preference on both, the host is player 1.",
             0, {"No preference", "Player 1", "Player 2"}},
            {"online_ping", "Online", "Ping",
             "In an online match, at the bottom of the picture: the time a packet takes to the other player's machine and back.",
             recomp::kFeatureEnhanced, {}},
            {"online_delay", "Online", "Input delay",
             "In an online match, at the bottom of the picture: how many frames each player's controls are held back (the "
             "host's choice, 2 unless said), which keeps the guesses rollback has to make few.",
             0, {}},
            {"online_hide_names", "Online", "Hide names",
             "In an online match, the two players' names are not shown at the bottom of the picture.", 0, {}},
            // (by name, after the ToolkitFeature list's: port/main.cpp)
            {"aspect", "Display", "Aspect",
             "The picture's shape. As the cabinet: the shape the game had on its 4:3 monitor (3:4 stood up). The PGM games "
             "(Dai-Ou-Jou, Ketsui, Espgaluda) draw 448 x 224 for that monitor, so their pixels are narrower than tall (Mazinger "
             "Z's 384 x 240 too); the other boards' pixels are square either way. Square pixels: every pixel of the board square, which shows the "
             "PGM games taller and narrower than the cabinet did. With Whole pixels, the picture's long side is a whole "
             "multiple of the board's pixels and the short side is made to the 4:3 shape.",
             0, {"As the cabinet (4:3)", "Square pixels"}},
            {"black_frame_insertion", "Display", "Black frame insertion",
             "Clears motion blur on a 120 Hz or faster screen (120, 180, 240, 360 Hz and up) by inserting pure black frames "
             "between each game frame, synced to the display's refreshes. Sharpest: one lit refresh and the rest black (1 lit, "
             "1 black at 120 Hz; 1 lit, 3 black at 240 Hz). Brighter: half the refreshes lit and half black on 180 Hz and faster "
             "screens (the same as Sharpest at 120 Hz). Full screen switches to the display's highest suitable refresh rate if "
             "the desktop is lower. Off on a 60 Hz screen, on an arcade monitor, and online.",
             0, {"Off", "Sharpest (1 lit frame)", "Brighter (half lit)"}},
            // (renderer: read once as the game starts, port/main.cpp; --software is Software whatever this says)
            {"renderer", "Display", "Renderer",
             "How the board's picture is drawn. GPU: by the graphics chip. Software: by the processor, as the board's own "
             "drawing is worked out (the reference the GPU's picture is checked against, pixel for pixel). The picture and "
             "the game are the same either way. Software is for a computer with small integrated graphics (Intel UHD or Iris, "
             "a low-end phone's GPU), where the GPU's drawing can be slower than the processor's. Changed in the game's menu, "
             "it is used when the game starts again.",
             0, {"GPU", "Software"}},
            {"boot", "Game", "Start",
             "Straight to the title: when the game starts, and when it is reset, the board's checks, the warning and the logos "
             "are run unseen and unheard, as fast as the machine goes, and the picture comes with the title. Nothing of the "
             "game is changed, only not shown. The whole boot: shown as the board does it. Straight, no loading screen: as the "
             "first, the picture black until the title.",
             0, {"Straight to the title", "The whole boot", "Straight, no loading screen"}},
#if !defined(SPELUNK_CAVE68K) && !defined(SPELUNK_SH2) && !defined(SPELUNK_INTERPRETED_ONLY)
            {"soundtrack", "Sound", "Music",
             "Your MP3s: in the music folder beside this game's settings.ini, name each file tune-N.mp3. "
             "For just one stage use tune-N-stage-S.mp3. A missing track plays the original music.",
             0, {"Arcade", "Your MP3s"}},
            {"music_volume", "Sound", "Music volume", "The board's music or your MP3s.", 0,
             {"100%", "90%", "80%", "70%", "60%", "50%", "40%", "30%", "20%", "10%", "Off"}},
            {"effects_volume", "Sound", "Effects volume", "Sound effects and voices.", 0,
             {"100%", "90%", "80%", "70%", "60%", "50%", "40%", "30%", "20%", "10%", "Off"}},
#elif defined(SPELUNK_CAVE68K)
            // (only the games whose music has voices of its own: game.cfg's music_voices; taken out of the rest below)
            {"music_volume", "Sound", "Music volume", "The board's music.", 0,
             {"100%", "90%", "80%", "70%", "60%", "50%", "40%", "30%", "20%", "10%", "Off"}},
            {"effects_volume", "Sound", "Effects volume", "Sound effects and voices.", 0,
             {"100%", "90%", "80%", "70%", "60%", "50%", "40%", "30%", "20%", "10%", "Off"}},
#endif
            // (sound_filter: port/sound_filter.h, in the frontend; only what is heard, so it is each player's own online)
            {"sound_filter", "Sound", "Sound filter",
             "Softens the board's sound: what the sound chips hand over can be harsh in the treble, a hiss and grit that "
             "headphones and good speakers bring out (the board's own amplifier took some of it away). Soft takes off the "
             "harshest of it; Softer, more, for a warmer sound. Off: the sound as the chips make it. The game plays exactly "
             "the same either way.",
             0, {"Off", "Soft", "Softer"}},
            // (the Scene export page's Record clip: port/scene.h, port/main.cpp's sceneClip; only what is saved here)
            {"scene_clip_length", "Scene export", "Clip length", "How long Record clip records for.", 0,
             {"3 seconds", "5 seconds", "10 seconds"}},
            // (the Replays page's: port/main.cpp's ReplayRun; which file Record replay and Play replay use, their own
            // slots, not the save states')
            {"replay_slot", "Replays", "Replay slot", "Which replay Record replay records into and Play replay plays.", 0,
             [] {
                 std::vector<std::string> slots; // (1 to 99, as the save states' Slot)
                 for (int i = 1; i <= 99; i++) {
                     slots.push_back(std::to_string(i));
                 }
                 return slots;
             }()},
            // (port/main.cpp's replayCorner: only where a replay's clock is drawn, nothing of the game)
            {"replay_clock", "Replays", "Replay time",
             "While a replay plays, how far into it you are and how long it is: in a box at the top in the middle, in the "
             "top left corner, or not shown. Its keys are shown at its start either way.",
             0, {"Top", "Corner", "Off"}},
            // (only whether a replay's controls are drawn, nothing of the game)
            {"replay_controls", "Replays", "Replay controls",
             "While a replay plays, the stick and buttons that were pressed, over the picture. The Controls gadget is apart "
             "from this.",
             0, {"On", "Off"}},
            // (port/main.cpp's replayCorner too: only where a recording's clock is drawn, nothing of the game or the replay)
            {"record_clock", "Replays", "Recording time",
             "While Record replay records, how long it has been recording: in a box at the top in the middle, in the top "
             "left corner, or not shown. That it began and that it ended are shown either way.",
             0, {"Top", "Corner", "Off"}},
        };
        // (port/ghost_shown.h: only drawn over the picture, nothing of the game)
        if (ThisGame().hitBoxes && ThisGame().stage) {
            // (the menu's row lists the ghosts there are, by name: port/main.cpp; On: the one chosen last)
            all.push_back({"ghost", "Replays", "Ghost",
                           "A recorded run's ship over your game, in step with you: one from the ghosts folder, or a replay slot's. An older "
                           "replay gets its ghost once played to its end. Not online.",
                           0, {"Off", "On"}});
            all.push_back({"ghost_from", "Replays", "Ghost: start at",
                           "The stage of the ghost's run that Play against the ghost begins at.", 0,
                           {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"}});
            all.push_back({"ghost_shows", "Replays", "Ghost shows",
                           "The ghost's ship alone; its path, bombs and lost ships too; or its shots as well.", 1,
                           {"Ship only", "Ship and path", "Everything"}});
        }
#ifdef SPELUNK_CAVE68K
        if (!MusicVoices()) {
            std::erase_if(all, [](const recomp::FeatureInfo &f) { return f.name == "music_volume" || f.name == "effects_volume"; });
        }
#endif
        return all;
        }();
        return features;
    }
} // namespace

namespace {
    std::vector<recomp::FeatureInfo> &ProgramFeatures() {
        static std::vector<recomp::FeatureInfo> features;
        return features;
    }
} // namespace

const std::vector<GadgetFeature> &GadgetFeatures() {
    static const std::vector<GadgetFeature> list = [] {
        std::vector<GadgetFeature> out;
        const char *const kAbout = " A panel beside the picture, in the space a wide window leaves at its sides; none when "
                                   "the picture fills the window's width. Only read, never written: the game runs as it does "
                                   "without it.";
        for (const Gadget &g : ThisGame().gadgets) {
            // (its name from its title: "BULLET SPEED" gadget_bullet_speed, its row's title "Bullet speed")
            std::string name = "gadget_", title;
            for (const char *c = g.title; *c; c++) {
                const unsigned char u = static_cast<unsigned char>(*c);
                name += std::isalnum(u) ? static_cast<char>(std::tolower(u)) : '_';
                title += title.empty() ? static_cast<char>(*c) : static_cast<char>(std::tolower(u));
            }
            out.push_back({name, title, "What the game keeps and does not show, read from its memory as it plays." + std::string(kAbout)});
        }
        if (ThisGame().gadgets.empty() && !ThisGame().readouts.empty()) {
            out.push_back({"gadget_counters", "Counters", "The game's scoring readouts, the counters it keeps and does not show, in one panel." + std::string(kAbout)});
        }
        if (ThisGame().score && ThisGame().stage) {
            out.push_back({"gadget_score_by_stage", "Score by stage", "The score each stage of the game being played made, and the total." + std::string(kAbout)});
        }
        out.push_back({"gadget_speed", "Speed graph",
                       "The game's own speed over the last half minute: where it slows down (the board's slowdown, part of these "
                       "games' scoring and survival)." + std::string(kAbout)});
        out.push_back({"gadget_fps", "FPS graph",
                       "This machine's frame rate over the last half minute: the longest time between two frames shown in each "
                       "eight, against the board's frame, red where a frame came late, and the rate as a number. The game's own "
                       "slowdown is the Speed graph's, not this one's." + std::string(kAbout)});
        out.push_back({"gadget_frame_time", "Frame time graph",
                       "How long this machine works on each frame, in milliseconds, as bars against the time the board's "
                       "screen gives one (the line): green with time to spare, yellow, then red where frames begin to drop. "
                       "The FPS graph shows a frame once it is late; this shows how near it is. It is the processor's time: "
                       "where the graphics chip is what falls behind, the late frame is marked red over the line." + std::string(kAbout)});
        out.push_back({"gadget_controls", "Controls", "Player 1's stick and buttons held." + std::string(kAbout)});
        return out;
    }();
    return list;
}

bool AnyGadget(const std::vector<int> &values) {
    for (const GadgetFeature &g : GadgetFeatures()) {
        if (const size_t at = FeatureIndex(g.name); at < values.size() && values[at]) {
            return true;
        }
    }
    return false;
}

void AddProgramFeatures(std::vector<recomp::FeatureInfo> features) {
    ProgramFeatures().insert(ProgramFeatures().end(), features.begin(), features.end());
}

const std::vector<recomp::FeatureInfo> &AllFeatures() {
    static const std::vector<recomp::FeatureInfo> all = [] {
        std::vector<recomp::FeatureInfo> list = ThisGame().features;
        if (!ThisGame().readouts.empty()) {
            // (a choice of side, Off and Left the old off and on: a settings file from before means the same)
            list.push_back({"readouts", kTrainingPage, "Scoring readouts",
                            std::string("The counters the game keeps and does not show, read from its memory as it plays. Shown down "
                                        "the left or the right of the picture, clear of the game's own counters on the other: ") +
                                (ThisGame().readoutsWhat ? ThisGame().readoutsWhat : "") + ".",
                            0, {"Off", "Left", "Right"}});
        }
        // (the gadgets, each on or off by itself on the Gadgets page: the game's own, then every game's, in the order
        // port/gadgets.h draws them; GadgetFeatures)
        for (const GadgetFeature &g : GadgetFeatures()) {
            list.push_back({g.name, kGadgetsPage, g.title, g.description, 0, {}});
        }
#ifndef __ANDROID__
        // (port/side_art.h: the game's own pictures, made from the player's ROM set by the game program)
        list.push_back({"side_art", kSideArtPage, "Side art",
                        "What fills the space beside the picture: the game's own pictures (its title screen, and in some games "
                        "the pictures between its stages), its cover, or a blur of the game itself. On: one each side. Split: one picture across both sides, its left half "
                        "on the left and its right half on the right. Made from your ROM set by the launcher's Tools > Make side art "
                        "(every game's at once; never by the game as it plays), kept in the game's folder (side-art/); your own left.png, right.png or split.png there is "
                        "shown instead. Covers are the launcher's (Tools > Covers). Blurred game: no pictures needed, in any game: each side shows the game's own picture as "
                        "it plays, enlarged to cover the side, blurred and dimmed, never over the picture (drawn by the "
                        "graphics card, nothing read back: no lag). With the gadgets on too, each picture fits below their panels "
                        "(Blurred game: they are drawn over it).",
                        0, {"Off", "On", "Split", "Blurred game"}});
        // (how wide Blurred game's blur is: port/backdrop.h's BackdropDivisor; changed live, as Side art is)
        list.push_back({"side_art_blur", kSideArtPage, "Side art blur",
                        "With Side art on Blurred game: how blurred the sides are. Medium: the game still made out behind "
                        "the blur. Light: half as blurred, the game plainer. Heavy: twice as blurred, its shapes soft.",
                        0, {"Medium", "Light", "Heavy"}});
        list.push_back({"side_art_size", kSideArtPage, "Side art size",
                        "Fit: each picture whole, as large as fits, over a blurred copy of itself. Fill: made as large as "
                        "fills the side, cut where it is larger.",
                        0, {"Fit", "Fill"}});
        {
            // (the game's pictures by name: game.cfg's side_art_N)
            recomp::FeatureInfo pick{"side_art_picture", kSideArtPage, "Side art picture",
                                     "Which picture: as the game has them (the first on the left, the second on the right; "
                                     "Split: the first), one of them for both sides, Cover: the cover the launcher shows for "
                                     "the game, on both sides; or Two covers: its next cover on the right, where it has more than one.",
                                     0, {"As the game has them"}, {"game"}};
            std::vector<std::string> names;
            int stages = 0;
            std::set<int> stageNumbers;
            for (int i = 1; i <= 32; i++) {
                const std::string moment = GameConfigValue(("side_art_" + std::to_string(i)).c_str());
                if (!moment.empty()) {
                    std::string name = moment.substr(0, moment.find('|'));
                    while (!name.empty() && name.back() == ' ') {
                        name.pop_back();
                    }
                    // ("Stage 2 b" and "Stage 2 c" are more pictures of stage 2, not more stages)
                    int number = 0;
                    if (name.rfind("Stage ", 0) == 0 && sscanf(name.c_str() + 6, "%d", &number) == 1 && stageNumbers.insert(number).second) {
                        stages++;
                    }
                    names.push_back(name);
                }
            }
            // (Follow the stage: where the game's facts say the stage played and it has pictures of two stages or more.
            // There it is the first choice, the default, and the choices are kept by name (side_art_picture_id): the
            // numbers of before are read as they were, but for 0, which was the default and is read as the default now)
            if (stages >= 2 && ThisGame().stage && ThisGame().stageFollowed) {
                pick.choices.insert(pick.choices.begin(), "Follow the stage");
                pick.description = "Which picture: Follow the stage, the stage's own picture while it is played (the game's "
                                   "order between them); as the game has them (the first on the left, the second on the "
                                   "right; Split: the first); one of them for both sides; Cover: the cover the launcher "
                                   "shows for the game, on both sides; or Two covers: its next cover on the right, where it has "
                                   "more than one.";
                pick.ids = {"follow", "game"};
                pick.numbered = {"follow", "follow"};
            }
            // (kept by name in every game: where there is no Follow the stage the numbers of before are the ids' own order)
            for (const std::string &name : names) {
                std::string id = "picture-";
                for (const char c : name) {
                    id += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : '-';
                }
                pick.ids.push_back(id);
                if (!pick.numbered.empty()) {
                    pick.numbered.push_back(id);
                }
            }
            pick.choices.insert(pick.choices.end(), names.begin(), names.end());
            // (the game's covers, recomp-common/game_covers.h: port/main.cpp reads the last two choices as these)
            pick.choices.insert(pick.choices.end(), {"Cover", "Two covers"});
            pick.ids.insert(pick.ids.end(), {"cover", "covers"});
            list.push_back(pick);
        }
#endif
        // (the Board page's, from game.cfg, after the game's own; the Controls page's autofire after the toolkit's:
        // runtime/board_settings.h)
        const std::vector<recomp::FeatureInfo> board = BoardSettingFeatures(), autofire = AutofireFeatures();
        list.insert(list.end(), board.begin(), board.end());
        // (a game whose attract show has today's ranking, made anew at power on: runtime/todays_ranking.h)
        if (!GameConfigValue("todays_ranking").empty()) {
            list.push_back({"todays_ranking", "Board", "Today's ranking from kept",
                            "The game's attract show and title have today's ranking, which the board makes anew from the "
                            "game's own names and scores at every power on (the ranking it keeps is in its test menu). On: "
                            "today's begins as the kept one, your own scores and names, at power on and at Reset. Off: as the "
                            "board. Not in an online match, a replay, or after a save state is loaded.",
                            recomp::kFeatureOwn, {}});
        }
#ifdef __ANDROID__
        // (Auto shot's, port/touch.h: for a game whose first button is its shot (or its shot one way: Deathsmiles' Shot
        // left; or that says what is fired: touch_auto_shot_fires), with a bomb: the button named Bomb, wherever it is,
        // or the one game.cfg's touch_auto_shot_bomb names, as ESP Ra.De.'s Guard barrier; or the big button pressing
        // the first two together, touch_auto_shot_both, Sol Divide's Magic)
        const std::string buttons = "|" + GameConfigValue("buttons") + "|";
        const bool bomb = buttons.find("|Bomb|") != std::string::npos || !GameConfigValue("touch_auto_shot_bomb").empty() ||
                          !GameConfigValue("touch_auto_shot_both").empty();
        const bool shot = buttons.rfind("|Shot|", 0) == 0 || buttons.rfind("|Shot left|", 0) == 0 ||
                          !GameConfigValue("touch_auto_shot_fires").empty();
        if (ThisGame().hitBoxes && shot && bomb) {
            list.push_back({"touch_profile", "Controls", "Touch profile",
                            "Arcade uses Touch movement and the game's buttons. Auto shot follows your finger and fires "
                            "while your ship is in play. Tap FOCUS for held Shot, then RAPID to switch back. FOCUS and "
                            "Bomb are one over the other at the left (Auto shot buttons) and Menu in the middle; Full "
                            "auto has no button, the profile fires it. Other buttons still work as usual.",
                            0, {"Arcade", "Auto shot"}});
            // (port/touch.h's FingersOnly, for a game with a shot and a bomb and no more to press)
            if (!GameConfigValue("touch_fingers_only").empty()) {
                list.back().description += " Fingers only is Auto shot with no FOCUS and no BOMB on show: the first finger "
                                           "steers and fires, and nothing is fired without one. A second finger on the "
                                           "picture is Bomb; under or beside it, FOCUS, until the next tap, or while held. The room "
                                           "about the picture says which it is, RAPID or FOCUS.";
                list.back().choices.push_back("Fingers only");
            }
            list.push_back({"touch_buttons", "Controls", "Auto shot buttons",
                            "Where Auto shot puts FOCUS/RAPID and BOMB, one over the other: at the left, your right hand "
                            "steering the ship, or at the right, your left hand steering it (Coin and Start then at the left).",
                            0, {"Left", "Right"}});
        }
        // (port/touch.h's Direct: a game that can put its ship where the finger says)
        if (ThisGame().hitBoxes && ThisGame().moveShip) {
            list.push_back({"touch_direct", "Controls", "Touch movement 1:1",
                            "The ship moves exactly as your finger moves, as far and as fast, as in Cave's own phone ports: "
                            "it is put there each frame, not steered at the game's own speed. Easier than the board, so off "
                            "unless chosen. Not online, where the finger is followed as ever. A replay, and a practice point's "
                            "of the last attempt, play it as it was.",
                            0, {}});
        }
#endif
        list.insert(list.end(), ToolkitFeatures().begin(), ToolkitFeatures().end());
        list.insert(list.end(), autofire.begin(), autofire.end());
        list.insert(list.end(), ProgramFeatures().begin(), ProgramFeatures().end());
        return list;
    }();
    return all;
}

size_t FeatureIndex(ToolkitFeature feature) {
    // (by name: the list has features only some builds have, touch_controls on Android, slowdown not on Cave's 68000
    // board, so a place in it is not the enum's)
    static const char *const kNames[] = {"screen", "scaling", "shader", "scanline_direction", "run_ahead", "early_frame",
                                         "one_frame_less", "input_lag", "practice_point", "rewind", "fast_forward",
                                         "input_display", "speed_readout", "slowdown"};
    static_assert(sizeof kNames / sizeof kNames[0] == static_cast<size_t>(ToolkitFeature::Slowdown) + 1);
    static const std::vector<size_t> at = [] {
        std::vector<size_t> list;
        for (const char *name : kNames) {
            list.push_back(FeatureIndex(std::string(name)));
        }
        return list;
    }();
    return at[static_cast<size_t>(feature)];
}

size_t FeatureIndex(const std::string &name) {
    for (size_t i = 0; i < AllFeatures().size(); i++) {
        if (AllFeatures()[i].name == name) {
            return i;
        }
    }
    return AllFeatures().size();
}

bool FeatureTakes(size_t at, int value) {
    const recomp::FeatureInfo &feature = AllFeatures()[at];
    const int count = static_cast<int>(feature.choices.size());
    if (count == 0 || (value >= 0 && value < count)) {
        return true;
    }
    fprintf(stderr, "%s has no value %d. It takes:\n", feature.name.c_str(), value);
    for (int i = 0; i < count; i++) {
        fprintf(stderr, "  %d  %s\n", i, feature.choices[static_cast<size_t>(i)].c_str());
    }
    return false;
}

} // namespace spelunk

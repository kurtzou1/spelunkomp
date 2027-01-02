# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
cmake_minimum_required(VERSION 3.20)
project(spelunkomp CXX)
# (Windows: the programs' icon, a resource script, recomp_icon below)
if(WIN32)
  enable_language(RC)
endif()
# The icon in a Windows program (assets/icon/icon.ico: recomp-common tools/make_icons.sh), Explorer's and the task bar's
function(recomp_icon target)
  if(WIN32)
    set(rc "${CMAKE_BINARY_DIR}/icon.rc")
    if(NOT EXISTS "${rc}")
      file(WRITE "${rc}" "1 ICON \"${CMAKE_SOURCE_DIR}/assets/icon/icon.ico\"\n")
    endif()
    target_sources(${target} PRIVATE "${rc}")
    set_property(SOURCE "${rc}" APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/assets/icon/icon.ico")
  endif()
endfunction()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
add_compile_options(-Wall -Wextra -Wno-unused-parameter)
# (Android: every library goes into a game's shared library, lib<id>.so; its calls of its own functions are not
# interposed: below, where the game is made)
if(ANDROID)
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
  add_compile_options(-fno-semantic-interposition)
endif()

find_package(ZLIB REQUIRED)
# (the ROM sets' .zip and .7z: recomp-common/archive.h)
include(recomp-common/archive.cmake)

# The boards' code. Each game's program is built from the board it runs on (game.cfg's hardware =), and the board is
# chosen as the code is compiled (SPELUNK_CAVE68K and the rest: machine/board.h), so the boards' code is compiled once
# for each board (and screen width) a build has games of, not once for each game: a build of every game (GAMES, below)
# compiles it nine times, not sixty. A game's own libraries are made of those objects, as each game's were before, so
# each program is linked from the same objects in the same order as when it was built on its own.
set(SPELUNK_MACHINE_SOURCES
  machine/sh3.cpp
  machine/blitter.cpp
  machine/cv1000.cpp
  machine/ymz770.cpp
  machine/amm_decoder.cpp
  runtime/romset.cpp
  runtime/dispatch.cpp
  runtime/timeline.cpp
  # Cave's 68000 boards
  machine/m68k.cpp
  machine/m68k_020.cpp
  machine/cave68k.cpp
  machine/cave_video.cpp
  machine/ymz280b.cpp
  machine/okim6295.cpp
  machine/eeprom93c46.cpp
  # (Mazinger Z's and Air Gallet's sound side: a Z80, and ymfm's YM2203 and YM2151)
  machine/cave_z80.cpp
  third_party/ymfm_opn.cpp
  third_party/ymfm_ssg.cpp
  third_party/ymfm_adpcm.cpp
  third_party/ymfm_opm.cpp
  runtime/recomp68k.cpp
  # IGS's PGM board (a 68000 too)
  machine/pgm.cpp
  machine/arm7.cpp
  runtime/recomp_arm.cpp
  machine/pgm_crypt.cpp
  machine/igs023.cpp
  machine/ics2115.cpp
  machine/z80.cpp
  runtime/recomp_z80.cpp
  runtime/recomp_v30.cpp
  runtime/recomp_v25.cpp
  runtime/romset_pgm.cpp
  # Toaplan's second board (Raizing's and Eighting's games too: a 68000, the GP9001, a Z80 for sound)
  machine/toaplan2.cpp
  machine/toaplan2_batrider.cpp
  machine/toaplan2_batsugun.cpp
  machine/toaplan2_truxton2.cpp
  machine/toaplan2_fixeight.cpp
  # (Batsugun's board: a NEC V25 for sound and the switches)
  machine/v25.cpp
  machine/gp9001.cpp
  runtime/romset_toaplan2.cpp
  # Psikyo's first boards (a 68EC020, and a Z80 for sound with a YM2610 or a YMF278B)
  machine/psikyo.cpp
  machine/psikyo_video.cpp
  machine/psikyo_sound.cpp
  runtime/romset_psikyo.cpp
  # Taito's F2 board (a 68000, and a Z80 for sound with a YM2610)
  machine/taitof2.cpp
  machine/taitof2_video.cpp
  machine/taitof2_sound.cpp
  runtime/romset_taitof2.cpp
  third_party/ymfm_opl.cpp
  third_party/ymfm_pcm.cpp
)
set_source_files_properties(third_party/ymfm_opn.cpp third_party/ymfm_ssg.cpp third_party/ymfm_adpcm.cpp third_party/ymfm_opm.cpp
                            third_party/ymfm_opl.cpp third_party/ymfm_pcm.cpp
                            PROPERTIES COMPILE_OPTIONS "-w")
option(SHADOW_TIMING "the CV1000's timing model run beside its reference (machine/bus_timing_ref.h) at every event, and compared: tools/shadow/" OFF)
if(SHADOW_TIMING)
  add_compile_definitions(SPELUNK_SHADOW_TIMING)
endif()
option(CHECK68K "translated 68000 code run a block at a time against the interpreter (--cpu check)" OFF)
if(CHECK68K)
  add_compile_definitions(SPELUNK_CHECK68K)
endif()

# The game (GAME), or several games built in this one folder (GAMES, a list: make games, tools/collection.sh, the
# release scripts), each board's code compiled once for all of them. With GAMES, GAME is still the one the headless
# runner, the self-tests and the launcher are built for (its libraries are made too when it is not one of them), and
# each game's program is made as <id>, in GAMES_OUT/<id>/ when that is given (make games: build/<id>/<id>, where the
# checks look).
set(GAME mushisam CACHE STRING "the game whose translations are linked in")
set(GAMES "" CACHE STRING "several game ids (spaces or semicolons between them), built together in this folder (in place of GAME)")
string(REPLACE " " ";" GAMES "${GAMES}")
list(REMOVE_ITEM GAMES "")
set(GAMES_OUT "" CACHE PATH "with GAMES: each game's program put in GAMES_OUT/<id>/ (empty: this folder)")
file(READ ${CMAKE_SOURCE_DIR}/games/${GAME}/game.cfg GAME_CFG_TEXT)

# The game's translations (work/<game>/gen, made by tools/translate.sh or tools/translate68k.sh from the player's
# files; never committed). The other hardware's has none. (WORK_DIR: another folder of them; one with none, for the
# collection's launcher and for builds with no translated code: tools/release/lib.sh)
set(WORK_DIR ${CMAKE_SOURCE_DIR}/work CACHE PATH "the folder of each game's translations (<game>/gen)")

# Every game's game.cfg, built into the programs (the collection's launcher's list, runtime/game_config.cpp)
file(GLOB ALL_GAME_CFGS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/games/*/game.cfg)
set(ALL_GAMES_INC "")
foreach(cfg ${ALL_GAME_CFGS})
  get_filename_component(dir ${cfg} DIRECTORY)
  get_filename_component(id ${dir} NAME)
  file(READ ${cfg} text)
  string(APPEND ALL_GAMES_INC "{\"${id}\", R\"cfg(${text})cfg\"},\n")
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/all_games.inc CONTENT "${ALL_GAMES_INC}" @ONLY)

# (Dodge training's example patterns, put in a player's dodge folder when it is first made: runtime/dodge_custom.cpp)
file(GLOB DODGE_EXAMPLES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tools/dodge/examples/*.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${DODGE_EXAMPLES}) # (made again when one changes)
set(DODGE_EXAMPLES_INC "static const std::pair<const char *, const char *> kExamples[] = {\n")
foreach(example ${DODGE_EXAMPLES})
  get_filename_component(example_name ${example} NAME)
  file(READ ${example} example_text)
  string(APPEND DODGE_EXAMPLES_INC "    {\"${example_name}\", R\"json(${example_text})json\"},\n")
endforeach()
string(APPEND DODGE_EXAMPLES_INC "};\n")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/dodge_examples.inc CONTENT "${DODGE_EXAMPLES_INC}" @ONLY)
option(DODGE "Dodge training, with the players' own patterns, even without the recorded ones" OFF)

# The game program and the launcher need SDL3; without it only the board, the headless runner and the checks are built
find_package(SDL3 CONFIG)
# (the version both players of an online match must have: VERSION)
file(STRINGS ${CMAKE_SOURCE_DIR}/VERSION RECOMP_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/VERSION)
# (the gamepad's buttons that open the in-game menu until the player chooses, on the launcher's Controllers page: Guide,
# or Start and Select together. Not the left stick's click, which a player of a shooting game presses by accident.
# The game's, for a game started on its own, and the launcher's: recomp-common/menu_buttons.h)
set(LAUNCHER_MENU_BUTTON guide)
include(recomp-common/switchres.cmake)
# (Side art's pictures of the player's own, recomp-common/own_pictures.h, and the text over the game,
# recomp-common/overlay_letters.h: stb_image and stb_truetype, downloaded)
include(recomp-common/own_pictures.cmake)

# A game's board, from its game.cfg's text: BOARD_<out> the board's name (the hardware, and the screen width when it
# has its own), with its targets made the first time it is asked for:
#   spelunk_board_<board>    the board's definitions (an interface: every file of a game on it is compiled with them)
#   spelunk_machine_<board>  the board's code (objects)
#   spelunk_common_<board>   the features every game has, the settings and the menu (objects)
#   spelunk_port_<board>, spelunk_port_<board>_interpreted   the program's own code (objects; with SDL3), with
#                            translated code and without (SPELUNK_INTERPRETED_BUILD: port/build_note.h)
function(spelunk_board cfg_text out)
  # The game's hardware: a CV1000 (an SH-3; game.cfg names none), one of Cave's 68000 boards (hardware = cave68k),
  # IGS's PGM (hardware = pgm: a 68000 too, so SPELUNK_CAVE68K as well), Toaplan's second board (hardware = toaplan2:
  # the same) or Psikyo's first ones (hardware = psikyo: the same, and the 68000 a 68EC020: SPELUNK_M68020),
  # Taito's F2 (hardware = taitof2: as Toaplan's), Seta's (hardware = seta) or Face's (hardware = linda): the same
  string(REGEX MATCH "\nhardware = ([^\n]*)" _ "\n${cfg_text}")
  set(hardware "${CMAKE_MATCH_1}")
  if(NOT hardware)
    set(hardware cv1000)
  endif()
  set(board ${hardware})
  set(defs "")
  set(extra "")
  if(hardware STREQUAL cave68k OR hardware STREQUAL pgm OR hardware STREQUAL toaplan2 OR hardware STREQUAL psikyo OR
     hardware STREQUAL taitof2 OR hardware STREQUAL seta OR hardware STREQUAL linda)
    list(APPEND defs SPELUNK_CAVE68K)
  endif()
  if(hardware STREQUAL pgm)
    list(APPEND defs SPELUNK_PGM)
  endif()
  if(hardware STREQUAL toaplan2)
    list(APPEND defs SPELUNK_TOAPLAN2)
  endif()
  if(hardware STREQUAL psikyo)
    list(APPEND defs SPELUNK_PSIKYO SPELUNK_M68020)
  endif()
  if(hardware STREQUAL taitof2)
    list(APPEND defs SPELUNK_TAITOF2)
  endif()
  # (Seta's 68000 boards: the same)
  if(hardware STREQUAL seta)
    list(APPEND defs SPELUNK_SETA)
    list(APPEND extra machine/seta.cpp machine/seta_video.cpp machine/seta_sound.cpp runtime/romset_seta.cpp)
  endif()
  # (Face's LINDA: the same)
  if(hardware STREQUAL linda)
    list(APPEND defs SPELUNK_LINDA)
    list(APPEND extra machine/linda.cpp machine/linda_video.cpp machine/linda_sound.cpp runtime/romset_linda.cpp)
  endif()
  # (Psikyo's SH-2 boards: the CPU core built as an SH-2, and the board's own sources)
  if(hardware STREQUAL psikyosh)
    list(APPEND defs SPELUNK_SH2 SPELUNK_PSIKYOSH)
    list(APPEND extra machine/sh2_onchip.cpp machine/sh2_timing.cpp machine/psikyosh.cpp machine/psikyosh_video.cpp
         runtime/romset_psikyosh.cpp)
  endif()
  # (Seibu's SPI board: a 386, translated by tools/i386, a Z80 and the YMF271; SPELUNK_INTERPRETED_ONLY as below)
  if(hardware STREQUAL seibuspi)
    list(APPEND defs SPELUNK_SEIBUSPI SPELUNK_INTERPRETED_ONLY)
    list(APPEND extra machine/i386.cpp machine/i386_ops.cpp machine/i386_0f.cpp machine/seibuspi.cpp
         machine/seibuspi_video.cpp machine/seibuspi_sound.cpp machine/ymf271.cpp runtime/romset_seibuspi.cpp
         runtime/recomp_i386.cpp)
  endif()
  # (Seibu's two-V30 board: the V30s translated by tools/v30; SPELUNK_INTERPRETED_ONLY: no 68000 or SH code to hook)
  if(hardware STREQUAL seibuv30)
    list(APPEND defs SPELUNK_SEIBUV30 SPELUNK_INTERPRETED_ONLY)
    list(APPEND extra machine/v30.cpp machine/seibuv30.cpp machine/seibuv30_video.cpp machine/seibuv30_sound.cpp
         runtime/romset_seibuv30.cpp)
  endif()
  # (Seibu's board with the COP: one V30, translated by tools/v30; the sound side is the two-V30 board's with other chips)
  if(hardware STREQUAL seibucop)
    list(APPEND defs SPELUNK_SEIBUCOP SPELUNK_INTERPRETED_ONLY)
    list(APPEND extra machine/v30.cpp machine/seibucop.cpp machine/seibucop_ops.cpp machine/seibucop_video.cpp
         machine/seibuv30_sound.cpp runtime/romset_seibucop.cpp)
  endif()
  # (Seta's SSV board: a V60, translated by tools/v60, the ES5506 and the ST010, translated by tools/upd96050; the three
  # interpreters are Japhei's standalone ports of MAME's, third_party/)
  if(hardware STREQUAL ssv)
    list(APPEND defs SPELUNK_SSV SPELUNK_INTERPRETED_ONLY)
    list(APPEND extra machine/ssv.cpp machine/ssv_video.cpp third_party/v60/v60_core.cpp third_party/es5506.cpp
         third_party/upd96050.cpp runtime/romset_ssv.cpp runtime/recomp_v60.cpp runtime/recomp_dsp.cpp)
    set_source_files_properties(third_party/v60/v60_core.cpp third_party/es5506.cpp third_party/upd96050.cpp
                                PROPERTIES COMPILE_OPTIONS "-w")
  endif()
  # (Kaneko Super Nova SH-2 board: SH-2 + YMZ280B + VIEWIII-A + SPCII-A/B)
  if(hardware STREQUAL skns)
    list(APPEND defs SPELUNK_SH2 SPELUNK_SKNS)
    list(APPEND extra machine/sh2_onchip.cpp machine/sh2_timing.cpp machine/skns.cpp machine/skns_video.cpp
         machine/ymz280b.cpp runtime/romset_skns.cpp)
  endif()
  # (a Cave 68000 board that shows more than 320 across: Mazinger Z's 384)
  string(REGEX MATCH "\nscreen_width = ([0-9]+)" _ "\n${cfg_text}")
  if(CMAKE_MATCH_1)
    list(APPEND defs SPELUNK_SCREEN_WIDTH=${CMAKE_MATCH_1})
    set(board ${board}_w${CMAKE_MATCH_1})
  endif()
  # (a Seta board that shows fewer lines than 240: Mad Shark's 224)
  string(REGEX MATCH "\nscreen_height = ([0-9]+)" _ "\n${cfg_text}")
  if(CMAKE_MATCH_1)
    list(APPEND defs SPELUNK_SCREEN_HEIGHT=${CMAKE_MATCH_1})
    set(board ${board}_h${CMAKE_MATCH_1})
  endif()
  set(BOARD_${out} ${board} PARENT_SCOPE)
  set(HARDWARE_${out} ${hardware} PARENT_SCOPE)
  set(BOARD_DEFS_${out} ${defs} PARENT_SCOPE)
  if(TARGET spelunk_board_${board})
    return()
  endif()

  add_library(spelunk_board_${board} INTERFACE)
  target_compile_definitions(spelunk_board_${board} INTERFACE ${defs})

  add_library(spelunk_machine_${board} OBJECT ${SPELUNK_MACHINE_SOURCES} ${extra})
  target_include_directories(spelunk_machine_${board} PUBLIC machine)
  target_link_libraries(spelunk_machine_${board} PUBLIC ZLIB::ZLIB recomp_archive spelunk_board_${board})

  # (runtime/shmup.cpp: the training features of a shooting game, from its facts)
  add_library(spelunk_common_${board} OBJECT runtime/features.cpp runtime/board_settings.cpp runtime/dodge.cpp
              runtime/dodge_custom.cpp recomp-common/settings.cpp recomp-common/menu.cpp runtime/shmup.cpp)
  target_include_directories(spelunk_common_${board} PRIVATE ${CMAKE_BINARY_DIR}/generated)
  target_link_libraries(spelunk_common_${board} PRIVATE spelunk_machine_${board})

  if(SDL3_FOUND)
    if(hardware STREQUAL psikyosh OR hardware STREQUAL skns OR hardware STREQUAL psikyo OR hardware STREQUAL seibuspi OR hardware STREQUAL ssv OR
       hardware STREQUAL seibuv30 OR hardware STREQUAL seibucop OR
       hardware STREQUAL taitof2 OR hardware STREQUAL seta OR hardware STREQUAL linda)
      set(gpu port/gpu_toaplan2.cpp)
    elseif(hardware STREQUAL pgm)
      set(gpu port/gpu_pgm.cpp)
    elseif(hardware STREQUAL toaplan2)
      set(gpu port/gpu_gp9001.cpp)
    elseif(hardware STREQUAL cave68k)
      set(gpu port/gpu68k.cpp)
    else()
      set(gpu port/gpu.cpp)
    endif()
    # (online play: port/netplay.cpp, with the launcher's own way of finding this machine's addresses and starting
    # curl; a touch screen's controls: port/touch.cpp; a crash's log: port/crash_log.cpp;
    # an arcade monitor's modes, synced to the screen: recomp-common/arcade_screen.cpp, with Switchres on Windows
    # and Linux, downloaded: recomp-common/switchres.cmake)
    set(sources port/main.cpp port/scene.cpp port/crash_log.cpp port/gpu_base.cpp port/shading.cpp ${gpu} port/netplay.cpp
        port/touch.cpp port/touch_words.cpp recomp-common/launcher/src/online.cpp recomp-common/launcher/src/run_program.cpp
        recomp-common/arcade_screen.cpp recomp-common/own_pictures.cpp recomp-common/overlay_letters.cpp)
    if(hardware STREQUAL cv1000)
      list(APPEND sources port/soundtrack.cpp)
    endif()
    # (Android: a library, lib<id>.so, which the game's activity loads and calls the main of: android/,
    # port/android.cpp, tools/release/android.sh)
    if(ANDROID)
      list(APPEND sources port/android.cpp)
    endif()
    foreach(port spelunk_port_${board} spelunk_port_${board}_interpreted)
      add_library(${port} OBJECT ${sources})
      target_link_libraries(${port} PRIVATE spelunk_machine_${board} SDL3::SDL3)
      target_compile_definitions(${port} PRIVATE RECOMP_VERSION="${RECOMP_VERSION}"
                                 RECOMP_MENU_BUTTON_DEFAULT="${LAUNCHER_MENU_BUTTON}")
      # (a small release: the version the lobby matches by, tools/release/lib.sh's reuse_programs)
      if(ONLINE_VERSION)
        target_compile_definitions(${port} PRIVATE RECOMP_ONLINE_VERSION="${ONLINE_VERSION}")
      endif()
      recomp_switchres(${port})
      recomp_own_pictures(${port})
    endforeach()
    # (no translations: the program runs the game on the interpreters, and says so as it starts and to the launcher,
    # port/build_note.h. CI's builds are these; the app's and the releases' never are, unless asked: tools/check_gen.sh)
    target_compile_definitions(spelunk_port_${board}_interpreted PRIVATE SPELUNK_INTERPRETED_BUILD=1)
  endif()
endfunction()

# A game's libraries and program: <prefix>machine, <prefix>gen, <prefix>game_config, <prefix>game (static libraries;
# the board's are made of its board's objects) and the program, the target <program> (named <id>)
function(spelunk_game id prefix program)
  file(READ ${CMAKE_SOURCE_DIR}/games/${id}/game.cfg cfg_text)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/games/${id}/game.cfg)
  spelunk_board("${cfg_text}" game)
  set(board ${BOARD_game})
  set(M68K_BOARD OFF)
  if(HARDWARE_game STREQUAL cave68k OR HARDWARE_game STREQUAL pgm OR HARDWARE_game STREQUAL toaplan2 OR
     HARDWARE_game STREQUAL psikyo OR HARDWARE_game STREQUAL taitof2 OR HARDWARE_game STREQUAL seta OR
     HARDWARE_game STREQUAL linda)
    set(M68K_BOARD ON)
  endif()

  add_library(${prefix}machine STATIC $<TARGET_OBJECTS:spelunk_machine_${board}>)
  target_include_directories(${prefix}machine PUBLIC machine)
  target_link_libraries(${prefix}machine PUBLIC ZLIB::ZLIB recomp_archive spelunk_board_${board})

  file(GLOB gen_sources CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/*.cpp)
  # (a PGM game's sound driver translated: tools/translatez80.sh, z80_*.cpp beside the 68000's code)
  file(GLOB z80_table CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/z80_table.cpp)
  if(gen_sources AND NOT z80_table)
    list(APPEND gen_sources runtime/no_z80_blocks.cpp)
  elseif(z80_table)
    # (code made before there could be two programs' in it)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${z80_table})
    file(STRINGS ${z80_table} z80_before REGEX "kZ80Before")
    if(NOT z80_before)
      list(APPEND gen_sources runtime/no_z80_before.cpp)
    endif()
  endif()
  # (and the V30s' code of a game on Seibu's V30 boards: tools/translatev30.sh, v30_*.cpp)
  file(GLOB v30_table CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/v30_table.cpp)
  if(gen_sources AND NOT v30_table)
    list(APPEND gen_sources runtime/no_v30_blocks.cpp)
  endif()
  set(no_tables)
  # (and the V25's of a game on one of Toaplan's boards with one: tools/translatev25.sh, v25_*.cpp)
  file(GLOB v25_table CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/v25_table.cpp)
  if(NOT v25_table)
    list(APPEND no_tables runtime/no_v25_blocks.cpp)
  endif()
  # (and the ARM's of a PGM game that runs one: tools/translatearm.sh, arm_*.cpp)
  file(GLOB arm_table CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/arm_table.cpp)
  if(NOT arm_table)
    list(APPEND no_tables runtime/no_arm_blocks.cpp)
  endif()
  # (and the 386's of a game on Seibu's SPI board: tools/translatei386.sh, i386_*.cpp)
  file(GLOB i386_table CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/i386_table.cpp)
  if(NOT i386_table AND HARDWARE_game STREQUAL seibuspi)
    list(APPEND no_tables runtime/no_i386_blocks.cpp)
  endif()
  # (and the V60's of a game on Seta's SSV board: tools/translatev60.sh, v60_*.cpp)
  file(GLOB v60_table CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/v60_table.cpp)
  if(NOT v60_table AND HARDWARE_game STREQUAL ssv)
    list(APPEND no_tables runtime/no_v60_blocks.cpp)
  endif()
  file(GLOB dsp_table CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/dsp_table.cpp)
  if(NOT dsp_table AND HARDWARE_game STREQUAL ssv)
    list(APPEND no_tables runtime/no_dsp_blocks.cpp)
  endif()
  # (a 68000 game with only its other CPUs' code made so far)
  file(GLOB native_code CONFIGURE_DEPENDS ${WORK_DIR}/${id}/gen/native_*.cpp)
  if(gen_sources AND NOT native_code AND M68K_BOARD)
    list(APPEND gen_sources runtime/no_blocks68k.cpp)
  endif()
  # (a board with neither a 68000 nor an SH: none of either)
  if(gen_sources AND HARDWARE_game MATCHES "^(seibuv30|seibucop|seibuspi|ssv)$")
    list(APPEND gen_sources runtime/no_blocks.cpp)
  endif()
  if(gen_sources)
    add_library(${prefix}gen STATIC ${gen_sources} ${no_tables} $<IF:$<BOOL:${M68K_BOARD}>,runtime/no_blocks.cpp,runtime/no_blocks68k.cpp>)
    target_include_directories(${prefix}gen PRIVATE machine runtime)
    # (the translated code stays at -O2 in every build but Debug: -O3 made it much bigger for no measurable gain)
    target_compile_options(${prefix}gen PRIVATE $<$<NOT:$<CONFIG:Debug>>:-O2> -Wno-unused-variable -Wno-unused-label
        -Wno-unused-but-set-variable)
  else()
    add_library(${prefix}gen STATIC runtime/no_blocks.cpp runtime/no_blocks68k.cpp runtime/no_z80_blocks.cpp runtime/no_v30_blocks.cpp ${no_tables})
  endif()
  # (the board's runtime needs the translations' tables (kZ80Code and the rest) and the translations call the board:
  # each needs the other, so CMake links them again after each other. GNU ld, unlike Apple's, takes a symbol only from
  # a library that comes after the one asking for it.)
  target_link_libraries(${prefix}machine PUBLIC ${prefix}gen)
  target_link_libraries(${prefix}gen PUBLIC ${prefix}machine)

  # The game's game.cfg, built into the programs
  file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/${id}/game_cfg.inc CONTENT "R\"cfg(${cfg_text})cfg\"\n" @ONLY)
  add_library(${prefix}game_config STATIC runtime/game_config.cpp)
  target_include_directories(${prefix}game_config PRIVATE ${CMAKE_BINARY_DIR}/generated/${id} ${CMAKE_BINARY_DIR}/generated)
  target_link_libraries(${prefix}game_config PUBLIC ${prefix}machine)

  # The game's own sources (its features and what they do), with the features every game has
  file(GLOB game_sources CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/games/${id}/src/*.cpp)
  # (an object library of its own too, so that its objects come first in the library, as they did: CMake puts a
  # target's own sources after the objects it is given; the order decides the program's layout)
  add_library(${prefix}game_own OBJECT ${game_sources})
  target_include_directories(${prefix}game_own PRIVATE ${CMAKE_BINARY_DIR}/generated)
  # (Dodge training: built when its recorded patterns are there (data recorded from the game, kept in WORK_DIR like the
  # translations), or with -DDODGE=ON for the players' own patterns alone; games/ddonpach/src/dodge.cpp)
  if(EXISTS ${WORK_DIR}/${id}/dodge_patterns.inc)
    target_compile_definitions(${prefix}game_own PRIVATE SPELUNK_DODGE=1 SPELUNK_DODGE_RECORDED=1)
    target_include_directories(${prefix}game_own PRIVATE ${WORK_DIR}/${id})
  elseif(DODGE)
    target_compile_definitions(${prefix}game_own PRIVATE SPELUNK_DODGE=1)
  endif()
  target_link_libraries(${prefix}game_own PRIVATE ${prefix}machine ${prefix}game_config)
  add_library(${prefix}game STATIC $<TARGET_OBJECTS:${prefix}game_own> $<TARGET_OBJECTS:spelunk_common_${board}>)
  set_target_properties(${prefix}game PROPERTIES LINKER_LANGUAGE CXX)
  target_link_libraries(${prefix}game PUBLIC ${prefix}machine ${prefix}game_config) # (runtime/board_settings.cpp: game.cfg)

  if(NOT SDL3_FOUND)
    return()
  endif()
  if(gen_sources)
    set(port spelunk_port_${board})
  else()
    set(port spelunk_port_${board}_interpreted)
    message(STATUS "${id}: interpreted build: no translated code in ${WORK_DIR}/${id}/gen")
  endif()
  if(ANDROID)
    add_library(${program} SHARED $<TARGET_OBJECTS:${port}>)
  else()
    add_executable(${program} $<TARGET_OBJECTS:${port}>)
  endif()
  set_target_properties(${program} PROPERTIES OUTPUT_NAME ${id})
  if(GAMES AND GAMES_OUT)
    set_target_properties(${program} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${GAMES_OUT}/${id} LIBRARY_OUTPUT_DIRECTORY ${GAMES_OUT}/${id})
  endif()
  recomp_icon(${program})
  target_link_libraries(${program} PRIVATE ${prefix}game ${prefix}machine ${prefix}gen ${prefix}game_config SDL3::SDL3)
  if(ANDROID)
    # (the system's log; and the library's calls of its own functions kept inside it, not through the PLT: as
    # Soulcalibur II's Android build found, that is several per cent of a frame)
    target_link_libraries(${program} PRIVATE log android)
    target_link_options(${program} PRIVATE -Wl,-Bsymbolic)
  endif()
  if(WIN32)
    target_link_libraries(${program} PRIVATE ws2_32 iphlpapi)
  endif()
  recomp_switchres(${program})
endfunction()

# The games: GAME's libraries keep their names (spelunk_machine, spelunk_gen, spelunk_game_config, spelunk_game) and its
# program is the target `game`; with GAMES, every game's are spelunk_<id>_machine and the rest, and its program the
# target <id>
if(GAMES)
  set(_ids ${GAMES})
  if(NOT GAME IN_LIST _ids)
    list(APPEND _ids ${GAME})
  endif()
  foreach(id ${_ids})
    spelunk_game(${id} spelunk_${id}_ ${id})
  endforeach()
  set(P spelunk_${GAME}_)
else()
  spelunk_game(${GAME} spelunk_ game)
  set(P spelunk_)
endif()
spelunk_board("${GAME_CFG_TEXT}" primary)
set(HARDWARE ${HARDWARE_primary})

if(HARDWARE STREQUAL seibuspi)
  add_executable(spelunk-headless port/headless_seibuspi.cpp)
elseif(HARDWARE STREQUAL seibuv30 OR HARDWARE STREQUAL seibucop)
  add_executable(spelunk-headless port/headless_seibuv30.cpp)
elseif(HARDWARE STREQUAL ssv)
  add_executable(spelunk-headless port/headless_ssv.cpp)
elseif(HARDWARE STREQUAL psikyosh)
  add_executable(spelunk-headless port/headless_psikyosh.cpp)
elseif(HARDWARE STREQUAL skns)
  add_executable(spelunk-headless port/headless_skns.cpp)
elseif(HARDWARE STREQUAL pgm)
  add_executable(spelunk-headless port/headless_pgm.cpp)
elseif(HARDWARE STREQUAL toaplan2)
  add_executable(spelunk-headless port/headless_toaplan2.cpp)
elseif(HARDWARE STREQUAL psikyo)
  add_executable(spelunk-headless port/headless_psikyo.cpp)
elseif(HARDWARE STREQUAL taitof2)
  add_executable(spelunk-headless port/headless_taitof2.cpp)
elseif(HARDWARE STREQUAL seta)
  add_executable(spelunk-headless port/headless_seta.cpp)
elseif(HARDWARE STREQUAL linda)
  add_executable(spelunk-headless port/headless_linda.cpp)
elseif(HARDWARE STREQUAL cave68k)
  add_executable(spelunk-headless port/headless68k.cpp)
else()
  add_executable(spelunk-headless port/headless.cpp)
endif()
target_link_libraries(spelunk-headless ${P}machine ${P}gen ${P}game_config)
if(NOT HARDWARE STREQUAL cave68k)
  # (the PGM, Toaplan 2, Psikyo and CV1000 runners can run the game's features too: --features, and --boxes on all but the
  # CV1000's)
  target_link_libraries(spelunk-headless ${P}game)
endif()

# The ARM7 interpreter's self-test (tests/arm7_test.cpp; tools/check_arm.sh runs it): built only when asked for
add_executable(arm7-test EXCLUDE_FROM_ALL tests/arm7_test.cpp machine/arm7.cpp runtime/recomp_arm.cpp runtime/no_arm_blocks.cpp)
# Black frame insertion cadence & high-refresh mode selection tests (tests/bfi_test.cpp): built only when asked for
add_executable(bfi-test EXCLUDE_FROM_ALL tests/bfi_test.cpp)
target_link_libraries(bfi-test PRIVATE SDL3::SDL3)
# The 68000 interpreter's self-test (tests/m68k_test.cpp: issue #198's cases): built only when asked for
add_executable(m68k-test EXCLUDE_FROM_ALL tests/m68k_test.cpp machine/m68k.cpp machine/m68k_020.cpp runtime/no_blocks68k.cpp)
# The Z80 interpreter's self-test (tests/z80_test.cpp: R's top bit kept while its low seven bits count): built only
# when asked for
add_executable(z80-test EXCLUDE_FROM_ALL tests/z80_test.cpp machine/z80.cpp)
# Every opcode of the V30 with the chip's clocks (tests/v30_times_test.cpp): built only when asked for
add_executable(v30-times-test EXCLUDE_FROM_ALL tests/v30_times_test.cpp machine/v30.cpp)
# The SH-3's unknown on-chip registers kept by address (tests/sh3_test.cpp): built only when asked for
add_executable(sh3-test EXCLUDE_FROM_ALL tests/sh3_test.cpp)
target_link_libraries(sh3-test PRIVATE ${P}machine)
# The GP9001's sprite clock budget and per-frame truncation counts (tests/gp9001_test.cpp): built only when asked for
add_executable(gp9001-test EXCLUDE_FROM_ALL tests/gp9001_test.cpp machine/gp9001.cpp)
# Run-ahead's Auto on made-up frame times (tests/auto_ahead_test.cpp, port/auto_ahead.h): built only when asked for
add_executable(auto-ahead-test EXCLUDE_FROM_ALL tests/auto_ahead_test.cpp)
# A save written over the one before (tests/save_file_test.cpp, machine/read_file.h): built only when asked for
add_executable(save-file-test EXCLUDE_FROM_ALL tests/save_file_test.cpp)
# Save states written off the game's thread (tests/state_saver_test.cpp, port/state_saver.h): built only when asked for
find_package(Threads REQUIRED)
add_executable(state-saver-test EXCLUDE_FROM_ALL tests/state_saver_test.cpp)
target_link_libraries(state-saver-test ZLIB::ZLIB Threads::Threads)
# Early frame's chord and pacing rules (tests/early_frame_test.cpp, port/early_frame.h): built only when asked for
add_executable(early-frame-test EXCLUDE_FROM_ALL tests/early_frame_test.cpp)
# Which frames a game on Cave's 68000 boards was late with (tests/list_pace_test.cpp, machine/list_pace.h): built only
# when asked for
add_executable(list-pace-test EXCLUDE_FROM_ALL tests/list_pace_test.cpp)
# The CV1000 sound chip's decoders kept and put back in every slot (tests/ymz770_keep_test.cpp): built only when asked
# for
add_executable(ymz770-keep-test EXCLUDE_FROM_ALL tests/ymz770_keep_test.cpp machine/ymz770.cpp machine/amm_decoder.cpp)
# The CV1000 sound chip's exact sample clock across phrase rate changes (tests/ymz770_clock_test.cpp): built only when
# asked for
add_executable(ymz770-clock-test EXCLUDE_FROM_ALL tests/ymz770_clock_test.cpp machine/ymz770.cpp machine/amm_decoder.cpp)
# The PGM sound chip's reset while it runs (tests/ics2115_reset_test.cpp): built only when asked for
add_executable(ics2115-reset-test EXCLUDE_FROM_ALL tests/ics2115_reset_test.cpp machine/ics2115.cpp)
# A set checked as the launcher checks it (tests/romset_test.cpp; tools/check_split_sets.sh runs it): built only when
# asked for
add_executable(romset-test EXCLUDE_FROM_ALL tests/romset_test.cpp)
target_link_libraries(romset-test ${P}machine ${P}gen ${P}game_config)
# The Run-ahead row's settings kept by name (tests/run_ahead_settings_test.cpp): built only when asked for
add_executable(run-ahead-settings-test EXCLUDE_FROM_ALL tests/run_ahead_settings_test.cpp)
target_link_libraries(run-ahead-settings-test ${P}game ${P}machine ${P}gen ${P}game_config)
# Preferred side (tests/side_preference_test.cpp): built only when asked for
add_executable(side-preference-test EXCLUDE_FROM_ALL tests/side_preference_test.cpp)
# The score each stage made (tests/stage_scores_test.cpp, port/stage_scores.h): built only when asked for
add_executable(stage-scores-test EXCLUDE_FROM_ALL tests/stage_scores_test.cpp)
# The player's bests kept from them (tests/stage_bests_test.cpp, port/stage_bests.h): built only when asked for
add_executable(stage-bests-test EXCLUDE_FROM_ALL tests/stage_bests_test.cpp)
# Another run's ship beside the player's (tests/ghost_test.cpp, runtime/ghost.h): built only when asked for
add_executable(ghost-test EXCLUDE_FROM_ALL tests/ghost_test.cpp)
# Window place and size kept (tests/window_geometry_test.cpp, port/window_geometry.h): built only when asked for
add_executable(window-geometry-test EXCLUDE_FROM_ALL tests/window_geometry_test.cpp)
set(SPELUNK_TESTS spelunk-headless arm7-test bfi-test m68k-test gp9001-test z80-test sh3-test auto-ahead-test
    save-file-test early-frame-test list-pace-test ymz770-keep-test ymz770-clock-test romset-test
    run-ahead-settings-test side-preference-test stage-scores-test stage-bests-test ghost-test window-geometry-test)
if(SDL3_FOUND)
  # Rapid shot controls and Autofire (tests/rapid_shot_test.cpp): built only when asked for
  add_executable(rapid-shot-test EXCLUDE_FROM_ALL tests/rapid_shot_test.cpp)
  target_link_libraries(rapid-shot-test ${P}game ${P}machine ${P}gen ${P}game_config SDL3::SDL3)
  add_executable(gadgets-test EXCLUDE_FROM_ALL tests/gadgets_test.cpp)
  target_link_libraries(gadgets-test ${P}game ${P}machine ${P}gen ${P}game_config SDL3::SDL3)
  list(APPEND SPELUNK_TESTS rapid-shot-test gadgets-test)
endif()
# (the runner and the self-tests compiled for GAME's board, as everything was when a folder had one game)
foreach(test ${SPELUNK_TESTS})
  target_compile_definitions(${test} PRIVATE ${BOARD_DEFS_primary})
endforeach()

if(SDL3_FOUND)

# The launcher the recomp ports share (recomp-common/launcher), described by launcher/src/description.cpp. Built for
# the collection, or for one game when asked (-DLAUNCHER=ON): a game's own build folder does not need it, and its
# fetched parts (Dear ImGui, the fonts) are 100 MB a folder
option(COLLECTION "the launcher is the collection's (every game in games/, each program beside it)" OFF)
option(LAUNCHER "build this game's own launcher too" OFF)
if(LAUNCHER OR COLLECTION)
function(game_cfg_value key out)
  string(REGEX MATCH "\n${key} = ([^\n]*)" _ "\n${GAME_CFG_TEXT}")
  set(${out} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()
if(COLLECTION)
  set(LAUNCHER_COLLECTION ON)
  set(LAUNCHER_CATALOG ${CMAKE_SOURCE_DIR}/games) # (who made each game: the Library's Developer filter)
  set(LAUNCHER_GAME_NAME "Spelunkomp")
  set(LAUNCHER_APP_ID io.github.tmcleroy.spelunkomp)
  set(LAUNCHER_DISCLAIMER "Not affiliated with Cave.")
  set(LAUNCHER_GAME_EXE spelunkomp)
  set(LAUNCHER_HOME_ENV SPELUNKOMP_HOME)
else()
  game_cfg_value(name LAUNCHER_GAME_NAME)
  game_cfg_value(app_id LAUNCHER_APP_ID)
  game_cfg_value(disclaimer LAUNCHER_DISCLAIMER)
  set(LAUNCHER_GAME_EXE ${GAME})
  string(TOUPPER "${GAME}_HOME" LAUNCHER_HOME_ENV)
endif()
if(COLLECTION)
  # (the collection updates itself from the releases: each system's manifest and archive, tools/release/lib.sh; the
  # Android app downloads the release's APK, checked against its SHA256SUMS.txt, and hands it to Android's installer:
  # android/, LauncherActivity.installPackage)
  set(LAUNCHER_UPDATE_REPO tmcleroy/spelunkomp)
endif()
# (VERSION's, or the release scripts' COLLECTION_VERSION, which their manifests say too)
if(COLLECTION AND COLLECTION_VERSION)
  set(LAUNCHER_VERSION ${COLLECTION_VERSION})
else()
  file(STRINGS ${CMAKE_SOURCE_DIR}/VERSION LAUNCHER_VERSION LIMIT_COUNT 1)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/VERSION)
endif()
set(LAUNCHER_ONLINE_VERSION ${ONLINE_VERSION})
set(LAUNCHER_PORT_SOURCES ${CMAKE_SOURCE_DIR}/launcher/src/description.cpp)
include(recomp-common/launcher/launcher.cmake)
target_link_libraries(launcher PRIVATE ${P}game_config ${P}machine ${P}gen)
set_target_properties(launcher PROPERTIES CXX_STANDARD 17)
recomp_icon(launcher)
endif()
endif()

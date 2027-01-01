#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
#
# Whether each game has its translated code (work/<id>/gen/*.cpp, made from the builder's own ROM set): a program
# built without it runs the game on the interpreters, far slower (what CI builds). The app, the collection and the
# release scripts refuse to build without it (tools/make_app.sh, tools/collection.sh, tools/release/lib.sh); plain
# make and CMake builds do not ask.
#   tools/check_gen.sh [GAME...]          fails, naming each game that has none and the command that makes it
#   tools/check_gen.sh --missing [GAME...] only prints the ids of those games, and does not fail
#   tools/check_gen.sh --command GAME      only prints the command that makes the game's, whether it has it or not
#   (tools/translate_all.sh runs them all)
# (every game in games/ unless named; WORK=folder: where the translations are, work by default; ROMS=folder: the ROM
# sets' folder the commands name; OVERRIDE: how the caller is told to build without, INTERPRETED=1 unless it says)
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
missing_only=0
command_only=0
if [ "${1:-}" = "--missing" ]; then missing_only=1; shift; fi
if [ "${1:-}" = "--command" ]; then command_only=1; shift; fi
GAMES=${*:-$(cd "$ROOT/games" && for cfg in */game.cfg; do printf '%s ' "${cfg%/game.cfg}"; done)}
WORK=${WORK:-$ROOT/work}
ROMS=${ROMS:-path/to/roms}
# (the command that makes a game's translated code, from the ROM sets' folder: the runners find the set in it, .zip,
# .7z or a folder, and its parent's)
command_for() {
    cfg="$ROOT/games/$1/game.cfg"
    hw=$(sed -n 's/^hardware = //p' "$cfg" | head -1)
    case "$hw" in
        cave68k|pgm|toaplan2|psikyo|taitof2|seta|linda)
            cmd="GAME=$1 tools/translate68k.sh $ROMS"
            # (a PGM game's sound driver, and the Cave 68000 games whose driver is in a ROM: tools/translatez80.sh)
            if [ "$hw" = pgm ] || grep -q '^z80 = ' "$cfg"; then
                cmd="$cmd && GAME=$1 tools/translatez80.sh $ROMS"
            fi
            if grep -Eq "^board *= *(batsugun|vfive|fixeight|dogyuun)$" "$cfg"; then
                cmd="$cmd && GAME=$1 tools/translatev25.sh $ROMS"
            fi
            ! grep -q "^arm_internal *=" "$cfg" || cmd="$cmd && GAME=$1 tools/translatearm.sh $ROMS"
            ;;
        seibuv30|seibucop) cmd="GAME=$1 tools/translatev30.sh $ROMS" ;;
        ssv) cmd="GAME=$1 tools/translatev60.sh $ROMS" ;;
        seibuspi) cmd="GAME=$1 tools/translatei386.sh $ROMS" ;;
        *) cmd="GAME=$1 STATIC=4 FOUND=1 tools/translate.sh $ROMS" ;;
    esac
    echo "$cmd"
}
if [ "$command_only" = 1 ]; then
    command_for "${1:?usage: tools/check_gen.sh --command GAME}"
    exit 0
fi
missing=""
for game in $GAMES; do
    # (a Z80's code made before 2026-12-28 could be entered at fewer places: up to 8% of it was interpreted. To be made again)
    if [ -f "$WORK/$game/gen/z80_table.cpp" ] && ! grep -q kZ80Before "$WORK/$game/gen/z80_table.cpp"; then
        missing="$missing $game"
        continue
    fi
    # (and a 68000's without its instructions translated by themselves: up to 4% of it, around each interrupt, was)
    if [ -f "$WORK/$game/gen/native_table.cpp" ] && ! grep -q "kSteps" "$WORK/$game/gen/native_table.cpp"; then
        missing="$missing $game"
        continue
    fi
    # (Seibu's SPI board: the 386's code and the sound Z80's, both)
    if grep -Eq "^hardware *= *seibuspi" "$ROOT/games/$game/game.cfg"; then
        [ -f "$WORK/$game/gen/i386_table.cpp" ] && [ -f "$WORK/$game/gen/z80_table.cpp" ] || missing="$missing $game"
        continue
    fi
    # (Seibu's V30 boards: the V30s' code and the sound Z80's, both)
    if grep -Eq "^hardware *= *(seibuv30|seibucop)" "$ROOT/games/$game/game.cfg"; then
        [ -f "$WORK/$game/gen/v30_table.cpp" ] && [ -f "$WORK/$game/gen/z80_table.cpp" ] || missing="$missing $game"
        continue
    fi
    # (Seta's SSV board: the V60's code and the ST010's, both)
    if grep -Eq "^hardware *= *ssv" "$ROOT/games/$game/game.cfg"; then
        [ -f "$WORK/$game/gen/v60_table.cpp" ] && [ -f "$WORK/$game/gen/dsp_table.cpp" ] || missing="$missing $game"
        continue
    fi
    # (Toaplan's boards with a V25: the 68000's code and the V25's, both)
    if grep -Eq "^board *= *(batsugun|vfive|fixeight|dogyuun)$" "$ROOT/games/$game/game.cfg"; then
        [ -f "$WORK/$game/gen/native_table.cpp" ] && [ -f "$WORK/$game/gen/v25_table.cpp" ] || missing="$missing $game"
        continue
    fi
    # (a PGM game that runs an ARM: the 68000's code, the sound Z80's and the ARM's, all three)
    if grep -q "^arm_internal *=" "$ROOT/games/$game/game.cfg"; then
        [ -f "$WORK/$game/gen/native_table.cpp" ] && [ -f "$WORK/$game/gen/z80_table.cpp" ] && [ -f "$WORK/$game/gen/arm_table.cpp" ] || missing="$missing $game"
        continue
    fi
    ls "$WORK/$game/gen/"*.cpp > /dev/null 2>&1 || { missing="$missing $game"; continue; }
    # (a CV1000 or SH-2 game's without the board's timing as it is now, made before 2026-12-22: with the slowdown on, as it is
    # by default, the oldest do not keep the board's time. tools/translate.sh ROMS 0 makes it again from its recordings)
    if ! grep -q "^hardware *=" "$ROOT/games/$game/game.cfg"; then
        grep -q TimingSite "$WORK/$game/gen/blocks_000.cpp" 2> /dev/null || missing="$missing $game"
    elif grep -Eq "^hardware *= *(psikyosh|skns)" "$ROOT/games/$game/game.cfg"; then
        grep -q "c\.timing" "$WORK/$game/gen/blocks_000.cpp" 2> /dev/null || missing="$missing $game"
    fi
done
if [ "$missing_only" = 1 ]; then
    [ -z "$missing" ] || echo $missing
    exit 0
fi
[ -n "$missing" ] || exit 0
echo "error: no translated code (work/<id>/gen), or code of an older kind, for$missing" >&2
echo "Their programs would run on the interpreters, far slower. Translate each from its ROM set first (docs/BUILDING.md):" >&2
for game in $missing; do
    echo "  $game: $(command_for "$game")" >&2
done
echo "All of them, one after another: tools/translate_all.sh $ROMS" >&2
if [ -n "${OVERRIDE:-}" ]; then
    echo "$OVERRIDE builds without." >&2
else
    echo "To install Spelunkomp, use the release zip or tools/release/macos.sh. INTERPRETED=1 builds without (marked interpreted)." >&2
fi
exit 1

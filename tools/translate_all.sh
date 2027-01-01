#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
# Translates every game that has no translated code yet, or code of an older kind, one after another, each with its own
# command (tools/check_gen.sh --command). A game that fails does not stop the others. Run again, it goes on with the
# games left: one stopped or failed part of the way is done again.
#   tools/translate_all.sh ROMS [GAME...]   (ROMS: the folder of the ROM sets, .zip or .7z; every game unless named)
# A game with no ROM set in ROMS is left out, and said. Each game's output: work/<id>/translate.log. Fails if a game did.
set -u
ROMS=$(cd "${1:?usage: tools/translate_all.sh ROMS [GAME...]}" && pwd) || exit 2
shift
cd "$(dirname "$0")/.." || exit 2
case $ROMS in *\'*) echo "error: the ROM folder's path has a ' in it, which the translators cannot take: $ROMS" >&2; exit 2 ;; esac
export ROMS
trap 'echo; echo "stopped: run it again to go on"; exit 130' INT TERM
[ $# -gt 0 ] || set -- $(for cfg in games/*/game.cfg; do basename "$(dirname "$cfg")"; done)
for game in "$@"; do
    [ -f "games/$game/game.cfg" ] || { echo "error: no game $game (games/$game/game.cfg)" >&2; exit 2; }
done
# Whether ROMS has the game's set, or a parent's (which may hold it: a merged set)
has_set() {
    for name in $(sed -n -e 's/^rom_set = //p' -e 's/^rom_parent = //p' "games/$1/game.cfg"); do
        [ ! -e "$ROMS/$name.zip" ] && [ ! -e "$ROMS/$name.7z" ] && [ ! -d "$ROMS/$name" ] || return 0
    done
    return 1
}
todo="" no_set="" failed="" ready=0 made=0
for game in "$@"; do
    # (unfinished: begun here and not ended. Some of its code may be there, and check_gen.sh cannot always tell)
    if [ ! -f "work/$game/translate.unfinished" ] && [ -z "$(tools/check_gen.sh --missing "$game")" ]; then
        ready=$((ready + 1))
    elif has_set "$game"; then
        todo="$todo $game"
    else
        no_set="$no_set $game"
    fi
done
total=$(echo $todo | wc -w | tr -d ' ')
echo "$total to translate, $ready translated already"
n=0
for game in $todo; do
    n=$((n + 1))
    printf '[%s/%s] %s: ' "$n" "$total" "$game"
    if [ -L "work/$game" ] || [ -L "work/$game/gen" ]; then
        echo "FAILED (its work folder is a link to another tree: translate it there)"
        failed="$failed $game"
        continue
    fi
    mkdir -p "work/$game"
    : > "work/$game/translate.unfinished"
    # (the folder's path is read from the environment, so one with spaces is taken whole)
    command=$(ROMS='"$ROMS"' tools/check_gen.sh --command "$game")
    start=$(date +%s)
    if sh -c "$command" > "work/$game/translate.log" 2>&1 < /dev/null && [ -z "$(tools/check_gen.sh --missing "$game")" ]; then
        rm -f "work/$game/translate.unfinished"
        made=$((made + 1))
        echo "done ($(($(date +%s) - start)) s)"
    else
        failed="$failed $game"
        echo "FAILED (work/$game/translate.log): $(tail -1 "work/$game/translate.log")"
    fi
done
echo "translated: $made; there already: $ready"
[ -z "$no_set" ] || echo "no ROM set in $ROMS:$no_set"
[ -z "$failed" ] || { echo "FAILED:$failed"; exit 1; }

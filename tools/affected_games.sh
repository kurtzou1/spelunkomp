#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
#
# The games a change touches, for CI to build only those (a pull request's; a push to main builds every game):
#   tools/affected_games.sh [BASE [HEAD]]   (BASE: what the change is against, origin/main unless said; the change is
#                                     BASE...HEAD, what HEAD (this branch) added since it left BASE)
# Prints the games' ids on one line. A file under games/<id>/ touches that game; a board's own files (the ones its
# hardware adds in CMakeLists.txt, its headless runner) touch the games on that board; files that no program is built
# from (the docs, the dat, the Android app's Java, the online service, the release scripts) touch none; anything else
# (the boards' shared code, the program, recomp-common, CMakeLists.txt) touches every game. ALWAYS (ddp2 unless
# said) is always in the list, so that the self-tests' build and the smoke test have a game.
set -eu
cd "$(dirname "$0")/.."
BASE=${1:-origin/main}
ALWAYS=${ALWAYS-ddp2}
all=$(for cfg in games/*/game.cfg; do printf '%s ' "$(basename "$(dirname "$cfg")")"; done)

# The games on a board (game.cfg's hardware =; a CV1000 game names none)
on_board() {
    for id in $all; do
        hw=$(sed -n 's/^hardware = //p' "games/$id/game.cfg")
        [ "${hw:-cv1000}" != "$1" ] || printf '%s ' "$id"
    done
}

changed=$(git diff --name-only "$BASE...${2:-HEAD}")
picked=""
for file in $changed; do
    case "$file" in
        games/*/*)
            id=$(echo "$file" | cut -d/ -f2)
            [ ! -f "games/$id/game.cfg" ] || picked="$picked $id" ;;
        docs/*|*.md|LICENSE|dat/*|android/*|online/*|tools/release/*|tools/dodge/*.py|tools/dodge/*.html|tools/diorama/*|\
        tools/shadow/*|tools/check_gen.sh|tools/translate_all.sh|tools/romdat.py|tools/audit.sh|tools/affected_games.sh|.github/ISSUE_TEMPLATE/*)
            ;;
        machine/psikyosh*|runtime/romset_psikyosh.cpp|runtime/psikyosh_game.h|port/headless_psikyosh.cpp)
            picked="$picked $(on_board psikyosh)" ;;
        machine/skns*|runtime/romset_skns.cpp|port/headless_skns.cpp)
            picked="$picked $(on_board skns)" ;;
        machine/sh2_*)
            picked="$picked $(on_board psikyosh) $(on_board skns)" ;;
        machine/i386*|runtime/*_i386*|tools/i386/*|machine/seibuspi*|machine/ymf271*|runtime/romset_seibuspi.cpp|port/headless_seibuspi.cpp)
            picked="$picked $(on_board seibuspi)" ;;
        machine/v30*|runtime/*_v30*|tools/v30/*|machine/seibuv30_sound*|port/headless_seibuv30.cpp|port/hw_seibuv30.h)
            picked="$picked $(on_board seibuv30) $(on_board seibucop)" ;;
        machine/seibucop*|runtime/romset_seibucop.cpp)
            picked="$picked $(on_board seibucop)" ;;
        machine/seibuv30*|runtime/romset_seibuv30.cpp)
            picked="$picked $(on_board seibuv30)" ;;
        machine/ssv*|runtime/*_v60*|runtime/*_dsp*|tools/v60/*|tools/upd96050/*|third_party/v60/*|third_party/es5506*|third_party/upd96050*|runtime/romset_ssv.cpp|port/headless_ssv.cpp|port/hw_ssv.h)
            picked="$picked $(on_board ssv)" ;;
        machine/taitof2*|runtime/romset_taitof2.cpp|port/headless_taitof2.cpp|port/hw_taitof2.h)
            picked="$picked $(on_board taitof2)" ;;
        machine/seta*|runtime/romset_seta.cpp|port/headless_seta.cpp|port/hw_seta.h)
            picked="$picked $(on_board seta)" ;;
        machine/linda*|runtime/romset_linda.cpp|port/headless_linda.cpp|port/hw_linda.h)
            picked="$picked $(on_board linda)" ;;
        *)
            echo $all
            exit 0 ;;
    esac
done
# (each once, in the games' order)
for id in $all; do
    case " $picked $ALWAYS " in *" $id "*) printf '%s ' "$id" ;; esac
done | sed 's/ $//'
echo

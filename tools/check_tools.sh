#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
# The training tools' check (runtime/timeline.h): the practice point and rewind put the game back exactly, and neither
# changes it while unused. Each game is played to a place, then:
#   idle      both tools on and never used: the same state and VRAM as a run without them
#   point     the point set at frame SET, gone back to 300 frames later, played on: the same as a run that simply
#             played that many frames (the game's state, all of VRAM, the picture)
#   rewind    rewind held for HOLD frames (300: 5 s) from frame SET + 400 + 3 HOLD, played on: the same as a run that
#             simply played to the frame it ends on, and as far back as the hold goes (a moment of 6 frames every other
#             frame held: 15 s of play; still after SET, the controls the same in both)
#   both      with run-ahead on, the point set, rewind held, back to the point, played on
#   auto      run-ahead's Auto with its level forced to change every few frames (SPELUNK_AHEAD_FORCE_CYCLE: 0, 2, 1,
#             0, 1, 2 by turns), and every frame, the stick moved every 1 to 9 frames: each game frame's state hash
#             (--state-log), the sound (--sound-log) and the state at the end the same as run-ahead 0's and 2's
#             (REALTIME=1: once more in real time, the frames ahead run again early in the wait at their last
#             millisecond, SPELUNK_AHEAD_EARLY_LATE: about 10 s more a game)
# With the GPU and (SOFT=1 too) the software blitter.
#   played    the run's last state: the game left the title (stage or score, where the game has them)
#   tools/check_tools.sh ROMS [GAME...]   (BUILDS=build: the folder of each game's build, BUILDS/<id>/<id>)
set -e
cd "$(dirname "$0")/.."
ROMS=${1:?usage: tools/check_tools.sh ROMS [GAME...]}
shift
GAMES=${*:-$(for cfg in games/*/game.cfg; do basename "$(dirname "$cfg")"; done)}
SET=${SET:-5000}
HOLD=${HOLD:-300}
REWIND=$((SET + 400 + 3 * HOLD)) # (where rewind is held)
BUILDS=${BUILDS:-./build} # (where each game's program is: BUILDS/<id>/<id>; tools/shadow/ gives its shadow builds)
# Into play with free play, then fire held for good (the controls must not depend on when the tools were used)
# (the stick moved from SET, a direction for 1 to 9 frames, now and then let go: run-ahead's frames kept and put back)
STICK=$(awk -v from=$SET 'BEGIN { f = from; for (i = 0; f < from + 600; i++) { n = 1 + (i * 7) % 9; printf " --press %d:%d:%d", f, n, 2 ^ (i % 4); f += n + i % 3 } }')
PLAY="--system 4100:5:0x10 --press 4300:5:0x10 --press 4400:5:0x10 --press 4500:5:0x10 --press 4600:5:0x10 --press 4700:5:0x10 --press 4800:5:0x10 --press 4900:99999:0x11"
fail=0
for g in $GAMES; do
    [ -x $BUILDS/$g/$g ] || { echo "$g: not built"; continue; }
    out=work/$g/tools
    mkdir -p $out
    run() { # name frames [more...]
        name=$1; frames=$2; shift 2
        SPELUNK_HIDDEN_WINDOW=1 SPELUNK_REPORT_STATE=1 $BUILDS/$g/$g --roms "$ROMS" --mute $MODE --frames $frames --shot $frames:$out/$name.png $PLAY "$@" \
            2>&1 | tee $out/$name.log | grep '^state:' > $out/$name.txt || true
    }
    same() { # what a b
        if [ -s $out/$2.txt ] && cmp -s $out/$2.txt $out/$3.txt && cmp -s $out/$2.png $out/$3.png; then
            echo "$g$MODE: $1: ok ($(cut -d' ' -f1-3 $out/$2.txt))"
        else
            echo "$g$MODE: $1: FAIL: $(cat $out/$2.txt) / $(cat $out/$3.txt)"; fail=1
        fi
    }
    played() { # name (its end: a game played, not the title)
        file=$out/$1.txt
        line=$(awk '/^state: frame [0-9]+ hash [0-9a-f]+ vram [0-9a-f]+/ { print; exit }' "$file" 2>/dev/null || true)
        if [ -z "$line" ]; then
            echo "$g$MODE: $1: FAIL: no state line ($file)"; fail=1; return 0
        fi
        stage=$(printf '%s\n' "$line" | sed -n 's/.* stage \(-\{0,1\}[0-9][0-9]*\).*/\1/p')
        score=$(printf '%s\n' "$line" | sed -n 's/.* score \(-\{0,1\}[0-9][0-9]*\).*/\1/p')
        if [ -z "$stage" ] && [ -z "$score" ]; then
            return 0 # (no stage or score: an older format, or a board with neither)
        fi
        good=0
        if [ -n "$stage" ] && [ "$stage" -ge 0 ]; then good=1; fi
        if [ -n "$score" ] && [ "$score" -ge 0 ]; then good=1; fi
        if [ "$good" = 1 ]; then
            echo "$g$MODE: $1: ok (in play: stage ${stage:--} score ${score:--})"
        else
            echo "$g$MODE: $1: FAIL: never left the title ($line)"; fail=1
        fi
    }
    for MODE in "" ${SOFT:+" --software"}; do
        # (two at a time: each opens a window, hidden)
        run idle $((SET + 600)) --features practice_point,rewind &
        run plain $((SET + 600)) --features -practice_point,-rewind &
        wait
        same "unused" idle plain
        played plain
        run point $((SET + 600)) --features practice_point,rewind --press $SET:2:0x1000 --press $((SET + 300)):2:0x800 &
        run rewind $((REWIND + 140 + HOLD)) --features practice_point,rewind --press $REWIND:$HOLD:0x400 &
        wait
        run both $((SET + 900)) --features practice_point,rewind,run_ahead=2 --press $SET:2:0x1000 --press $((SET + 200)):40:0x400 --press $((SET + 500)):2:0x800 &
        rewound=$(sed -n 's/^state: frame \([0-9]*\).*/\1/p' $out/rewind.txt)
        run after_rewind ${rewound:-1} &
        wait
        both=$(sed -n 's/^state: frame \([0-9]*\).*/\1/p' $out/both.txt)
        run after_point $((SET + 300)) &
        run after_both ${both:-1} --features run_ahead=2 &
        wait
        same "practice point" point after_point
        same "rewind (to frame $rewound)" rewind after_rewind
        # (the board stood still while it was held: it ran REWIND + 140 frames of its own, less those gone back)
        back=$((REWIND + 140 - ${rewound:-0})) want=$(((HOLD / 2 - 2) * 6))
        if [ $back -ge $want ]; then
            echo "$g$MODE: rewind held $HOLD frames: ok (back $back frames, at least $want)"
        else
            echo "$g$MODE: rewind held $HOLD frames: FAIL: back $back frames, not $want"; fail=1
        fi
        same "both, with run-ahead (to frame $both)" both after_both
        # (run-ahead's Auto, its level changed every few frames: the game the same frame by frame as at 0 and at 2)
        ahead() { # name run-ahead [more...]
            name=$1; n=$2; shift 2
            run $name $((SET + 700)) --features -practice_point,-rewind,run_ahead=$n $STICK --state-log $out/$name.states \
                --sound-log $out/$name.sound "$@"
        }
        ahead ra0 0 &
        ahead ra2 2 &
        wait
        played ra0
        SPELUNK_AHEAD_FORCE_CYCLE=7 ahead auto7 auto &
        SPELUNK_AHEAD_FORCE_CYCLE=1 ahead auto1 auto &
        wait
        autos="auto7 auto1"
        if [ -n "$REALTIME" ]; then
            SPELUNK_AHEAD_FORCE_CYCLE=5 SPELUNK_AHEAD_EARLY_LATE=1 ahead autort auto --real-time
            autos="$autos autort"
        fi
        for a in ra2 $autos; do
            # (Auto's runs must have been Auto's, its level changing: the program's line at its end)
            used=$(sed -n 's/^run-ahead auto: .*; \([0-9]*\) changes.*/\1/p' $out/$a.log)
            if [ "$a" != ra2 ] && [ "${used:-0}" -eq 0 ]; then
                echo "$g$MODE: run-ahead $a: FAIL: not run as Auto, or its level never changed ($out/$a.log)"; fail=1; continue
            fi
            if [ -s $out/ra0.states ] && cmp -s $out/ra0.txt $out/$a.txt && cmp -s $out/ra0.states $out/$a.states && cmp -s $out/ra0.sound $out/$a.sound; then
                echo "$g$MODE: run-ahead $a: ok, as run-ahead 0 ($(wc -l < $out/$a.states | tr -d ' ') frames' states, $(wc -c < $out/$a.sound | tr -d ' ') bytes of sound${used:+; the level changed $used times})"
            else
                echo "$g$MODE: run-ahead $a: FAIL: states $(cmp $out/ra0.states $out/$a.states 2>&1 | head -1) / sound $(cmp $out/ra0.sound $out/$a.sound 2>&1 | head -1)"; fail=1
            fi
        done
    done
done
exit $fail

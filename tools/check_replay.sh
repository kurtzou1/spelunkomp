#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
# The replay files' check (port/main.cpp's ReplayRun): a replay recorded and played again from a new run ends on the
# state the recording ended on. Each game is played to frame SET (as tools/check_tools.sh plays it), then recorded for
# LENGTH frames with the stick moving, and the file played from frame 10 of a run of its own:
#   plain     nothing else on
#   rewind    rewind held for 60 frames in the middle (the recording taken back with the game)
#   ahead     run-ahead 2 (its kept frames not used while recording)
#   seek      plain's, played with right (10 s on), left (10 s back) twice and right again: back through rewind's
#             moments and from its start
#   watch     plain's, watched: stopped, a frame back and on, to its start, the next stage, faster and slower; each place come
#             to again must be in the state it was in before
#   power-on  recorded from the game's first frame (the board as it is made: a small file)
#   late      plain's, played from frame 2000 of its run (the player's score table made by then: the replay's own given)
#   slowdown  recorded with Slowdown as the board off, played from a run with it on (the replay's timing from its first frame)
#   touch     recorded with a finger on the picture and Touch movement 1:1 (where the ship was put is in the file too), the
#             finger already moving as it begins; touch-rewind the same with rewind held in the middle
# Each must end "exactly as recorded", none be found not as recorded on the way (the check of RAM every second), and
# the player's board be back after it as it was kept.
#   tools/check_replay.sh ROMS [GAME...]   (BUILDS=build: the folder of each game's build, BUILDS/<id>/<id>)
set -e
cd "$(dirname "$0")/.."
ROMS=${1:?usage: tools/check_replay.sh ROMS [GAME...]}
shift
GAMES=${*:-$(for cfg in games/*/game.cfg; do basename "$(dirname "$cfg")"; done)}
SET=${SET:-5000}
LENGTH=${LENGTH:-1000}
BUILDS=${BUILDS:-./build}
STICK=$(awk -v from=$SET -v n=$LENGTH 'BEGIN { f = from; for (i = 0; f < from + n; i++) { k = 1 + (i * 7) % 9; printf " --press %d:%d:%d", f, k, 2 ^ (i % 4); f += k + i % 3 } }')
FINGER=$(awk -v from=$SET -v n=$LENGTH 'BEGIN { f = from - 60; x = 0.5; y = 0.42; for (i = 0; f < from + n; i++) { k = 8 + (i * 13) % 40; u = 0.1 + (i * 37) % 80 / 100; v = 0.3 + (i * 23) % 34 / 100; printf " --drag %d:%d:%.2f,%.2f:%.2f,%.2f", f, k, x, y, u, v; x = u; y = v; f += k + (i % 4 ? 0 : 9) } }')
PLAY="--system 4100:5:0x10 --press 4300:5:0x10 --press 4400:5:0x10 --press 4500:5:0x10 --press 4600:5:0x10 --press 4700:5:0x10 --press 4800:5:0x10 --press 4900:99999:0x11"
fail=0
for g in $GAMES; do
    [ -x $BUILDS/$g/$g ] || { echo "$g: not built"; continue; }
    out=work/$g/replay
    rm -rf $out
    mkdir -p $out
    game() { # log [more...]
        log=$1; shift
        SPELUNK_HIDDEN_WINDOW=1 SPELUNK_REPORT_STATE=1 $BUILDS/$g/$g --roms "$ROMS" --saves $out --mute "$@" > $out/$log.log 2>&1 || true
    }
    played() { # name log at [more...]
        name=$1 log=$2 at=$3; shift 3
        game $log --frames $((at + frames * 3)) --play-replay $at:$out/$name.bin "$@"
        kept=$(sed -n "s/^replay: the player's board kept at frame \(.*\)/\1/p" $out/$log.log)
        back=$(sed -n "s/^replay: the player's board back at frame \(.*\)/\1/p" $out/$log.log)
        if grep -q '^replay: ended at frame [0-9]*, exactly as recorded' $out/$log.log && ! grep -q '^replay: not as recorded from' $out/$log.log &&
            [ -n "$kept" ] && [ "$kept" = "$back" ]; then
            echo "$g: $log: ok ($frames frames, $(wc -c < $out/$name.bin | tr -d ' ') bytes)"
        else
            echo "$g: $log: FAIL: $(grep '^replay:' $out/$log.log | tr '\n' ' ') ($out/$log.log)"; fail=1
        fi
    }
    check() { # name from [more...]
        name=$1 from=$2; shift 2
        game $name.record --frames $((from + LENGTH)) $PLAY $STICK --record-replay $from:$out/$name.bin "$@"
        frames=$(sed -n 's/^replay: \([0-9]*\) frames written.*/\1/p' $out/$name.record.log)
        if [ -z "$frames" ]; then
            echo "$g: $name: FAIL: not written ($out/$name.record.log)"; fail=1; return
        fi
        played $name $name 10
    }
    check plain $SET --features -rewind &
    check rewind $SET --features rewind --press $((SET + LENGTH / 2)):60:0x400 &
    wait
    check ahead $SET --features -rewind,run_ahead=2 &
    check power-on 1 --features -rewind &
    wait
    check slowdown $SET --features -rewind,slowdown=1 &
    frames=$(sed -n 's/^replay: \([0-9]*\) frames written.*/\1/p' $out/plain.record.log)
    # (on 10 s, done by 700; back through the moments kept since and the jump's; back past its start; on again)
    played plain seek 10 --press 60:2:0x08 --press 700:2:0x04 --press 800:2:0x04 --press 900:2:0x08 &
    wait
    played plain late 2000
    played plain watch 10 --replay-keys 60:..plllrrrp.r.pllrrbrrp.ud.l.r &
    wait
    places=$(awk '/^replay keys:/ { if (h[$6] && h[$6] != $8) bad++; if (h[$6] == $8) same++; h[$6] = $8 } END { print same + 0, bad + 0 }' $out/watch.log)
    case $places in
    0\ * | *\ [1-9]*) echo "$g: watch: FAIL: places come to again the same, not the same: $places ($out/watch.log)"; fail=1 ;;
    *) echo "$g: watch: places come to again, all the same: ${places% *}" ;;
    esac
    TOUCH="--window-size 540x1200 --touch-direct $FINGER"
    check touch $SET --features -rewind $TOUCH &
    check touch-rewind $SET --features rewind --press $((SET + LENGTH / 2)):60:0x400 $TOUCH &
    wait
done
exit $fail

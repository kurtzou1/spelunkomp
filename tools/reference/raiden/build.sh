#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
# Builds the reference run (board.sv, sim.cpp) with Verilator.
#   build.sh CORE OUT     (CORE: a clone of rmonic79's Arcade-Raiden_MiSTer; OUT: a folder)
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
CORE="$(cd "$1" && pwd)"
mkdir -p "$2"
OUT="$(cd "$2" && pwd)"
R="$CORE/rtl"
cp "$R/Raiden/main_ram_zeros.mem" "$OUT/"
mkdir -p "$OUT/rtl"
rm -f "$OUT/rtl/ucore"
ln -s "$R/ucore" "$OUT/rtl/ucore"
# One thing of the core is changed, in a copy. Its bus adapter now and then misses the V30's interrupt acknowledge (seen on the
# sub CPU when a fetch begins just before it), so the request stays up and the same interrupt is taken again as its routine
# ends: twice in about one frame of 15. A chip acknowledges every one, so here the request is also let go as the vector is read.
for top in main sub; do
    sed "s/if (cpu_irq_active && irq_pending)/if ((cpu_irq_active || (cpu_rd \&\& cpu_addr == 20'h000C8)) \&\& irq_pending)/" \
        "$R/Raiden/Raiden_${top}_top.sv" > "$OUT/${top}_top.sv"
    grep -q "cpu_addr == 20'h000C8" "$OUT/${top}_top.sv"
done
cd "$OUT"
verilator --cc --exe --build -j "${JOBS:-6}" -O3 --x-assign fast --x-initial fast --noassert -Wno-fatal -Wno-lint -Wno-style \
    -DSYNTHESIS=1 --top-module board --Mdir "$OUT/obj" -o sim -I"$R/ucore" -I"$R/Raiden/v30_new" \
    -CFLAGS "-O3 -std=c++17 -I$ROOT/machine" \
    "$R/common/savestate.sv" "$R/common/savestate_ram.sv" "$R/ucore/v30u_ss_pkg.sv" "$R/ucore/v30u_ucrom.sv" "$R/ucore/v30u_biu.sv" \
    "$R/ucore/v30u_eu.sv" "$R/ucore/v30_core.sv" "$R/Raiden/v30_new/v30_bus.sv" "$R/Raiden/v30/cpu_v30_bridge.sv" \
    "$R/Raiden/raiden_ce_gen.sv" "$R/Raiden/raiden_addr_main.sv" "$R/Raiden/raiden_addr_sub.sv" "$R/Raiden/raiden_sprite_mainbus.sv" \
    "$R/Raiden/Raiden_seibu_crtc.sv" "$R/Raiden/raiden_video_subbus.sv" "$R/Raiden/raiden_shared_ram.sv" \
    "$OUT/main_top.sv" "$OUT/sub_top.sv" "$HERE/board.sv" "$HERE/sim.cpp" \
    "$ROOT/machine/seibuv30_sound.cpp" "$ROOT/machine/z80.cpp" "$ROOT/machine/okim6295.cpp" "$ROOT/runtime/no_z80_blocks.cpp" \
    "$ROOT/third_party/ymfm_opl.cpp" "$ROOT/third_party/ymfm_opm.cpp" "$ROOT/third_party/ymfm_adpcm.cpp" "$ROOT/third_party/ymfm_pcm.cpp"
echo "ok: $OUT/obj/sim"

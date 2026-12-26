#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
# Builds the reference run of Raiden II's board (board.sv, sim.cpp) with Verilator.
#   build.sh CORE OUT     (CORE: a clone of MiSTer-devel's Arcade-Raiden2_MiSTer; OUT: a folder)
# Two things of the core are changed, in copies: its COP's random numbers are the harness's, so that both sides have the same;
# and the interrupt's request is let go as its vector is read, as its bus adapter now and then misses the V30's
# acknowledge, and the interrupt is then taken a second time (../raiden/build.sh).
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
CORE="$(cd "$1" && pwd)"
mkdir -p "$2"
OUT="$(cd "$2" && pwd)"
R="$CORE/rtl"
cp "$R/Raiden2/main_ram_zeros_64k.mem" "$OUT/"
mkdir -p "$OUT/rtl"
rm -f "$OUT/rtl/ucore"
ln -s "$R/ucore" "$OUT/rtl/ucore"
sed 's/rdata <= prng_scaled\[31:16\];/rdata <= board.random % (cop_prng_maxvalue + 16'"'"'d1);/' "$R/Raiden2/Raiden2_cop3.sv" > "$OUT/cop3.sv"
grep -q "board.random" "$OUT/cop3.sv"
sed "s/if (cpu_irq_active && irq_pending)/if ((cpu_irq_active || (cpu_rd \&\& cpu_addr == 20'h000C0)) \&\& irq_pending)/" "$R/Raiden2/Raiden2_main_top.sv" > "$OUT/main_top.sv"
grep -q "cpu_addr == 20'h000C0" "$OUT/main_top.sv"
cd "$OUT"
verilator --cc --exe --build -j "${JOBS:-6}" -O3 --x-assign fast --x-initial fast --noassert -Wno-fatal -Wno-lint -Wno-style \
    -DSYNTHESIS=1 -DCE_HALF_PLUS2=1 -DREADY_FIXED_HIGH=1 -DCE_STALL_ON=1 --top-module board --Mdir "$OUT/obj" -o sim -I"$R/ucore" \
    -CFLAGS "-O3 -std=c++17 -I$ROOT/machine" \
    "$R/common/savestate.sv" "$R/common/savestate_ram.sv" "$R/ucore/v30u_ss_pkg.sv" "$R/ucore/v30u_ucrom.sv" "$R/ucore/v30u_biu.sv" \
    "$R/ucore/v30u_eu.sv" "$R/ucore/v30_core.sv" "$R/ucore/v30_bus_demux.sv" "$R/Raiden2/v30/cpu_v30_bridge.sv" \
    "$R/Raiden2/raiden2_ce_gen.sv" "$R/Raiden2/raiden2_addr_main.sv" "$R/Raiden2/raiden2_sprite_mainbus.sv" \
    "$R/Raiden2/Raiden2_seibu_crtc.sv" "$OUT/cop3.sv" "$OUT/main_top.sv" "$HERE/board.sv" "$HERE/sim.cpp" \
    "$ROOT/machine/seibuv30_sound.cpp" "$ROOT/machine/z80.cpp" "$ROOT/machine/okim6295.cpp" "$ROOT/runtime/no_z80_blocks.cpp" \
    "$ROOT/third_party/ymfm_opl.cpp" "$ROOT/third_party/ymfm_opm.cpp" "$ROOT/third_party/ymfm_adpcm.cpp" "$ROOT/third_party/ymfm_pcm.cpp"
echo "ok: $OUT/obj/sim"

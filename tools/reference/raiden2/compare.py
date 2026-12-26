#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
# What the reference (sim.cpp) and the port did with the same program and controls, on the board with the COP.
#   compare.py OURS.ram REF.ram FROM [OURS.watch REF.pictures]
# OURS.ram: --ram-log; REF.ram: sim's RAMLOG (it may be shorter: still running). OURS.watch: SPELUNK_WATCH=68E-68F's output.
# "Shown" is what the picture is made of: the sprites, the layers and the text (0C000 to 0F7FF) and the colours (1F000 on).
# The rest of the RAM may be apart by itself: the core's COP has its sines from a table, so the last bits of a speed it turns
# out differ, and the word the program counts in as it waits depends on the last few clocks.
import collections, re, sys

N = 0x20000
a, b = open(sys.argv[1], "rb"), open(sys.argv[2], "rb")
start = int(sys.argv[3])
frames = same = play = 0
first = None
where = collections.Counter()
run = worst = 0
while True:
    x, y = a.read(N), b.read(N)
    if len(x) < N or len(y) < N:
        break
    f, frames = frames, frames + 1
    if f < start:
        continue
    x, y = x[:0x400] + bytes(0x400) + x[0x800:], y[:0x400] + bytes(0x400) + y[0x800:]
    same += x == y
    if x[0xC000:0xF800] == y[0xC000:0xF800] and x[0x1F000:] == y[0x1F000:]:
        play, run = play + 1, 0
    else:
        first = f if first is None else first
        run += 1
        worst = max(worst, run)
    if x != y:
        where.update(i for i in range(N) if x[i] != y[i] and not 0xF800 <= i < 0x10000)
shown = max(1, frames - start)
print(f"{frames} frames, compared from {start}: every byte the same in {same}, all that is shown in {play}"
      f" ({100 * play / shown:.2f}%), first apart at {first}, the longest time apart {worst}")
print("  the bytes most often apart (but for the stack):", ", ".join(f"{i:05X} ({n})" for i, n in where.most_common(8)))
if len(sys.argv) > 5:
    ours = {}
    for line in open(sys.argv[4]):
        m = re.match(r"write frame (\d+) clock (\d+) line \S+ main pc \w+ \[0068E\]", line)
        if m:
            ours[int(m[1])] = int(m[2])
    ref = [[int(v) for v in line.split()] for line in open(sys.argv[5])]
    ref = ref[:-1] if ref and len(ref[-1]) < 3 else ref
    both = [f for f in range(start, len(ref)) if f in ours and ref[f][0]]
    print(f"frames with no sprites handed over: ours {[f for f in range(start, len(ref)) if f not in ours][:12]},"
          f" the reference {[f for f in range(start, len(ref)) if not ref[f][0]][:12]}")
    if both:
        gaps = sorted(ours[f] - ref[f][0] for f in both)
        stops = sorted(r[2] for r in ref[start:])
        print(f"the sprites handed over: ours later by {gaps[len(gaps) // 2]} clocks (the middle one), least {gaps[0]}, most {gaps[-1]}")
        print(f"the core's own COP would stop the V30 for {stops[len(stops) // 2]} clocks a frame (the middle one), {stops[-1]} at most, of 288354")

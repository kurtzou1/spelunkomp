#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
# What the reference (sim.cpp) and the port did with the same program and controls.
#   compare.py OURS.ram REF.ram [FROM] [OURS.watch REF.msg]
# OURS.ram: --ram-log; REF.ram: sim's RAMLOG (it may be shorter: still running). OURS.watch: SPELUNK_WATCH=8000-800F's output.
#   late: a frame in which the game's count of frames (040E) stood still: the frame before's work was not done as the blank began
#   play: the screen's place (0D4C-0D52), the players' records (0B83, 26 bytes each) and the objects' first six bytes
#         (11BA on, 70 bytes each) and the layers' places are the same bytes on both sides
#   messages: each write by one CPU to the other's first 16 bytes: how much later ours makes the nth
import collections, re, sys

N = 0x10000
SCENE = [range(0xD4C, 0xD54), range(0xB83, 0xB83 + 0x4C), range(0xF000, 0xF040)] + [range(0x11BA + i * 0x70, 0x11BA + i * 0x70 + 6) for i in range(96)]
PLACES = [a for r in SCENE for a in r]

a, b = open(sys.argv[1], "rb"), open(sys.argv[2], "rb")
start = int(sys.argv[3]) if len(sys.argv) > 3 else 0
late = [[], []]
last = [None, None]
same = play = frames = 0
first = None
apart, run, worst = 0, 0, 0
while True:
    x, y = a.read(N), b.read(N)
    if len(x) < N or len(y) < N:
        break
    f, frames = frames, frames + 1
    for side, m in enumerate((x, y)):
        count = m[0x40E] | m[0x40F] << 8
        if last[side] == count and f >= start:
            late[side].append(f)
        last[side] = count
    if f < start:
        continue
    apart += sum(1 for i in range(N) if x[i] != y[i]) if x != y else 0
    same += x == y
    if all(x[i] == y[i] for i in PLACES):
        play, run = play + 1, 0
    else:
        first = f if first is None else first
        run += 1
        worst = max(worst, run)
shown = max(1, frames - start)
print(f"{frames} frames, compared from {start}: play the same in {play} ({100 * play / shown:.2f}%), first apart at {first}, the longest time apart {worst};"
      f" {apart / shown:.1f} bytes of 65536 differ a frame")
print(f"late frames: ours {len(late[0])}, the reference {len(late[1])}, the same ones {len(set(late[0]) & set(late[1]))}")
print("  only ours:", sorted(set(late[0]) - set(late[1]))[:20], " only the reference's:", sorted(set(late[1]) - set(late[0]))[:20])
if len(sys.argv) > 5:
    ours = {"main": [], "sub": []}
    for line in open(sys.argv[4]):
        m = re.match(r"write frame \d+ clock (\d+) line \S+ (\w+) pc \w+ \[(\w+)\] = (\w+)", line)
        if m:
            at, v, t = int(m[3], 16), int(m[4], 16), int(m[1])
            told = ours[m[2]]
            if at & 1 and told and told[-1][0] == t and told[-1][1] == (at & 14):
                told[-1][2] |= v << 8
            else:
                told.append([t, at & 14, v << 8 * (at & 1)])
    ref = {"main": [], "sub": []}
    for line in open(sys.argv[5]):
        w = line.split()
        if len(w) == 4:
            ref[w[1]].append([int(w[0]), int(w[2], 16), int(w[3], 16)])
    # (the main CPU's orders alone: what is not 0 written to the first word)
    p = [m for m in ours["main"] if m[1] == 0 and m[2]]
    q = [m for m in ref["main"] if m[1] == 0 and m[2]]
    n = 0
    while n < min(len(p), len(q)) and p[n][2] == q[n][2]:
        n += 1
    gaps = sorted(x[0] - y[0] for x, y in zip(p[:n], q[:n]))
    if gaps:
        print(f"orders to the sub CPU: the first {n} of {min(len(p), len(q))} the same; ours later by {gaps[len(gaps) // 2]} clocks (the middle one),"
              f" 5% {gaps[len(gaps) // 20]}, 95% {gaps[-1 - len(gaps) // 20]}, least {gaps[0]}, most {gaps[-1]}")
        print("  a frame is 167680 clocks; within one line (640):", f"{100 * sum(abs(g) < 640 for g in gaps) / len(gaps):.1f}%")

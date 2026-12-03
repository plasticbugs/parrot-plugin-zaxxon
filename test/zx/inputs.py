#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026 Parrot Cart
"""inputs.py SCRIPT OUT [FRAMES] -- an input script (frame name hex) as a
byte a frame: what's held from frame n + 1 on is byte n. For bench.c."""
import sys

BITS = {"right": 1, "left": 2, "down": 4, "up": 8, "fire": 16, "start1": 32, "start2": 64, "coin": 128}
frames = int(sys.argv[3]) if len(sys.argv) > 3 else 18000
held, out, events = 0, bytearray(), {}
for line in open(sys.argv[1]):
    w = line.split()
    if len(w) == 3:
        events.setdefault(int(w[0]), []).append((w[1], int(w[2], 16)))
for n in range(frames):
    for name, v in events.get(n, []):
        held = held | BITS[name] if v else held & ~BITS[name]
    out.append(held)
open(sys.argv[2], "wb").write(out)

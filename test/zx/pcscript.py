#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026 Parrot Cart
"""pcscript.py SCRIPT OUT MS [FRAMES] -- a recorded game (frame name hex) as
the console model's PC_SCRIPT: the stick, the fire button and the keypad,
each at the millisecond its frame is at when the game's first list is made
at MS. The coin is keypad *, player 1's start keypad 1."""
import sys

T = 16.683                              # a TV frame on the model (test/host/host.c's FRAME_US)
ms0 = float(sys.argv[3])
frames = int(sys.argv[4]) if len(sys.argv) > 4 else 1 << 30
events = {}
for line in open(sys.argv[1]):
    w = line.split()
    if len(w) == 3 and int(w[0]) < frames:
        events.setdefault(int(w[0]), []).append((w[1], int(w[2], 16) != 0))
held, out, joy, key = set(), [], "", ""
for n in sorted(events):
    for name, on in events[n]:
        (held.add if on else held.discard)(name)
    j = "+".join(k for k in ("up", "down", "left", "right", "fire") if k in held)
    k = "*" if "coin" in held else "1" if "start1" in held else "2" if "start2" in held else ""
    at = round(ms0 + n * T)
    if j != joy:
        out.append(f"{at}:joy={j}")
    if k != key:
        out.append(f"{at}:key={k}")
    joy, key = j, k
with open(sys.argv[2], "w") as f:
    for i in range(0, len(out), 8):
        f.write(" ".join(out[i:i + 8]) + "\n")

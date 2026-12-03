#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026 Parrot Cart
"""triggers.py MAME.taps PLUGIN.txt -- the sounds the plugin starts and stops
against those MAME's driver would, from MAME's own log of the port writes.

The rules are zaxxon_a.cpp's (zaxxon_sound_a_w, _b_w, _c_w), written again
here. MAME starts two of the sounds only if their recording isn't playing.
There's no recording here, so for those two a sound counts as playing for
as long as the plugin's own does (M-EXP 112 frames, ALARM 3 36)."""
import sys

LOOP, AGAIN, ONCE = 0, 1, 2
RULES = {
    0: [(0x04, "ship-c-flight", LOOP), (0x08, "ship-d-flight", LOOP), (0x10, "homing-missile", LOOP), (0x20, "base-missile", AGAIN),
        (0x40, "laser-force-field", LOOP), (0x80, "battleship-boss", LOOP)],
    1: [(0x10, "s-exp-enemy-hit", AGAIN), (0x20, "m-exp-plane-lost", ONCE), (0x80, "cannon-player-shot", AGAIN)],
    2: [(0x01, "shot-enemy-and-coin", AGAIN), (0x04, "alarm2-target-lock", AGAIN), (0x08, "alarm3-low-fuel", ONCE)],
}
LENGTH = {"m-exp-plane-lost": 112, "alarm3-low-fuel": 36}

want, state, until = [], [0xFF, 0xFF, 0xFF], {}
for line in open(sys.argv[1]):
    name, frame, addr, data = line.split()[:4]
    if name != "snd2":
        continue
    frame, port, data = int(frame), int(addr, 16) & 3, int(data, 16)
    if port == 3:
        continue
    diff, state[port] = data ^ state[port], data
    for bit, sound, how in RULES[port]:
        if not diff & bit:
            continue
        if data & bit:
            if how == LOOP:
                want.append((frame, sound, 0))
        elif how != ONCE or until.get(sound, -1) < frame:
            want.append((frame, sound, 1))
            if how == ONCE:
                until[sound] = frame + LENGTH[sound]
got = []
for line in open(sys.argv[2]):
    frame, sound, on = line.split()
    got.append((int(frame), sound, int(on)))
same = sum(a == b for a, b in zip(want, got))
print(f"sound triggers: {same} of {len(want)} the same, in order (the plugin has {len(got)})")
counts = {}
for _, sound, on in want:
    if on:
        counts[sound] = counts.get(sound, 0) + 1
print("  starts: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
if want != got:
    for a, b in zip(want, got):
        if a != b:
            print("  first difference: MAME", a, "plugin", b)
            break
    sys.exit(1)

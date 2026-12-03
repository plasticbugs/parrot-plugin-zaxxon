#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2026 Parrot Cart
"""heal.py OUT -- after tools/mame-heal.sh LISTS.bin OUT: the hit run's video
RAM and registers against the clean run's. The tool itself wants register 1
to be E0 at the end, and this plugin's 16x16 sprites make it E2, so it says
FAIL for that alone. Exits 1 if the two runs end differently."""
import sys

out = sys.argv[1]
clean, hit = (open(f"{out}/{d}/vram.bin", "rb").read() for d in ("clean", "hit"))
rc, rh = (open(f"{out}/{d}/regs.txt").read().split() for d in ("clean", "hit"))
bad = rc != rh
print("registers  clean", *rc, "  hit", *rh)
for name, lo, hi in (("patterns", 0, 0x1800), ("names", 0x1800, 0x1B00), ("sprites", 0x1B00, 0x1B80),
                     ("colours", 0x2000, 0x3800), ("sprite patterns", 0x3800, 0x4000)):
    n = sum(clean[a] != hit[a] for a in range(lo, hi))
    print(f"{name:16} {n} of {hi - lo} bytes differ")
    bad |= n > 0
sys.exit(1 if bad else 0)

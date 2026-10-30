"""XIP base by difference histogram.

Thumb function pointers (odd words) minus offsets of `push {..., lr}` prologues
(encoding 0xB5xx, or push.w 0xE92D 0x4xxx) peak at the true mapping base.
The same is done for even words vs NUL-preceded string starts.
Usage: py -P find_xip_base2.py <flash.bin>
"""
import re
import sys

import numpy as np

flash = open(sys.argv[1], "rb").read()
arr = np.frombuffer(flash[: len(flash) // 4 * 4], dtype="<u4")

pro = [o for o in range(0, len(flash) - 4, 2)
       if flash[o + 1] == 0xB5 or (flash[o:o + 2] == b"\x2d\xe9" and flash[o + 3] & 0x40)]
pro = np.array(pro, dtype=np.int64)
strs = np.array([m.start() + 1 for m in re.finditer(rb"\x00[\x20-\x7e]{6,}\x00", flash)], dtype=np.int64)
print(f"prologues {len(pro)}, strings {len(strs)}")

for label, sel, targets in (
        ("code", (arr & 1) == 1, pro),
        ("strings", (arr & 3) == 0, strs)):
    for lo, hi in ((0x00800000, 0x00900000), (0x00C00000, 0x01000000)):
        w = arr[sel & (arr >= lo) & (arr < hi)].astype(np.int64) & ~1
        if not len(w):
            continue
        w = np.unique(w)
        diffs = (w[:, None] - targets[None, :]).ravel()
        diffs = diffs[(diffs >= lo - len(flash)) & (diffs < hi)]
        vals, counts = np.unique(diffs, return_counts=True)
        top = np.argsort(counts)[::-1][:5]
        print(f"{label} pointers in [0x{lo:x},0x{hi:x}) n={len(w)}:",
              ", ".join(f"0x{vals[i]:08x}x{counts[i]}" for i in top))

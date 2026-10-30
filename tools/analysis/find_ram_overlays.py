"""Locate flash sources of RAM-resident code.

For RAM pointers (odd words in 0x800000..0x880000) grouped into 4 KiB windows,
find the flash offset delta that maps the most pointers onto push-prologues.
Also directly search for the reset handler candidate by trying every
prologue p as a source for 0x804C40.
Usage: py -P find_ram_overlays.py <flash.bin>
"""
import sys

import numpy as np

flash = open(sys.argv[1], "rb").read()
arr = np.frombuffer(flash[: len(flash) // 4 * 4], dtype="<u4").astype(np.int64)
pro = np.array([o for o in range(0, len(flash) - 4, 2)
                if flash[o + 1] == 0xB5 or (flash[o:o + 2] == b"\x2d\xe9" and flash[o + 3] & 0x40)],
               dtype=np.int64)
ptr = np.unique(arr[((arr & 1) == 1) & (arr >= 0x800000) & (arr < 0x880000)] & ~1)
print("RAM code pointers:", len(ptr))
windows = {}
for w in ptr:
    windows.setdefault(int(w) & ~0x3FFF, []).append(int(w))
for win in sorted(windows):
    ws = np.array(windows[win], dtype=np.int64)
    if len(ws) < 4:
        continue
    d = (ws[:, None] - pro[None, :]).ravel()
    vals, cnt = np.unique(d, return_counts=True)
    i = np.argsort(cnt)[::-1][:2]
    print(f"window 0x{win:06x} n={len(ws):4}: delta 0x{vals[i[0]]:x} x{cnt[i[0]]}"
          f"  (next 0x{vals[i[1]]:x} x{cnt[i[1]]})  => flash_off = addr - delta")

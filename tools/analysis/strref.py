"""For each substring, print its flash offset, runtime VA, and every literal-pool word pointing at it.
Usage: py -P strref.py <flash.bin> <substring> [substring...]
"""
import re
import struct
import sys

from slmap import MAPS

flash = open(sys.argv[1], "rb").read()


def vas(o):
    return [o + d for lo, hi, d in MAPS if lo <= o + d < hi]


for s in sys.argv[2:]:
    needle = s.encode("latin1")
    for m in re.finditer(re.escape(needle), flash):
        o = m.start()
        while o > 0 and 0x20 <= flash[o - 1] < 0x7F:
            o -= 1
        for va in vas(o):
            refs = [hex(x.start() + d) for x in re.finditer(re.escape(struct.pack("<I", va)), flash)
                    for lo, hi, d in MAPS if lo <= x.start() + d < hi]
            print(f"{s!r}: flash 0x{o:06x} va 0x{va:08x} literal@ {refs}")

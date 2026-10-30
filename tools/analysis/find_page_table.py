"""Locate the stock UI page descriptor tables by pointers to "pstr_pageN_process"
names, then dump the surrounding words. XIP: va = flash offset + 0xC00000.
Usage: py -I find_page_table.py <flash.bin> <strings_xrefs.tsv>
"""
import struct
import sys

XIP = 0xC00000
img = open(sys.argv[1], "rb").read()
names = {}
for line in open(sys.argv[2], encoding="utf-8", errors="replace"):
    f = line.rstrip("\n").split("\t")
    if len(f) >= 2 and f[1].startswith("pstr_page"):
        names[int(f[0], 16)] = f[1]

def word(off):
    return struct.unpack_from("<I", img, off)[0]

def label(v):
    if v in names:
        return names[v]
    if XIP <= v < XIP + len(img) and v & 1:
        return "code %08x" % (v - 1)
    if XIP <= v < XIP + len(img):
        s = img[v - XIP:v - XIP + 40].split(b"\0")[0]
        if 3 <= len(s) and all(32 <= c < 127 for c in s):
            return repr(s.decode())
    return ""

hits = []
for va, name in sorted(names.items()):
    pat = struct.pack("<I", va)
    off = img.find(pat)
    while off >= 0:
        hits.append((off, name))
        off = img.find(pat, off + 1)
for off, name in hits:
    print("== %s referenced at va %08x" % (name, off + XIP))
    for k in range(-2, 8):
        o = off + 4 * k
        v = word(o)
        print("  %08x: %08x %s" % (o + XIP, v, label(v)))

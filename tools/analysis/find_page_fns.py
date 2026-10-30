"""For each pstr_pageN_process literal, find the containing function (functions.tsv)
and every data word pointing at it (Thumb |1) — i.e. the page dispatch table.
Usage: py -I find_page_fns.py <flash.bin> <export dir>
"""
import bisect
import re
import struct
import sys

XIP = 0xC00000
img = open(sys.argv[1], "rb").read()
d = sys.argv[2]
fns = []
for line in open(d + "/functions.tsv"):
    f = line.split("\t")
    if re.fullmatch(r"[0-9a-f]{8}", f[0]):
        fns.append((int(f[0], 16), int(f[2])))
fns.sort()
starts = [a for a, _ in fns]

def containing(va):
    i = bisect.bisect_right(starts, va) - 1
    return fns[i] if i >= 0 and va < fns[i][0] + fns[i][1] + 64 else None

pages = {}
for line in open(d + "/strings_xrefs.tsv", encoding="utf-8", errors="replace"):
    f = line.rstrip("\n").split("\t")
    if len(f) >= 2 and re.fullmatch(r"pstr_page\d+_process", f[1]):
        pat = struct.pack("<I", int(f[0], 16))
        off = img.find(pat)
        while off >= 0:
            fn = containing(off + XIP)
            if fn:
                pages.setdefault(f[1], set()).add(fn[0])
            off = img.find(pat, off + 1)

def num(s):
    return int(re.search(r"\d+", s).group())

for name in sorted(pages, key=num):
    for fn in sorted(pages[name]):
        refs = []
        pat = struct.pack("<I", fn | 1)
        off = img.find(pat)
        while off >= 0:
            refs.append("%08x" % (off + XIP))
            off = img.find(pat, off + 1)
        print("%-22s fn %08x  ptr@ %s" % (name, fn, " ".join(refs) or "-"))

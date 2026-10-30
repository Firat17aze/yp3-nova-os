"""Counts how many db_audio.db paths exist under a media root.
Usage: py -I check_media.py <dbroot dir> <media root>
"""
import os
import sys

db = open(os.path.join(sys.argv[1], "db_audio.db"), "rb").read()
n = len(db) // 542
ok, miss = 0, []
for i in range(n):
    p = db[i * 542:i * 542 + 255].split(b"\0")[0].decode("utf-8", "replace")
    f = os.path.join(sys.argv[2], p[3:].replace("\\", os.sep))   # drop "0:\"
    if os.path.exists(f):
        ok += 1
    elif len(miss) < 3:
        miss.append(ascii(f))
print("exist", ok, "of", n)
for m in miss:
    print("missing", m)

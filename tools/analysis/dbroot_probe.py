"""Probe DBROOT artist/album index layout (reverse-engineering helper)."""
import struct
import sys

base = sys.argv[1]
aud = open(base + "/db_audio.db", "rb").read()
R = 542
N = len(aud) // R


def field(i, o, n=16):
    return aud[i * R + o:i * R + o + n].split(b"\0")[0]


for name, fo in (("db_artist.db", 526), ("db_album.db", 510)):
    d = open(f"{base}/{name}", "rb").read()
    ents = []
    for k in range(len(d) // 24):
        rec = d[k * 24:k * 24 + 24]
        if not any(rec):
            continue
        cnt, off = struct.unpack_from("<II", rec, 16)
        ents.append((k, rec[:16].split(b"\0")[0], cnt, off))
    print(name, "nonzero 24B records:", len(ents), "last index:", ents[-1][0])
    for e in ents[:6]:
        print("  ", e[0], e[1], e[2], hex(e[3]))
    plaus = [e for e in ents if e[2] < 5000]
    print("   cnt<5000:", len(plaus), " sum cnt:", sum(e[2] for e in plaus))
    offs = sorted(e[3] for e in plaus)
    print("   off min/max:", hex(offs[0]), hex(offs[-1]))
    # Hypothesis H1: off is an absolute byte offset into this file holding u32 track indices.
    # Hypothesis H2: off is a byte offset into db_tag.db.
    tag = open(f"{base}/db_tag.db", "rb").read()
    for label, blob in (("self", d), ("db_tag", tag)):
        ok = bad = 0
        for k, nm, cnt, off in plaus[:400]:
            for j in range(min(cnt, 50)):
                p = off + 4 * j
                if p + 4 > len(blob):
                    bad += 1
                    continue
                idx = struct.unpack_from("<I", blob, p)[0]
                if idx < N and field(idx, fo) == nm:
                    ok += 1
                else:
                    bad += 1
        print(f"   H[{label}] ok={ok} bad={bad}")
    # Does any track carry this name? Count db_audio matches directly.
    k, nm, cnt, off = plaus[0]
    hits = [i for i in range(N) if field(i, fo) == nm]
    print("   first entry", nm, "cnt", cnt, "db_audio hits", hits[:10])

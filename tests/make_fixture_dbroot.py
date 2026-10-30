#!/usr/bin/env python3
"""Write the fictional DBROOT used by the host tests.

Same 542-byte record / 24-byte group layout as tools/host/make_demo_data.py
(which documents it), but file names follow the "Artist - Title.mp3" pattern
so the title-stripping logic is exercised. No personal data.

Usage: python tests/make_fixture_dbroot.py <out_dir>
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "host"))
import make_demo_data as demo  # noqa: E402


def record(title, artist, album):
    name = "%s - %s.mp3" % (artist, title)
    path = "0:\\MUSICAS\\%s\\%s\\%s" % (artist, album, name)
    rec = bytearray(demo.REC)
    pb, nb = path.encode("utf-8"), name.encode("utf-8")
    rec[0:len(pb)] = pb
    rec[255:255 + len(nb)] = nb
    ab, rb = demo.fix16(album, "album"), demo.fix16(artist, "artist")
    rec[510:510 + len(ab)] = ab
    rec[526:526 + len(rb)] = rb
    return bytes(rec)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join("build", "fixture_dbroot")
    os.makedirs(out, exist_ok=True)
    files = {
        "db_audio.db": b"".join(record(*t) for t in demo.TRACKS),
        "db_artist.db": demo.group_index(1),
        "db_album.db": demo.group_index(2),
    }
    for n, data in files.items():
        with open(os.path.join(out, n), "wb") as f:
            f.write(data)
    print("fixture DBROOT: %d tracks -> %s" % (len(demo.TRACKS), out))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Check that a 2 MiB SL6801 flash dump YOU made matches the stock firmware
the NOVA patch was developed against (YP3 2.0.43), and that the AG7 patch
preconditions hold. Read-only, offline. Never prints PSMP contents.

Usage: python tools/host/verify_stock.py <your_dump.bin>
Exit code 0 = compatible, 1 = not compatible.
"""
import hashlib
import struct
import sys

import mkpatch_ag7 as mk

REF = {  # SHA-256 of the stock regions on the unit the project was developed on
    "bootloader": "47fe9ad6074d83b8d2a0619bdfb66a021bd94ba4e86abdfaeda574952ed038af",
    "FIRM": "e2a7b86339030b94268dac7d562a167613a3e769c866790353b4921cad85dbdc",
    "TONE": "7f2882af95534ec56c6261ac14c74ddcf9a83c8deb4b5e97e333b2ee3f8b4ace",
}
ok = True


def check(cond, msg):
    global ok
    print(("PASS  " if cond else "FAIL  ") + msg)
    ok &= bool(cond)


def main():
    img = open(sys.argv[1], "rb").read()
    check(len(img) == 0x200000, f"size is 2 MiB ({len(img)} bytes)")
    check(img[:4] == b"HLKJ", "HLKJ bootloader header at offset 0")
    check(hashlib.sha256(img[:0xD000]).hexdigest() == REF["bootloader"], "bootloader region matches reference")
    cnt = struct.unpack_from("<I", img, 0xD000)[0]
    parts = {}
    for i in range(min(cnt, 8)):
        e = 0xD000 + 16 * (i + 1)
        off, ln = struct.unpack_from("<II", img, e + 4)
        parts[img[e:e + 4].decode("latin-1")] = (off, ln, struct.unpack_from("<H", img, e + 12)[0])
    for name in ("FIRM", "TONE"):
        if name not in parts:
            check(False, f"partition {name} present")
            continue
        off, ln, crc = parts[name]
        data = img[off:off + ln]
        check(mk.crc16(data) == crc, f"{name} CRC16 0x{crc:04X} matches its data")
        check(hashlib.sha256(data).hexdigest() == REF[name], f"{name} matches the reference stock build")
    check(img[0x10DD34:0x10DD38] == bytes.fromhex("f6f7f6fa"), "hook site 0x00D0DD34 holds stock 'bl page24_init'")
    check(img[0x1A0570:0x1A0570 + 136] == bytes(136), "Gate area is zero-filled (not already patched)")
    check(img[0x1A4000:0x1FB000] == b"\xff" * (0x1FB000 - 0x1A4000), "NOVA payload area is erased")
    print("RESULT: " + ("compatible stock image" if ok else "NOT compatible - do not build a candidate from it"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

"""Wraps a full flash image into an SD update file (update.up) for the SL6801
bootloader. Writing it to a card is a manual, separate step; this only builds a file.

Format (bootloader sd_update @0x827850, see docs/firmware/UPDATE_UP_FORMAT.md):
  0x000 "CONFIG"            checked (memcmp 5)
  0x006 u32 header size     0x100; file offset of flash byte 0
  0x010 u32 image size
  0x014 u16 crc16(image)    written for fwhelper compatibility; the bootloader
                            verifies its own running CRC against flash read-back
  0x016 "SL6801"            checked (memcmp 6)
  0x0FE bytes 55 AA
  0x100 flash image from offset 0. The bootloader writes file[0x100+0xD000:]
        to flash 0xD000.. (bootloader area 0..0xD000 is never rewritten) and
        skips the update when the FIRM timestamp equals the one in flash.

Usage: py -I mkupdate.py <stock.bin> <patched.bin> <out update.up>
"""
import hashlib
import struct
import sys

PARTITION_START = 0xD000
PSMP = 0x1FC000          # settings/NV: must stay untouched


def crc16(data):
    c = 0xFFFF
    for b in data:
        t = (c >> 8) ^ b
        t ^= t >> 4
        c = ((c << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return c


def main():
    stock = open(sys.argv[1], "rb").read()
    img = open(sys.argv[2], "rb").read()
    assert len(img) == len(stock)
    assert img[:PARTITION_START] == stock[:PARTITION_START], "bootloader area differs"
    assert img[PSMP:] == stock[PSMP:], "PSMP differs"
    # last byte that differs from erased flash below PSMP, rounded to a 4 KiB sector
    end = PSMP
    while end > PARTITION_START and img[end - 1] == 0xFF:
        end -= 1
    end = (end + 0xFFF) & ~0xFFF
    # --cover <img>: extend the write (erase) range to also cover where another image
    # (e.g. the NOVA candidate) wrote, so a restore returns those sectors to this image's
    # bytes (0xFF in stock) instead of leaving orphan data behind.
    if "--cover" in sys.argv:
        cov = open(sys.argv[sys.argv.index("--cover") + 1], "rb").read()
        ce = PSMP
        while ce > PARTITION_START and cov[ce - 1] == img[ce - 1]:
            ce -= 1
        ce = (ce + 0xFFF) & ~0xFFF
        if ce > end:
            end = ce
    assert end <= PSMP
    body = img[:end]
    assert struct.unpack_from("<I", body, 0xE004)[0] != struct.unpack_from("<I", stock, 0xE004)[0], \
        "FIRM timestamp unchanged: bootloader would skip the update"
    hdr = bytearray(0x100)   # zero padding, as in vendor packages (the AG3 version used 0xFF)
    hdr[0:6] = b"CONFIG"
    struct.pack_into("<I", hdr, 6, 0x100)
    struct.pack_into("<I", hdr, 0x10, len(body))
    struct.pack_into("<H", hdr, 0x14, crc16(body))
    hdr[0x16:0x1C] = b"SL6801"
    hdr[0xFE:0x100] = b"\x55\xaa"   # byte order 55 AA (packing 0x55AA little-endian gave AA 55)
    out = bytes(hdr) + body
    open(sys.argv[3], "wb").write(out)
    blocks = (len(out) - PARTITION_START) >> 9
    print("update.up: %d bytes, image 0..%06x, bootloader writes %06x..%06x (%d x 512 B)" %
          (len(out), end, PARTITION_START, PARTITION_START + blocks * 512, blocks))
    print("sha256", hashlib.sha256(out).hexdigest().upper())


main()

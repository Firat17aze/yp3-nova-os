"""SL6801 YP3 2.0.43 address map: runtime VA <-> flash offset (see docs/firmware/FIRMWARE_LAYOUT.md)."""
import struct

BOOT_BASE, BOOT_FLASH, BOOT_SIZE = 0x81FBC0, 0x60, 51436
MAPS = [
    (0x804800, 0x805800, 0x804800 - 0xE030),          # FIRM RAM block (FACT: loadCrc)
    (BOOT_BASE, BOOT_BASE + BOOT_SIZE, BOOT_BASE - BOOT_FLASH),  # bootloader (FACT: HLKJ)
    (0x80C000, 0x81AACC, 0x7D37D0),                   # RAM overlay (HYPOTHESIS, strong)
    (0xC00000, 0xE00000, 0xC00000),                   # XIP (FACT: pointer histogram)
]


def off(va):
    for lo, hi, d in MAPS:
        if lo <= va < hi:
            return va - d
    return None


def word(flash, va):
    o = off(va)
    return None if o is None or o + 4 > len(flash) else struct.unpack_from("<I", flash, o)[0]


def cstr(flash, va, limit=200):
    o = off(va)
    if o is None:
        return None
    e = flash.find(b"\0", o, o + limit)
    return flash[o:e if e >= 0 else o + limit].decode("latin1")

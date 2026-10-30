#!/usr/bin/env python3
"""
scripts/mkpatch_ag7.py -- AG7 SPI Flash Patcher for Smartlink SL6801 (MP3 GENAI).

AG7 Architecture:
- Places Gate at 0x1A0570 (VA 0x00DA0570)
- Patches 0x00D0DD34 (bl page24_init in switch_page) -> bl Gate
- Gate verifies trailer and CRC16 of NOVA OS payload at 0x1A4000 (VA 0x00DA4000)
- On success: branches to 0x00DA4001 (nova_entry)
- On fallback: branches to 0x00D04325 (page24_init)
- Both paths preserve r0-r3 and return cleanly to switch_page (0x00D0DD38)
- Updates FIRM partition header (size and CRC16) and timestamp
"""
import hashlib
import struct
import sys

XIP          = 0xC00000
NOVA_FLASH   = 0x1A4000
NOVA_MAX_END = 0x1FB000
PTABLE       = 0xD000
GATE_FLASH   = 0x1A0570
GATE_VA      = XIP + GATE_FLASH          # 0x00DA0570
NOVA_MAGIC   = 0x41564F4E                # 'NOVA'
HOOK_VA      = 0x00D0DD34                # bl page24_init inside switch_page
PAGE24_INIT  = 0x00D04324                # original bl target (Gate fallback)
OLD_HOOK_VA  = 0x00D00DCE                # legacy AG5 hook; must stay stock
STUB10_OFF   = 0x00D0F0E6 - XIP          # 0x10F0E6
STUB24_OFF   = 0x00D0F134 - XIP          # 0x10F134

# 112 bytes of Gate machine code (verified on physical chip)
GATE_CODE_PREFIX = bytes.fromhex(
    "0fb41c481c491d4a4318d3f800c0184b9c4528d14318d3f804c08c4523d1d3f8"
    "08c094451fd1d3f80cc0154b9c451ad14ff6ff73411888420ed210f801cb8cea"
    "132c8cea1c1c1b0283ea0c0383ea4c1383ea0c339bb2eee792b2934203d1dff8"
    "20c00fbc6047dff81cc00fbc604700bf"
)

def crc16(data):
    """CRC-16/CCITT-FALSE (init 0xFFFF, poly 0x1021)."""
    c = 0xFFFF
    for b in data:
        t = (c >> 8) ^ b
        t ^= t >> 4
        c = ((c << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return c

def _fields(src, dst):
    off = dst - (src + 4)
    if not (-(1 << 24) <= off < (1 << 24) and off % 2 == 0):
        raise ValueError(f"branch offset out of range: {off}")
    s = (off >> 24) & 1
    i1, i2 = (off >> 23) & 1, (off >> 22) & 1
    j1, j2 = (1 - i1) ^ s, (1 - i2) ^ s
    return s, j1, j2, (off >> 12) & 0x3FF, (off >> 1) & 0x7FF

def thumb_bl(src, dst):
    s, j1, j2, imm10, imm11 = _fields(src, dst)
    hw1 = 0xF000 | (s << 10) | imm10
    hw2 = 0xD000 | (j1 << 13) | (j2 << 11) | imm11
    return struct.pack("<HH", hw1, hw2)

def decode_bw(hw1, hw2, pc):
    s = (hw1 >> 10) & 1
    imm10 = hw1 & 0x3FF
    j1, j2, imm11 = (hw2 >> 13) & 1, (hw2 >> 11) & 1, hw2 & 0x7FF
    i1, i2 = (1 - (j1 ^ s)) & 1, (1 - (j2 ^ s)) & 1
    imm25 = (s << 24) | (i1 << 23) | (i2 << 22) | (imm10 << 12) | (imm11 << 1)
    if imm25 & (1 << 24):
        imm25 -= (1 << 25)
    return pc + 4 + imm25

def build_gate(nova_len, nova_crc, entry_va, fallback_va):
    crc_word = (nova_crc & 0xFFFF) | (((~nova_crc) & 0xFFFF) << 16)
    return GATE_CODE_PREFIX + struct.pack(
        "<IIIIII", NOVA_MAGIC, XIP + NOVA_FLASH, nova_len, crc_word,
        entry_va | 1, fallback_va | 1)

def build_trailer(nova_len, nova_crc, entry_va):
    crc_word = (nova_crc & 0xFFFF) | (((~nova_crc) & 0xFFFF) << 16)
    return struct.pack("<IIII", NOVA_MAGIC, nova_len, crc_word, entry_va | 1)

def patch_image(stock_path, nova_path, out_path):
    img = bytearray(open(stock_path, "rb").read())
    nova = open(nova_path, "rb").read()
    entry = 0x00DA4001 & ~1

    nova_crc = crc16(nova)
    trailer = build_trailer(len(nova), nova_crc, entry)
    nend = NOVA_FLASH + len(nova) + len(trailer)
    if nend > NOVA_MAX_END:
        raise ValueError(f"NOVA payload length {len(nova)} exceeds max flash limit 0x{NOVA_MAX_END:X}")
    if img[NOVA_FLASH:nend] != b"\xff" * (len(nova) + len(trailer)):
        raise ValueError("NOVA flash target area (0x1A4000) is not clean 0xFF in stock image")
    img[NOVA_FLASH:NOVA_FLASH + len(nova)] = nova
    img[NOVA_FLASH + len(nova):nend] = trailer

    gate = build_gate(len(nova), nova_crc, entry, PAGE24_INIT)
    if GATE_FLASH + len(gate) > 0x1A1000:
        raise ValueError("Gate exceeds padding boundary into TONE partition")
    if img[GATE_FLASH:GATE_FLASH + len(gate)] != b"\x00" * len(gate):
        raise ValueError("Gate flash area (0x1A0570) is not clean 0x00 in stock image")
    img[GATE_FLASH:GATE_FLASH + len(gate)] = gate

    # Patch hook at 0x00D0DD34: bl page24_init -> bl Gate
    hoff = HOOK_VA - XIP
    orig = bytes(img[hoff:hoff + 4])
    if orig != bytes.fromhex("f6f7f6fa"):
        raise ValueError(f"Unexpected bytes at hook 0x{HOOK_VA:08X}: {orig.hex()} (expected f6f7f6fa)")
    hw1, hw2 = struct.unpack("<HH", orig)
    tgt = decode_bw(hw1, hw2, HOOK_VA)
    if tgt != PAGE24_INIT:
        raise ValueError(f"Hook points to 0x{tgt:08X}, expected page24_init 0x{PAGE24_INIT:08X}")
    newb = thumb_bl(HOOK_VA, GATE_VA)
    nhw1, nhw2 = struct.unpack("<HH", newb)
    assert decode_bw(nhw1, nhw2, HOOK_VA) == GATE_VA, "Patched BL does not target Gate"
    img[hoff:hoff + 4] = newb

    # Verify AG5 hook at 0x00D00DCE remains stock
    oh = OLD_HOOK_VA - XIP
    if bytes(img[oh:oh + 4]) != bytes.fromhex("0cf087be"):
        raise ValueError("0x00D00DCE is not stock! AG7 must keep AG5 hook stock")

    # Verify page 10 and 24 dispatch stubs remain stock
    if bytes(img[STUB10_OFF:STUB10_OFF + 4]) != bytes.fromhex("f2f71ffb"):
        raise ValueError("Stub page 10 is not stock")
    if bytes(img[STUB24_OFF:STUB24_OFF + 4]) != bytes.fromhex("f4f7ecff"):
        raise ValueError("Stub page 24 is not stock")

    # Update FIRM partition header in partition table (PTABLE)
    ts = struct.unpack_from("<I", img, 0xE004)[0]
    struct.pack_into("<I", img, 0xE004, (ts + 1) & 0xFFFFFFFF)
    cnt = struct.unpack_from("<I", img, PTABLE)[0]
    for i in range(cnt):
        e = PTABLE + 16 * (i + 1)
        if img[e:e + 4] == b"FIRM":
            off, ln = struct.unpack_from("<II", img, e + 4)
            new_ln = (GATE_FLASH + len(gate)) - off
            struct.pack_into("<I", img, e + 8, new_ln)
            new_crc = crc16(img[off:off + new_ln])
            struct.pack_into("<H", img, e + 12, new_crc)

    open(out_path, "wb").write(img)
    return {
        "nova_len": len(nova),
        "nova_crc": nova_crc,
        "gate_len": len(gate),
        "img_len": len(img),
        "img_sha256": hashlib.sha256(img).hexdigest()
    }

def main():
    if len(sys.argv) < 4:
        print("Usage: mkpatch_ag7.py <stock.bin> <nova.bin> <out.bin>")
        sys.exit(1)
    res = patch_image(sys.argv[1], sys.argv[2], sys.argv[3])
    print(f"Patched successfully: {res['img_len']} bytes, sha256={res['img_sha256']}")

if __name__ == "__main__":
    main()

"""Offline recovery PLANNER — produces the exact erase+write plan and a CRC
manifest to restore the stock image, WITHOUT touching the device.

It emits, for the region the SD/USB updater rewrites (0xD000..EOF, never the
bootloader 0..0xD000), the 4 KiB sector list and per-sector CRC16 so a write
can be verified by read-back. It sends nothing over USB; it is documentation,
not a writer. Writing must be done with a verified SmartLink tool (the ROM USB
updater via 'update from pc' mode) or an external SPI programmer, after the
diagnostic confirms the device is readable.

Usage: py -I sl_recovery_plan.py <stock.bin> [--cover <nova_candidate.bin>] [--out plan.txt]
(use --cover to also erase the NOVA region when reverting a flashed device)
"""
import struct
import sys

PART = 0xD000      # updater never rewrites 0..0xD000 (bootloader)
PSMP = 0x1FC000    # settings/NV; preserve


def crc16(data):
    c = 0xFFFF
    for b in data:
        t = (c >> 8) ^ b
        t ^= t >> 4
        c = ((c << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return c


def main():
    stock = open(sys.argv[1], "rb").read()
    out = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else None
    assert len(stock) == 2 * 1024 * 1024, "expected a 2 MiB image"
    end = PSMP
    while end > PART and stock[end - 1] == 0xFF:
        end -= 1
    end = (end + 0xFFF) & ~0xFFF
    # --cover <img>: extend the erase/write range to also cover where another image
    # (the NOVA candidate) differs, so reverting a NOVA-flashed device returns those
    # sectors to stock (0xFF) instead of leaving orphan NOVA bytes. Matches mkupdate --cover.
    if "--cover" in sys.argv:
        cov = open(sys.argv[sys.argv.index("--cover") + 1], "rb").read()
        ce = PSMP
        while ce > PART and cov[ce - 1] == stock[ce - 1]:
            ce -= 1
        ce = (ce + 0xFFF) & ~0xFFF
        if ce > end:
            end = ce
    lines = []
    lines.append("# SL6801 stock recovery plan (OFFLINE — nothing sent to the device)")
    lines.append(f"# image: {sys.argv[1]}  sha region 0xD000..0x{end:06X}")
    lines.append(f"# preserve untouched: bootloader 0x000000..0x00D000, PSMP 0x{PSMP:06X}..0x200000")
    lines.append(f"# erase 4 KiB sectors (opcode 0x03 ERASE4K per SmartLink vendor protocol):")
    for a in range(PART, end, 0x1000):
        lines.append(f"  erase4k 0x{a:06X}")
    lines.append(f"# write 0x100-byte pages then verify by CRC16 read-back (opcode 0x82):")
    sectors = []
    for a in range(PART, end, 0x1000):
        sectors.append((a, crc16(stock[a:a + 0x1000])))
    for a, c in sectors:
        lines.append(f"  write+verify 0x{a:06X}  crc16=0x{c:04X}")
    lines.append(f"# total sectors: {len(sectors)}  bytes: {end - PART}")
    lines.append("# post-write check: sl_recovery_diag.py --good <stock.bin> --full readback.bin must report FULL MATCH")
    text = "\n".join(lines)
    if out:
        open(out, "w").write(text)
        print(f"plan written: {out} ({len(sectors)} sectors, 0xD000..0x{end:06X})")
    else:
        print(text)


if __name__ == "__main__":
    main()

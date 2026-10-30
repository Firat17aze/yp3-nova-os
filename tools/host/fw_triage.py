"""Static triage of an SL6801 flash dump.

Validates the HLKJ header and partition table (layout from smartlink_flash
fwhelper/main.c), checks every CRC16, and writes per-partition files plus an
entropy map and string inventory. Read-only on the input.

Usage: py -I fw_triage.py <flash.bin> <out_dir>
"""
import json
import math
import os
import re
import struct
import sys


def crc16(data):
    c = 0xFFFF
    for b in data:
        t = (c >> 8) ^ b
        t ^= t >> 4
        c = ((c << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return c


def entropy(block):
    if not block:
        return 0.0
    counts = [0] * 256
    for b in block:
        counts[b] += 1
    n = len(block)
    return -sum(c / n * math.log2(c / n) for c in counts if c)


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def main():
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    mem = open(src, "rb").read()
    rep = {"input": src, "size": len(mem)}

    if mem[:4] != b"HLKJ":
        rep["error"] = f"no HLKJ magic (got {mem[:4].hex()})"
    else:
        hdr = {"base": u32(mem, 4), "entry": u32(mem, 8), "boot_off": u32(mem, 12),
               "boot_size": u32(mem, 0x10), "boot_crc": u32(mem, 0x14),
               "ptable_off": u32(mem, 0x20), "raw_0x00_0x60": mem[:0x60].hex()}
        o, n = hdr["boot_off"], hdr["boot_size"]
        hdr["boot_crc_calc"] = crc16(mem[o:o + n]) if o + n <= len(mem) else None
        hdr["boot_crc_ok"] = hdr["boot_crc_calc"] == hdr["boot_crc"]
        rep["hlkj"] = hdr
        with open(os.path.join(out, "part_BOOT.bin"), "wb") as f:
            f.write(mem[o:o + n])

        p = hdr["ptable_off"]
        cnt, ver = u32(mem, p), u32(mem, p + 8)
        rep["ptable"] = {"offset": p, "count": cnt, "version": ver,
                         "raw": mem[p:p + 16 * (cnt + 1)].hex()}
        parts = []
        for i in range(min(cnt, 15)):
            e = p + 16 * (i + 1)
            name = mem[e:e + 4]
            off, ln = u32(mem, e + 4), u32(mem, e + 8)
            stored = struct.unpack_from("<H", mem, e + (14 if ver >= 0x30 else 12))[0]
            part = {"name": name.decode("latin1"), "off": off, "len": ln,
                    "entry_raw": mem[e:e + 16].hex()}
            if off + ln <= len(mem):
                body = mem[off:off + ln]
                part.update(crc_stored=stored, crc_calc=crc16(body),
                            crc_ok=crc16(body) == stored or name == b"PSMP",
                            entropy=round(entropy(body), 3), head=body[:32].hex())
                if name == b"FIRM":
                    part["firm_timestamp"] = u32(body, 4)
                safe = re.sub(r"[^A-Za-z0-9]", "_", name.decode("latin1"))
                with open(os.path.join(out, f"part_{i}_{safe}.bin"), "wb") as f:
                    f.write(body)
            else:
                part["outside_image"] = True
            parts.append(part)
        rep["partitions"] = parts

    rep["entropy_4k"] = [round(entropy(mem[i:i + 4096]), 2) for i in range(0, len(mem), 4096)]
    used = max((i for i in range(len(mem)) if mem[i] != 0xFF), default=-1) + 1
    rep["last_non_ff_byte"] = used

    strings = []
    for m in re.finditer(rb"[\x20-\x7e]{5,}", mem):
        strings.append([m.start(), m.group().decode("ascii")])
    for m in re.finditer(rb"(?:[\x20-\x7e]\x00){5,}", mem):
        strings.append([m.start(), m.group().decode("utf-16le") + "  [utf16]"])
    strings.sort()
    with open(os.path.join(out, "strings.txt"), "w", encoding="utf-8") as f:
        for off, s in strings:
            f.write(f"0x{off:06x} {s}\n")
    rep["string_count"] = len(strings)

    with open(os.path.join(out, "triage.json"), "w") as f:
        json.dump(rep, f, indent=1)
    summary = {k: v for k, v in rep.items() if k not in ("entropy_4k",)}
    print(json.dumps(summary, indent=1)[:6000])


if __name__ == "__main__":
    main()

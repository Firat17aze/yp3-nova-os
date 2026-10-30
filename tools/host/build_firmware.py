#!/usr/bin/env python3
"""Build the NOVA payload for the Smartlink SL6801 and, optionally, a local
update candidate from a stock image that YOU dumped from YOUR own device.

Stage 1 (always, no proprietary input needed):
    build/fw/nova_fw.elf, nova_fw.map, nova_fw.bin, gate.bin

Stage 2 (only with --stock PATH; output stays local, never commit it):
    build/fw/flash_candidate.bin   stock image + gate + hook + NOVA payload
    build/fw/update.up             SD-update package (CONFIG/SL6801 header)

Nothing here talks to a device. Writing a candidate to hardware is a separate,
manual and risky step - read SECURITY.md and docs/recovery/RECOVERY.md first.

Usage:
    python tools/host/build_firmware.py [--stock path/to/your_dump.bin] [-j N]
Requires arm-none-eabi-gcc (tested with Arm GNU Toolchain 14.2.Rel1) on PATH
and the LVGL submodule (git submodule update --init).
"""
import argparse
import concurrent.futures
import hashlib
import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "src")
PLAT = os.path.join(SRC, "platform", "sl6801")
LVGL = os.path.join(ROOT, "third_party", "lvgl")
OUT = os.path.join(ROOT, "build", "fw")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkpatch_ag7 as mk  # noqa: E402

CC = "arm-none-eabi-gcc"
ARCH = ["-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=soft"]
CFLAGS = ARCH + [
    "-Os", "-g", "-std=gnu11", "-Wall", "-Wno-unused-parameter",
    "-ffunction-sections", "-fdata-sections", "-fno-common",
    "-DLV_CONF_INCLUDE_SIMPLE",
    # LVGL heap placed over the stock draw buffers (see docs/memory-map/MEMORY_MAP.md)
    "-DNOVA_LV_MEM_BYTES=20472", "-DNOVA_LV_MEM_ADR=0x0081E880",
    f"-I{SRC}", f"-I{LVGL}", f"-I{os.path.join(SRC, 'ui')}",
]
PSMP = 0x1FC000


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(f"FAILED: {' '.join(cmd)}\n{r.stdout}{r.stderr}")
        sys.exit(1)
    return r.stdout


def sources():
    out = []
    for sub in ("app", "core", "ui", os.path.join("ui", "fonts")):
        d = os.path.join(SRC, sub)
        out += sorted(os.path.join(d, f) for f in os.listdir(d) if f.endswith(".c"))
    out.append(os.path.join(PLAT, "port.c"))
    lv_src = os.path.join(LVGL, "src")
    if not os.path.isdir(lv_src):
        sys.exit("third_party/lvgl is empty: run `git submodule update --init`")
    # Link order changes the binary: walk directories in sorted order everywhere
    # (Windows already lists them that way, Linux does not).
    for dp, ds, fs in os.walk(lv_src):
        ds.sort()
        out += sorted(os.path.join(dp, f) for f in fs if f.endswith(".c"))
    return out


def compile_one(c):
    rel = os.path.splitext(os.path.relpath(c, ROOT))[0]
    o = os.path.join(OUT, "obj", rel + ".o")
    os.makedirs(os.path.dirname(o), exist_ok=True)
    run([CC] + CFLAGS + ["-c", c, "-o", o])
    return o


def crc16(data):
    return mk.crc16(data)


def make_update_up(flash):
    """Same packaging as the AG7 pipeline: header + image[0:end], end = last non-0xFF before PSMP."""
    end = PSMP
    while end > 0xD000 and flash[end - 1] == 0xFF:
        end -= 1
    end = (end + 0xFFF) & ~0xFFF
    payload = flash[:end]
    hdr = bytearray(256)
    hdr[0:6] = b"CONFIG"
    struct.pack_into("<I", hdr, 6, 256)
    struct.pack_into("<I", hdr, 16, len(payload))
    struct.pack_into("<H", hdr, 20, crc16(payload))
    hdr[22:28] = b"SL6801"
    hdr[254:256] = b"\x55\xaa"
    return bytes(hdr) + payload


def sha(b):
    return hashlib.sha256(b).hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--stock", help="2 MiB stock flash image dumped from your own device (stays local)")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)

    srcs = sources()
    print(f"[1/4] compiling {len(srcs)} units")
    with concurrent.futures.ThreadPoolExecutor(a.j) as ex:
        objs = list(ex.map(compile_one, srcs))

    elf, mapf, binf = (os.path.join(OUT, n) for n in ("nova_fw.elf", "nova_fw.map", "nova_fw.bin"))
    print("[2/4] linking nova_fw.elf")
    run([CC] + ARCH + ["-Os", "-nostartfiles", "--specs=nano.specs", "--specs=nosys.specs",
                       f"-T{os.path.join(PLAT, 'nova_fw.ld')}", "-Wl,--gc-sections",
                       f"-Wl,-Map={mapf}", "-o", elf] + objs)
    print("      " + run(["arm-none-eabi-size", elf]).strip().replace("\n", "\n      "))
    run(["arm-none-eabi-objcopy", "-O", "binary", elf, binf])
    nova = open(binf, "rb").read()
    syms = {ln.split()[-1]: int(ln.split()[0], 16) for ln in run(["arm-none-eabi-nm", elf]).splitlines()
            if len(ln.split()) == 3}
    entry = syms.get("nova_entry")
    if entry != 0x00DA4000:
        sys.exit(f"nova_entry must be linked at 0x00DA4000, got {entry and hex(entry)}")

    print("[3/4] assembling gate")
    gobj, gbin = os.path.join(OUT, "gate.o"), os.path.join(OUT, "gate.bin")
    run([CC] + ARCH + ["-c", os.path.join(PLAT, "gate.s"), "-o", gobj])
    run(["arm-none-eabi-objcopy", "-O", "binary", gobj, gbin])
    if open(gbin, "rb").read()[:112] != mk.GATE_CODE_PREFIX:
        sys.exit("gate.s no longer assembles to the gate code embedded in mkpatch_ag7.py")
    print(f"      nova_fw.bin {len(nova)} B  crc16=0x{crc16(nova):04X}  sha256={sha(nova)}")

    if not a.stock:
        print("[4/4] skipped: no --stock image given (payload-only build). Done.")
        return
    print("[4/4] patching your local stock image")
    img = os.path.join(OUT, "flash_candidate.bin")
    info = mk.patch_image(a.stock, binf, img)
    up = make_update_up(open(img, "rb").read())
    open(os.path.join(OUT, "update.up"), "wb").write(up)
    print(f"      flash_candidate.bin sha256={info['img_sha256']}")
    print(f"      update.up {len(up)} B sha256={sha(up)}")
    print("      These files contain proprietary stock firmware: keep them out of git.")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
# HISTORICAL EXPERIMENT - kept for the record, not maintained.
# Needs a private AG6-era workspace and a stock image you dumped yourself.
"""Build do probe D1: compila probe.c, posiciona em 0xDA4000, reusa mkpatch_ag6
(mesma imagem AG6, payload substituido pelo probe), empacota update.up.
NAO grava nada no aparelho."""
import os, sys, struct, hashlib, subprocess

WS   = os.environ.get("NOVA_AG6_WORKSPACE", "ag6-workspace")  # historical: <ws>/candidate/flash_stock_base.bin, <ws>/scripts/mkpatch_ag6.py
DIAG = os.path.join(WS, "diag_d1")
STOCK = os.path.join(WS, "candidate", "flash_stock_base.bin")
MKPATCH = os.path.join(WS, "scripts", "mkpatch_ag6.py")
PROBE_C  = os.path.join(DIAG, "probe.c")
PROBE_LD = os.path.join(DIAG, "probe.ld")
PROBE_ELF = os.path.join(DIAG, "probe.elf")
PROBE_BIN = os.path.join(DIAG, "probe.bin")
IMG = os.path.join(DIAG, "flash_d1_candidate.bin")
UP  = os.path.join(DIAG, "update.up")

def crc16_ccitt(data, init=0xFFFF):
    crc = init
    for b in data:
        for i in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if (((b << i) ^ (crc >> 8)) & 0x80) else (crc << 1) & 0xFFFF
    return crc

def sh(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print("FALHOU:", " ".join(cmd)); print(r.stdout); print(r.stderr); sys.exit(1)
    return r

def main():
    print("[1] Compilando probe.c (arm-none-eabi-gcc) ...")
    sh(["arm-none-eabi-gcc", "-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=soft", "-Os",
        "-ffunction-sections", "-fdata-sections", "-fno-common", "-fno-builtin",
        "-nostartfiles", "-Wl,--gc-sections", "-T", PROBE_LD,
        "-o", PROBE_ELF, PROBE_C])
    sh(["arm-none-eabi-objcopy", "-O", "binary", PROBE_ELF, PROBE_BIN])
    size = os.path.getsize(PROBE_BIN)
    # confirma que probe_entry esta em 0xDA4000
    nm = subprocess.run(["arm-none-eabi-nm", PROBE_ELF], capture_output=True, text=True).stdout
    entry_line = [l for l in nm.splitlines() if l.endswith(" T probe_entry")]
    print("    probe.bin: %d bytes ; %s" % (size, entry_line[0] if entry_line else "probe_entry?"))
    if not entry_line or not entry_line[0].lower().startswith("00da4000"):
        print("ERRO: probe_entry nao esta em 0x00DA4000"); sys.exit(1)

    print("[2] Gerando imagem D1 (reusa mkpatch_ag6 com o probe como payload) ...")
    sh([sys.executable, MKPATCH, STOCK, PROBE_BIN, IMG])

    print("[3] Empacotando update.up ...")
    flash = open(IMG, "rb").read()
    end = 0x1FC000
    while end > 0xD000 and flash[end - 1] == 0xFF:
        end -= 1
    end = (end + 0xFFF) & ~0xFFF
    payload = flash[:end]
    hdr = bytearray(256)
    hdr[0:6] = b"CONFIG"; struct.pack_into("<I", hdr, 6, 256)
    struct.pack_into("<I", hdr, 16, len(payload)); struct.pack_into("<H", hdr, 20, crc16_ccitt(payload))
    hdr[22:28] = b"SL6801"; hdr[254:256] = b"\x55\xaa"
    up = bytes(hdr) + payload
    open(UP, "wb").write(up)

    print("=" * 60)
    print("IMAGEM D1 : %s" % IMG)
    print("  sha256  : %s" % hashlib.sha256(flash).hexdigest())
    print("UPDATE.UP : %s (%d bytes)" % (UP, len(up)))
    print("  sha256  : %s" % hashlib.sha256(up).hexdigest())
    print("=" * 60)

if __name__ == "__main__":
    main()

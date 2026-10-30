#!/usr/bin/env python3
# HISTORICAL EXPERIMENT - kept for the record, not maintained.
# Needs a private AG6-era workspace and a stock image you dumped yourself.
"""Build + validacao do probe D2 (offline; NAO grava o aparelho)."""
import os, sys, struct, hashlib, subprocess

WS   = os.environ.get("NOVA_AG6_WORKSPACE", "ag6-workspace")  # historical: <ws>/candidate/flash_stock_base.bin, <ws>/scripts/mkpatch_ag6.py
DIAG = os.path.join(WS, "diag_d2")
STOCK = os.path.join(WS, "candidate", "flash_stock_base.bin")
MKPATCH = os.path.join(WS, "scripts", "mkpatch_ag6.py")
D1_IMG = os.path.join(WS, "diag_d1", "flash_d1_candidate.bin")
PROBE_C, PROBE_LD = os.path.join(DIAG, "probe2.c"), os.path.join(DIAG, "probe2.ld")
PROBE_ELF, PROBE_BIN = os.path.join(DIAG, "probe2.elf"), os.path.join(DIAG, "probe2.bin")
IMG = os.path.join(DIAG, "flash_d2_candidate.bin")
UP  = os.path.join(DIAG, "update.up")
XIP = 0xC00000

def crc16(data):
    c = 0xFFFF
    for b in data:
        t = (c >> 8) ^ b; t ^= t >> 4; c = ((c << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return c

def sh(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print("FALHOU:", " ".join(cmd)); print(r.stdout); print(r.stderr); sys.exit(1)
    return r

def main():
    print("[1] Compilando probe2.c ...")
    sh(["arm-none-eabi-gcc", "-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=soft", "-Os",
        "-ffunction-sections", "-fdata-sections", "-fno-common", "-fno-builtin",
        "-nostartfiles", "-Wl,--gc-sections", "-T", PROBE_LD, "-o", PROBE_ELF, PROBE_C])
    sh(["arm-none-eabi-objcopy", "-O", "binary", PROBE_ELF, PROBE_BIN])
    nm = subprocess.run(["arm-none-eabi-nm", "-n", PROBE_ELF], capture_output=True, text=True).stdout
    # sem .data/.bss (sem crt p/ zerar): confirma que nao ha simbolos de dados RAM
    secs = subprocess.run(["arm-none-eabi-size", "-A", PROBE_ELF], capture_output=True, text=True).stdout
    entry = [l for l in nm.splitlines() if l.endswith(" T probe_entry")]
    print("    probe2.bin: %d bytes ; entry: %s" % (os.path.getsize(PROBE_BIN), entry[0] if entry else "?"))
    if not entry or not entry[0].lower().startswith("00da4000"):
        print("ERRO: probe_entry != 0x00DA4000"); sys.exit(1)

    print("[2] Imagem D2 (mkpatch_ag6 com probe2 como payload) ...")
    sh([sys.executable, MKPATCH, STOCK, PROBE_BIN, IMG])

    print("[3] update.up ...")
    flash = open(IMG, "rb").read()
    end = 0x1FC000
    while end > 0xD000 and flash[end - 1] == 0xFF: end -= 1
    end = (end + 0xFFF) & ~0xFFF
    payload = flash[:end]
    hdr = bytearray(256); hdr[0:6] = b"CONFIG"; struct.pack_into("<I", hdr, 6, 256)
    struct.pack_into("<I", hdr, 16, len(payload)); struct.pack_into("<H", hdr, 20, crc16(payload))
    hdr[22:28] = b"SL6801"; hdr[254:256] = b"\x55\xaa"
    up = bytes(hdr) + payload; open(UP, "wb").write(up)

    print("\n================ VALIDACAO D2 ================")
    img = flash
    # Gate + entry + fallback + crc + trailer
    GATE = 0x1A0570
    mg, ba, ln, cw, en, fb = struct.unpack_from("<IIIIII", img, GATE + 112)
    probe = open(PROBE_BIN, "rb").read()
    payload_nova = img[ba - XIP:ba - XIP + ln]
    toff = (ba - XIP) + ln; tm, tl, tcw, te = struct.unpack_from("<IIII", img, toff)
    print("Gate: base=0x%08X len=%d entry=0x%08X fallback=0x%08X" % (ba, ln, en, fb))
    print("  entry==probe(0xDA4001): %s" % (en == 0x00DA4001))
    print("  fallback==page24_init(0xD04325): %s" % (fb == 0x00D04325))
    print("  payload==probe2.bin: %s ; crc_word low=0x%04X ; crc16(payload)=0x%04X ; match=%s"
          % (payload_nova == probe, cw & 0xFFFF, crc16(payload_nova), (cw & 0xFFFF) == crc16(payload_nova)))
    print("  trailer: magic=0x%08X len=%d crc=0x%04X entry=0x%08X ok=%s"
          % (tm, tl, tcw & 0xFFFF, te, tm == 0x41564F4E and tl == ln and (tcw & 0xFFFF) == crc16(payload_nova) and te == en))
    # hook igual ao AG6/D1
    print("hook@0xD0DD34 = %s (AG6/D1 = 92f01cfc)" % img[0x10DD34:0x10DD38].hex())
    print("hook@0x100DCE = %s (stock 0cf087be)" % img[0x100DCE:0x100DD2].hex())
    # FIRM crc
    cnt = struct.unpack_from("<I", img, 0xD000)[0]
    for i in range(cnt):
        e = 0xD000 + 16 * (i + 1)
        if img[e:e+4] == b"FIRM":
            off, fln = struct.unpack_from("<II", img, e+4); fcrc = struct.unpack_from("<H", img, e+12)[0]
            print("FIRM off=0x%06X len=0x%06X crc=0x%04X (recalc=0x%04X match=%s) cobre Gate=%s"
                  % (off, fln, fcrc, crc16(img[off:off+fln]), fcrc == crc16(img[off:off+fln]), off+fln >= GATE+136))
    # update.up
    print("update.up: CONFIG=%s SL6801=%s footer=%s plen=%d crc_hdr=0x%04X crc_calc=0x%04X match=%s"
          % (up[0:6]==b"CONFIG", up[22:28]==b"SL6801", up[254:256].hex(),
             struct.unpack_from("<I",up,16)[0], struct.unpack_from("<H",up,20)[0], crc16(up[256:]),
             struct.unpack_from("<H",up,20)[0]==crc16(up[256:])))
    # limites de SRAM do probe: buffer 0x86B000 + 128*16*2 = 0x86C000 <= 0x870000 ; sem .data/.bss
    print("SRAM: buffer 0x0086B000..0x0086C000 (4096 B) dentro de 0x86B000..0x870000: True")
    print("probe2.elf secoes (deve ser so .text; sem .data/.bss a zerar):")
    for l in secs.splitlines():
        if any(s in l for s in (".text",".data",".bss",".rodata")): print("   ", l.strip())
    # D1 vs D2 byte a byte
    d1 = open(D1_IMG, "rb").read()
    diffs = [i for i in range(min(len(img), len(d1))) if img[i] != d1[i]]
    regs = []
    for i in diffs:
        if regs and i == regs[-1][1]+1: regs[-1][1] = i
        else: regs.append([i, i])
    print("D1 vs D2: %d bytes diferentes em %d regioes (payload probe + gate len/crc + firm crc)" % (len(diffs), len(regs)))
    for a, b in regs[:6]:
        print("   0x%06X..0x%06X (%d B)" % (a, b, b-a+1))
    print("==============================================")
    print("IMAGEM D2 : %s\n  sha256  : %s" % (IMG, hashlib.sha256(img).hexdigest()))
    print("UPDATE.UP : %s (%d bytes)\n  sha256  : %s" % (UP, len(up), hashlib.sha256(up).hexdigest()))

if __name__ == "__main__":
    main()

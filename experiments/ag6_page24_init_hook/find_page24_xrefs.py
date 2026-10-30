#!/usr/bin/env python3
"""Varredura exaustiva de referencias a page24_init (0x00D04324).
 - branches diretos: toda instrucao Thumb-2 de 32 bits BL/B.W/BLX cujo alvo == 0xD04324
 - referencias por ponteiro: palavras 0x00D04324 / 0x00D04325 (thumb) em qualquer lugar
Imagem: stock (= chip no trecho de codigo). VA = offset + 0xC00000.
"""
import struct, sys

XIP = 0xC00000
TARGET = 0x00D04324
IMG = sys.argv[1]  # stock image you dumped yourself
img = open(IMG, "rb").read()

def u16(o): return img[o] | (img[o+1] << 8)

def decode(hw1, hw2, pc):
    s = (hw1 >> 10) & 1; imm10 = hw1 & 0x3FF
    j1, j2, imm11 = (hw2 >> 13) & 1, (hw2 >> 11) & 1, hw2 & 0x7FF
    i1, i2 = (1 - (j1 ^ s)) & 1, (1 - (j2 ^ s)) & 1
    imm = (s << 24) | (i1 << 23) | (i2 << 22) | (imm10 << 12) | (imm11 << 1)
    if imm & (1 << 24): imm -= (1 << 25)
    return (pc + 4 + imm) & 0xFFFFFFFF

print("=== branches diretos cujo alvo == 0x%08X ===" % TARGET)
hits = []
for off in range(0, len(img) - 3, 2):
    hw1 = u16(off)
    if (hw1 & 0xF800) != 0xF000:   # prefixo 11110 dos branches T2
        continue
    hw2 = u16(off + 2)
    if (hw2 & 0x8000) != 0x8000:   # segundo halfword de BL/B/BLX
        continue
    va = off + XIP
    tgt = decode(hw1, hw2, va)
    if tgt == TARGET:
        bit14 = (hw2 >> 14) & 1
        bit12 = (hw2 >> 12) & 1
        kind = "BL" if (bit14 and bit12) else ("B.W" if (not bit14 and bit12) else "BLX/other")
        hits.append((va, hw1, hw2, kind))
        print("  VA 0x%08X (off 0x%06X): %04x %04x  %s -> 0x%08X" % (va, off, hw1, hw2, kind, tgt))
if not hits:
    print("  (nenhum)")

print("\n=== referencias por ponteiro (palavra LE) ===")
for val, lbl in ((0x00D04324, "0x00D04324 (par)"), (0x00D04325, "0x00D04325 (thumb)")):
    needle = struct.pack("<I", val)
    start = 0
    found = []
    while True:
        k = img.find(needle, start)
        if k < 0: break
        found.append(k); start = k + 1
    if found:
        for k in found:
            print("  %s em offset 0x%06X (VA do campo 0x%08X)" % (lbl, k, k + XIP))
    else:
        print("  %s: nenhuma ocorrencia" % lbl)

print("\nTOTAL de branches diretos para page24_init: %d" % len(hits))

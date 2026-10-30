#!/usr/bin/env python3
"""
scripts/mkpatch_ag6.py  --  imagem SPI corrigida AG6.

Diferença essencial vs AG5:
  * AG5 fazia hook em 0x00D00DCE (callback do popup de "banco sujo") -> FORA do
    caminho normal do Gravador -> NOVA nunca era chamada.
  * AG6 faz hook no DESPACHO REAL da página 24 dentro de switch_page:
        0x00D0DD34:  bl 0x00D04324  (page24_init)   ->   bl <Gate>
    Alcançado por TODA rota que abre a página 24 (clique normal e confirmação
    do popup), com ABI LIMPA (frame do switch_page; r0=from_page, r2=ctrl_id,
    lr=0x00D0DD38). O Gate preserva r0-r3 e lr (só push/pop {r0-r3}; bx ip):
        sucesso  -> bx nova_page_process (0x00DA4001), retorna a 0x00D0DD38
        fallback -> bx page24_init       (0x00D04325), retorna a 0x00D0DD38
    Nenhum frame vaza; o fluxo stock continua idêntico em caso de falha do Gate.
  * 0x00D00DCE permanece STOCK na AG6.

NÃO grava nada no aparelho. Apenas gera o arquivo de imagem.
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
NOVA_MAGIC   = 0x41564F4E
HOOK_VA      = 0x00D0DD34                # bl page24_init dentro de switch_page
PAGE24_INIT  = 0x00D04324                # alvo original do bl (fallback do Gate)
OLD_HOOK_VA  = 0x00D00DCE                # hook da AG5; deve ficar STOCK na AG6
STUB10_OFF   = 0x00D0F0E6 - XIP          # 0x10F0E6
STUB24_OFF   = 0x00D0F134 - XIP          # 0x10F134

# 112 bytes de código do Gate (salva r0-r3; restaura e bx ip nos 2 caminhos).
# Reaproveitado da AG5; validado contra os bytes físicos do chip.
GATE_CODE_PREFIX = bytes.fromhex(
    "0fb41c481c491d4a4318d3f800c0184b9c4528d14318d3f804c08c4523d1d3f8"
    "08c094451fd1d3f80cc0154b9c451ad14ff6ff73411888420ed210f801cb8cea"
    "132c8cea1c1c1b0283ea0c0383ea4c1383ea0c339bb2eee792b2934203d1dff8"
    "20c00fbc6047dff81cc00fbc604700bf"
)

def crc16(data):   # CRC-16/CCITT-FALSE (forma otimizada; == CRC16-CCITT init 0xFFFF)
    c = 0xFFFF
    for b in data:
        t = (c >> 8) ^ b
        t ^= t >> 4
        c = ((c << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return c

def _fields(src, dst):
    off = dst - (src + 4)
    if not (-(1 << 24) <= off < (1 << 24) and off % 2 == 0):
        raise ValueError("branch offset fora de alcance: %d" % off)
    s = (off >> 24) & 1
    i1, i2 = (off >> 23) & 1, (off >> 22) & 1
    j1, j2 = (1 - i1) ^ s, (1 - i2) ^ s
    return s, j1, j2, (off >> 12) & 0x3FF, (off >> 1) & 0x7FF

def thumb_bl(src, dst):
    s, j1, j2, imm10, imm11 = _fields(src, dst)
    hw1 = 0xF000 | (s << 10) | imm10
    hw2 = 0xD000 | (j1 << 13) | (j2 << 11) | imm11   # bit12=1 => BL (preserva lr)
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

def main():
    if len(sys.argv) < 4:
        print("uso: mkpatch_ag6.py <stock.bin> <nova.bin> <out.bin>")
        sys.exit(1)
    stock_path, nova_path, out_path = sys.argv[1:4]
    img = bytearray(open(stock_path, "rb").read())
    nova = open(nova_path, "rb").read()
    entry = 0x00DA4001 & ~1

    nova_crc = crc16(nova)
    trailer = build_trailer(len(nova), nova_crc, entry)
    nend = NOVA_FLASH + len(nova) + len(trailer)
    if nend > NOVA_MAX_END:
        raise ValueError("NOVA excede o limite 0x%X" % NOVA_MAX_END)
    if img[NOVA_FLASH:nend] != b"\xff" * (len(nova) + len(trailer)):
        raise ValueError("area NOVA (0x1A4000) nao esta apagada (0xFF) no stock")
    img[NOVA_FLASH:NOVA_FLASH + len(nova)] = nova
    img[NOVA_FLASH + len(nova):nend] = trailer

    gate = build_gate(len(nova), nova_crc, entry, PAGE24_INIT)
    if GATE_FLASH + len(gate) > 0x1A1000:
        raise ValueError("Gate invade a particao TONE")
    if img[GATE_FLASH:GATE_FLASH + len(gate)] != b"\x00" * len(gate):
        raise ValueError("area do Gate (0x1A0570) nao esta zerada no stock")
    img[GATE_FLASH:GATE_FLASH + len(gate)] = gate

    # HOOK AG6: bl page24_init @0x00D0DD34  ->  bl Gate
    hoff = HOOK_VA - XIP
    orig = bytes(img[hoff:hoff + 4])
    if orig != bytes.fromhex("f6f7f6fa"):
        raise ValueError("bytes inesperados no hook 0x%08X: %s (esperado f6f7f6fa)"
                         % (HOOK_VA, orig.hex()))
    hw1, hw2 = struct.unpack("<HH", orig)
    tgt = decode_bw(hw1, hw2, HOOK_VA)
    if tgt != PAGE24_INIT:
        raise ValueError("hook original aponta p/ 0x%08X, esperado page24_init 0x%08X"
                         % (tgt, PAGE24_INIT))
    newb = thumb_bl(HOOK_VA, GATE_VA)
    # confirma que o novo bl decodifica para o Gate
    nhw1, nhw2 = struct.unpack("<HH", newb)
    assert decode_bw(nhw1, nhw2, HOOK_VA) == GATE_VA, "bl novo nao aponta p/ o Gate"
    img[hoff:hoff + 4] = newb
    print("Hook @0x%08X: %s (bl page24_init 0x%X) -> %s (bl Gate 0x%X)"
          % (HOOK_VA, orig.hex(), PAGE24_INIT, newb.hex(), GATE_VA))

    # 0x00D00DCE deve permanecer STOCK na AG6
    oh = OLD_HOOK_VA - XIP
    if bytes(img[oh:oh + 4]) != bytes.fromhex("0cf087be"):
        raise ValueError("0x00D00DCE nao esta stock! AG6 nao pode usar o hook da AG5")
    print("0x00D00DCE confirmado STOCK (0cf087be) — AG6 nao usa o hook da AG5")

    # stubs das paginas 10 e 24 devem ser stock
    if bytes(img[STUB10_OFF:STUB10_OFF + 4]) != bytes.fromhex("f2f71ffb"):
        raise ValueError("stub pagina 10 nao stock")
    if bytes(img[STUB24_OFF:STUB24_OFF + 4]) != bytes.fromhex("f4f7ecff"):
        raise ValueError("stub pagina 24 nao stock")
    print("Stubs pagina 10/24 confirmados stock")

    # FIRM timestamp + CRC16 da particao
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
            print("FIRM len 0x%X -> 0x%X  crc16 -> 0x%04X" % (ln, new_ln, new_crc))

    open(out_path, "wb").write(img)
    print("AG6 image: %s (%d bytes) sha256=%s"
          % (out_path, len(img), hashlib.sha256(img).hexdigest()))

if __name__ == "__main__":
    main()

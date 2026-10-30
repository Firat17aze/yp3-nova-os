"""Find instructions that load a given literal-pool address (ldr rX,[pc,#imm]) in a VA range.
Linear-sweeps Thumb code from `lo` to `hi`, resyncing on decode errors.
Usage: py -P find_lit_users.py <flash.bin> <lo_hex> <hi_hex> <literal_va_hex> [context]
"""
import sys

from capstone import CS_ARCH_ARM, CS_MODE_MCLASS, CS_MODE_THUMB, Cs

from disasm_lit import describe, lit_of
from slmap import off

flash = open(sys.argv[1], "rb").read()
lo, hi, lit = int(sys.argv[2], 16), int(sys.argv[3], 16), int(sys.argv[4], 16)
ctx = int(sys.argv[5]) if len(sys.argv) > 5 else 0
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
md.detail = True

insns, va = [], lo
while va < hi:
    o = off(va)
    got = list(md.disasm(flash[o:o + (hi - va)], va))
    if not got:
        va += 2
        continue
    insns += got
    va = got[-1].address + got[-1].size
for i, ins in enumerate(insns):
    if lit_of(ins) == lit:
        print(f"-- user at 0x{ins.address:08x}")
        for j in range(max(0, i - ctx), min(len(insns), i + ctx + 1)):
            print(f"   0x{insns[j].address:08x}  {insns[j].mnemonic:<8} {insns[j].op_str}{describe(flash, insns[j])}")

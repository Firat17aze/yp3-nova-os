"""Disassemble Thumb code from a flash file offset, labelled with a runtime address.
Usage: py -P disasm_at.py <flash.bin> <file_off_hex> <vaddr_hex> [count]
"""
import sys

from capstone import CS_ARCH_ARM, CS_MODE_MCLASS, CS_MODE_THUMB, Cs

flash = open(sys.argv[1], "rb").read()
off, va = int(sys.argv[2], 16), int(sys.argv[3], 16)
n = int(sys.argv[4]) if len(sys.argv) > 4 else 24
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
for i, ins in enumerate(md.disasm(flash[off:off + 4 * n], va)):
    if i >= n:
        break
    print(f"0x{ins.address:08x}  {ins.bytes.hex():<10} {ins.mnemonic:<8} {ins.op_str}")

"""List direct BL/B.W callers of a target VA in a VA range (linear Thumb sweep), and print strings at VAs.
Usage: py -P callers.py <flash.bin> <lo_hex> <hi_hex> <target_hex>
       py -P callers.py <flash.bin> --str <va_hex> [va_hex...]
"""
import sys

from capstone import CS_ARCH_ARM, CS_MODE_MCLASS, CS_MODE_THUMB, Cs

from slmap import cstr, off

flash = open(sys.argv[1], "rb").read()
if sys.argv[2] == "--str":
    for v in sys.argv[3:]:
        print(f"0x{int(v, 16):08x}: {cstr(flash, int(v, 16))!r}")
    sys.exit()

lo, hi, target = (int(x, 16) for x in sys.argv[2:5])
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
va = lo
while va < hi:
    o = off(va)
    progressed = False
    for ins in md.disasm(flash[o:o + (hi - va)], va):
        progressed = True
        va = ins.address + ins.size
        if ins.mnemonic in ("bl", "b.w", "blx", "b") and ins.op_str == f"#0x{target:x}":
            print(f"0x{ins.address:08x}  {ins.mnemonic} {ins.op_str}")
    if not progressed:
        va += 2

"""Thumb disassembly with PC-relative literal resolution (and string preview) over the SL6801 map.
Usage: py -P disasm_lit.py <flash.bin> <va_hex> [count]
"""
import sys

from capstone import CS_ARCH_ARM, CS_MODE_MCLASS, CS_MODE_THUMB, Cs
from capstone.arm import ARM_OP_MEM, ARM_REG_PC

from slmap import cstr, off, word


def lit_of(ins):
    if ins.mnemonic.startswith("ldr") and len(ins.operands) > 1:
        m = ins.operands[1]
        if m.type == ARM_OP_MEM and m.mem.base == ARM_REG_PC:
            return ((ins.address + 4) & ~3) + m.mem.disp
    return None


def disasm(flash, va, n):
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
    md.detail = True
    o = off(va)
    out = []
    for ins in md.disasm(flash[o:o + 4 * n], va):
        if len(out) >= n:
            break
        out.append(ins)
    return out


def describe(flash, ins):
    lit = lit_of(ins)
    if lit is None:
        return ""
    v = word(flash, lit)
    if v is None:
        return ""
    s = cstr(flash, v)
    preview = f' "{s[:50]}"' if s and len(s) >= 3 and s.isprintable() else ""
    return f"   ; [0x{lit:x}] = 0x{v:08x}{preview}"


if __name__ == "__main__":
    flash = open(sys.argv[1], "rb").read()
    for ins in disasm(flash, int(sys.argv[2], 16) & ~1, int(sys.argv[3]) if len(sys.argv) > 3 else 40):
        print(f"0x{ins.address:08x}  {ins.mnemonic:<8} {ins.op_str}{describe(flash, ins)}")

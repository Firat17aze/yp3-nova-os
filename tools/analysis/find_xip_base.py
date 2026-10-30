"""Find the flash XIP base address by scoring candidate bases.

For each 4 KiB-aligned base B, every Thumb code pointer P in [B, B+size) found in
the FIRM vector table and in literal words across the image should land on a
plausible instruction start in flash at P-B. Score = decoded valid function
starts (Capstone) among those targets.
Usage: py -I find_xip_base.py <flash.bin>
"""
import collections
import struct
import sys

from capstone import CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_MCLASS, Cs

flash = open(sys.argv[1], "rb").read()
size = len(flash)
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)

# All odd 32-bit words in 0x00C00000..0x00FFFFFF look like Thumb pointers into a high window.
words = [struct.unpack_from("<I", flash, o)[0] for o in range(0, size - 3, 4)]
ptrs = [w for w in words if w & 1 and 0x00C00000 <= w < 0x01000000]
print("odd words in 0xC00000..0xFFFFFF:", len(ptrs))
hist = collections.Counter((w & 0xFFF00000) for w in ptrs)
print("by 1MiB window:", {hex(k): v for k, v in hist.most_common(5)})

PROLOGUE = (0xB5, 0xE9, 0xB4)  # push {..,lr} | push.w/stmdb | push w/o lr


def score(base):
    good = total = 0
    for w in ptrs[:4000]:
        off = (w & ~1) - base
        if not 0 <= off < size - 4:
            continue
        total += 1
        b = flash[off:off + 4]
        insns = list(md.disasm(b, w & ~1, 1))
        if insns and (b[1] in PROLOGUE or insns[0].mnemonic.startswith(("push", "stmdb", "mov", "ldr", "b"))):
            good += 1
    return good, total


best = []
for base in range(0x00C00000 - 0x200000, 0x00D00000, 0x1000):
    g, t = score(base)
    if t:
        best.append((g / t, g, t, base))
best.sort(reverse=True)
for r, g, t, base in best[:8]:
    print(f"base 0x{base:08x}: {g}/{t} = {r:.3f}")

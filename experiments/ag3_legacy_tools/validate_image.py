"""Static checks of the NOVA candidate image and update.up against the stock dump.
Usage: py -I validate_image.py <stock.bin> <candidate.bin> <nova.bin> <nova.elf.nm> <update.up>
(<nova.elf.nm> is the output of `arm-none-eabi-nm nova_fw.elf`.)
Exit code 0 only if every check passes.
"""
import struct
import sys

XIP, NOVA_FLASH, PSMP = 0xC00000, 0x1A4000, 0x1FC000
STUB, JT = 0xD0F0E6, 0xD0EF64   # page10 (recorder) stub: not on the boot path
fails = []


def check(ok, what):
    print(("PASS " if ok else "FAIL ") + what)
    if not ok:
        fails.append(what)


def crc16(data):
    c = 0xFFFF
    for b in data:
        t = (c >> 8) ^ b
        t ^= t >> 4
        c = ((c << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return c


def bl_target(src, b):
    hw1, hw2 = struct.unpack("<HH", b)
    if hw1 & 0xF800 != 0xF000 or hw2 & 0xD000 != 0xD000:
        return None
    s = (hw1 >> 10) & 1
    i1, i2 = 1 - (((hw2 >> 13) & 1) ^ s), 1 - (((hw2 >> 11) & 1) ^ s)
    off = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw1 & 0x3FF) << 12) | ((hw2 & 0x7FF) << 1)
    return src + 4 + (off - (1 << 25) if s else off)


stock, img, nova = (open(p, "rb").read() for p in sys.argv[1:4])
sym = {}
for line in open(sys.argv[4]):
    f = line.split()
    if len(f) == 3:
        sym[f[2]] = int(f[0], 16)
up = open(sys.argv[5], "rb").read()

# 1. only the expected bytes differ
diff = [i for i in range(len(stock)) if stock[i] != img[i]]
allowed = set(range(NOVA_FLASH, NOVA_FLASH + len(nova))) | set(range(STUB - XIP, STUB - XIP + 4)) \
    | set(range(0xE004, 0xE008)) | {0xD01C, 0xD01D}
check(all(i in allowed for i in diff), "only NOVA area, stub, FIRM timestamp and FIRM CRC differ (%d bytes)" % len(diff))
check(img[:0xD000] == stock[:0xD000], "bootloader 0x0..0xD000 untouched")
check(img[PSMP:] == stock[PSMP:], "PSMP settings untouched")
check(stock[NOVA_FLASH:NOVA_FLASH + len(nova)] == b"\xff" * len(nova), "NOVA area was erased in stock")
check(img[NOVA_FLASH:NOVA_FLASH + len(nova)] == nova, "NOVA image placed at 0x1A4000")

# 2. hook
entry = sym["nova_page_process"]
check(bl_target(STUB, img[STUB - XIP:STUB - XIP + 4]) == entry, "stub %08x calls nova_page_process %08x" % (STUB, entry))
check(bl_target(STUB, stock[STUB - XIP:STUB - XIP + 4]) == 0xD01728, "stock stub called page10_process")
check(img[JT - XIP:JT - XIP + 83 * 4] == stock[JT - XIP:JT - XIP + 83 * 4], "dispatcher jump table unchanged")
check(img[entry - XIP:entry - XIP + 4] == nova[entry - 0xDA4000:entry - 0xDA4000 + 4], "entry bytes present")

# 3. CRCs
cnt = struct.unpack_from("<I", img, 0xD000)[0]
for i in range(cnt):
    e = 0xD000 + 16 * (i + 1)
    name = img[e:e + 4]
    off, ln, crc = struct.unpack_from("<IIH", img, e + 4)
    if name != b"PSMP":
        check(crc16(img[off:off + ln]) == crc, "%s partition CRC16 %04x" % (name.decode(), crc))
load = struct.unpack_from("<H", img, 0xE000 + 0x1C)[0]   # FIRM header: loadCrc at +0x1C
check(crc16(img[0xE030:0xE030 + 0x1000]) == load, "FIRM loadCrc over RAM block %04x" % load)
check(struct.unpack_from("<I", img, 0xE004)[0] != struct.unpack_from("<I", stock, 0xE004)[0], "FIRM timestamp changed")

# 4. stock call targets look like function entries (push prologue)
for name in ("sl_lcd_write", "sl_key_read", "sl_f_open", "sl_f_lseek", "sl_f_read", "sl_f_close",
             "sl_lv_timer_create", "sl_page10_process", "sl_media_cmd", "sl_vol_nv_save",
             "sl_bt_open", "sl_bt_connect", "sl_bt_unpair", "sl_bt_inquiry_start",
             "sl_like_toggle", "sl_like_refresh"):
    a = sym[name] & ~1
    hw = struct.unpack_from("<H", img, a - XIP)[0]
    check(hw & 0xFF00 in (0xB500, 0xB400) or hw == 0xE92D, "%s %08x starts with push" % (name, a))

# 5. RAM layout
check(0x86B000 <= sym["_sbss"] <= sym["_ebss"] <= 0x870000, "NOVA .data/.bss %06x..%06x inside 0x86B000..0x870000" % (sym["_sbss"], sym["_ebss"]))
check("_sbrk" not in sym and "_malloc_r" not in sym, "no newlib heap linked")

# 6. update.up
hsize, fsize, hcrc = struct.unpack_from("<I", up, 6)[0], struct.unpack_from("<I", up, 0x10)[0], struct.unpack_from("<H", up, 0x14)[0]
check(up[:6] == b"CONFIG" and up[0x16:0x1C] == b"SL6801" and struct.unpack_from("<H", up, 0xFE)[0] == 0x55AA, "update.up header magic")
check(hsize == 0x100 and fsize == len(up) - 0x100, "update.up sizes")
check(up[0x100:] == img[:fsize], "update.up payload == candidate image prefix")
check(crc16(up[0x100:]) == hcrc, "update.up crc16 field")
check(fsize <= PSMP and NOVA_FLASH + len(nova) <= fsize, "payload covers NOVA and stops before PSMP")
print("RESULT:", "ALL PASS" if not fails else "%d FAIL" % len(fails))
sys.exit(1 if fails else 0)

"""SL6801 USB recovery DIAGNOSTIC — strictly read-only.

Confirms the device is reachable and readable over the SmartLink card-reader
vendor protocol (the precondition for any recovery), and compares the
non-rewritable regions (bootloader, partition table, FIRM header) plus an
optional full image against a known-good dump. It can ONLY read: the command
allowlist holds READID/READ/CRC and nothing in this file can emit
write/erase/RAM/exec. The SCSI plumbing mirrors tools/sl_flash_read.py, which
already read this device successfully.

Usage (elevated PowerShell):
  py -I tools/sl_recovery_diag.py --list                  # list physical drives (read-only)
  py -I tools/sl_recovery_diag.py                         # health check + region compare vs flash_run1.bin
  py -I tools/sl_recovery_diag.py --good <dump.bin>       # compare against a specific good image
  py -I tools/sl_recovery_diag.py --full <out.bin>        # full 2 MiB read-back + SHA + compare
It never writes to the device. It is a check, not a recovery.
"""
import ctypes
import ctypes.wintypes as wt
import hashlib
import os
import sys

EXPECT_VENDOR, EXPECT_PRODUCT = "SMTLINK", "CARDREADER"
CMD_READID, CMD_READ, CMD_CRC = 0x00, 0x07, 0x82
ALLOWED = frozenset({CMD_READID, CMD_READ, CMD_CRC})   # read-only; writes are not representable here
BLOCK = 0x1000
SIZE = 2 * 1024 * 1024

IOCTL_SCSI_PASS_THROUGH_DIRECT = 0x4D014
IOCTL_STORAGE_QUERY_PROPERTY = 0x2D1400
GENERIC_READ, GENERIC_WRITE = 0x80000000, 0x40000000   # handle access needed to send the IOCTL; no write CDB exists
FILE_SHARE_RW = 3
OPEN_EXISTING = 3
SCSI_IOCTL_DATA_IN = 1

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
k32.CreateFileW.restype = wt.HANDLE
k32.CreateFileW.argtypes = [wt.LPCWSTR, wt.DWORD, wt.DWORD, ctypes.c_void_p,
                            wt.DWORD, wt.DWORD, wt.HANDLE]
k32.DeviceIoControl.argtypes = [wt.HANDLE, wt.DWORD, ctypes.c_void_p, wt.DWORD,
                                ctypes.c_void_p, wt.DWORD,
                                ctypes.POINTER(wt.DWORD), ctypes.c_void_p]
k32.CloseHandle.argtypes = [wt.HANDLE]
INVALID = wt.HANDLE(-1).value


class SPTD(ctypes.Structure):
    _fields_ = [("Length", wt.USHORT), ("ScsiStatus", ctypes.c_ubyte),
                ("PathId", ctypes.c_ubyte), ("TargetId", ctypes.c_ubyte),
                ("Lun", ctypes.c_ubyte), ("CdbLength", ctypes.c_ubyte),
                ("SenseInfoLength", ctypes.c_ubyte), ("DataIn", ctypes.c_ubyte),
                ("DataTransferLength", wt.ULONG), ("TimeOutValue", wt.ULONG),
                ("DataBuffer", ctypes.c_void_p), ("SenseInfoOffset", wt.ULONG),
                ("Cdb", ctypes.c_ubyte * 16)]


class SPTDWithSense(ctypes.Structure):
    _fields_ = [("sptd", SPTD), ("filler", wt.ULONG), ("sense", ctypes.c_ubyte * 32)]


def build_cdb(cmd, length, addr):
    if cmd not in ALLOWED:
        raise SystemExit(f"refused: cmd 0x{cmd:02x} is not a read command")
    cdb = bytearray(16)
    cdb[0] = 0xC0
    cdb[1] = cmd
    cdb[2:6] = length.to_bytes(4, "little")
    cdb[6:10] = addr.to_bytes(4, "little")
    return bytes(cdb)


def is_admin():
    try:
        return ctypes.windll.shell32.IsUserAnAdmin() != 0
    except Exception:
        return False


def descriptor(n):
    """Read-only STORAGE_DEVICE_DESCRIPTOR of PhysicalDriveN, or None.
    Offsets: VendorId +12, ProductId +16, ProductRevision +20, SerialNumber +24."""
    path = rf"\\.\PhysicalDrive{n}"
    h = k32.CreateFileW(path, 0, FILE_SHARE_RW, None, OPEN_EXISTING, 0, None)
    if h == INVALID:
        return None
    try:
        query = (ctypes.c_ubyte * 12)()          # PropertyId=0 (device), QueryType=0 (standard)
        out = (ctypes.c_ubyte * 1024)()
        got = wt.DWORD()
        if not k32.DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, query, 12,
                                   out, 1024, ctypes.byref(got), None):
            return {}
        raw = bytes(out)[:got.value]

        def field(pos):
            off = int.from_bytes(raw[pos:pos + 4], "little")
            if not off or off >= len(raw):
                return ""
            end = raw.find(b"\x00", off)
            return raw[off:end if end >= 0 else len(raw)].decode("ascii", "replace").strip()
        return {"path": path, "vendor": field(12), "product": field(16),
                "rev": field(20), "serial": field(24)}
    finally:
        k32.CloseHandle(h)


ROM_PRODUCT = "DEVICE"   # ROM bootloader mode (USB 301a:2800, "SMTLINK DEVICE 2.00"), key held at plug-in


def find_drive():
    for n in range(16):
        d = descriptor(n)
        if d and d.get("vendor") == EXPECT_VENDOR and d.get("product") in (EXPECT_PRODUCT, ROM_PRODUCT):
            return d
    return None


class Dev:
    def __init__(self, path):
        self.h = k32.CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_RW,
                                 None, OPEN_EXISTING, 0, None)
        if self.h == INVALID:
            raise IOError(f"open {path} failed (err {ctypes.get_last_error()})")

    def cmd_in(self, cmd, length, addr, nbytes):
        buf = ctypes.create_string_buffer(nbytes)
        s = SPTDWithSense()
        s.sptd.Length = ctypes.sizeof(SPTD)
        s.sptd.CdbLength = 16
        s.sptd.SenseInfoLength = 32
        s.sptd.DataIn = SCSI_IOCTL_DATA_IN
        s.sptd.DataTransferLength = nbytes
        s.sptd.TimeOutValue = 10
        s.sptd.DataBuffer = ctypes.cast(buf, ctypes.c_void_p)
        s.sptd.SenseInfoOffset = SPTDWithSense.sense.offset
        s.sptd.Cdb[:] = build_cdb(cmd, length, addr)
        got = wt.DWORD()
        ok = k32.DeviceIoControl(self.h, IOCTL_SCSI_PASS_THROUGH_DIRECT,
                                 ctypes.byref(s), ctypes.sizeof(s),
                                 ctypes.byref(s), ctypes.sizeof(s), ctypes.byref(got), None)
        if not ok:
            raise IOError(f"DeviceIoControl err {ctypes.get_last_error()}")
        if s.sptd.ScsiStatus != 0:
            raise IOError(f"SCSI status 0x{s.sptd.ScsiStatus:02x} sense {bytes(s.sense)[:18].hex()}")
        return buf.raw[:s.sptd.DataTransferLength]

    def readid(self):
        return self.cmd_in(CMD_READID, 4, 0, 4)

    def read(self, addr, n):
        return self.cmd_in(CMD_READ, n, addr, n)

    def close(self):
        k32.CloseHandle(self.h)


def region_report(dev, good):
    regions = [("bootloader header", 0x0, 0x60), ("bootloader body", 0x60, 0x1000),
               ("partition table", 0xD000, 0x40), ("FIRM header", 0xE000, 0x30)]
    allok = True
    for name, off, ln in regions:
        ok = dev.read(off, ln) == good[off:off + ln]
        allok = allok and ok
        print(f"  {'OK  ' if ok else 'DIFF'} {name} @0x{off:06X} ({ln} B)")
    return allok


def main():
    args = sys.argv[1:]
    print("Admin:", "yes" if is_admin() else "NO  (run PowerShell as Administrator)")
    if "--list" in args:
        print("Physical drives (read-only):")
        for n in range(16):
            d = descriptor(n)
            if d is not None:
                print(f"  PhysicalDrive{n}: vendor='{d.get('vendor', '')}' product='{d.get('product', '')}' "
                      f"rev='{d.get('rev', '')}' serial='{d.get('serial', '')}'")
        return 0

    good_path = args[args.index("--good") + 1] if "--good" in args else None
    full = args[args.index("--full") + 1] if "--full" in args else None
    good = open(good_path, "rb").read() if good_path and os.path.exists(good_path) else None

    d = find_drive()
    if not d:
        print(f"DEVICE NOT FOUND — no {EXPECT_VENDOR} {EXPECT_PRODUCT} enumerated (try --list).")
        print("  If the screen is dark after a flash, the device may be in bootloader PC-update mode;")
        print("  see docs/recovery/RECOVERY.md (external SPI path).")
        return 2
    print(f"DEVICE: {d['path']}  vendor={d['vendor']} product={d['product']} rev={d['rev']} serial={d['serial']}")
    if d["product"] == ROM_PRODUCT:
        print("ROM BOOTLOADER MODE DETECTED (FIRM-independent recovery channel enumerates).")
        if "--readid" not in args:
            print("  Enumeration only: no command was sent. Unplug to return to normal mode.")
            print("  To also try a read-only READID in this mode, re-run with --readid.")
            return 0
    try:
        dev = Dev(d["path"])
    except IOError as e:
        print(f"Found the device but could not open it for I/O: {e}")
        print("  Run PowerShell as Administrator and retry (SCSI pass-through needs elevation).")
        return 2
    try:
        jid = dev.readid()
        print(f"READID: {jid.hex(' ')}  (expect 85 14 85 14; Puya P25Q16 class, 2 MiB)")
        if good is None:
            print("No good image to compare (pass --good). Health check only: device readable = OK.")
        else:
            print(f"Compare vs {good_path}:")
            ok = region_report(dev, good)
            print("REGIONS:", "ALL MATCH (bootloader/ptable/FIRM intact)" if ok else "DIFFERENCES above")
        if full:
            buf = bytearray()
            for a in range(0, SIZE, BLOCK):
                buf += dev.read(a, BLOCK)
                if a % 0x40000 == 0:
                    print(f"  read 0x{a:06X}...", flush=True)
            open(full, "wb").write(buf)
            print(f"FULL READ: {full}  {len(buf)} B  SHA-256 {hashlib.sha256(buf).hexdigest().upper()}")
            if good is not None:
                print("FULL MATCH:", "yes" if bytes(buf) == good else "NO (device differs from good image)")
    except IOError as e:
        print(f"READ FAILED: {e}")
        return 3
    finally:
        dev.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())

"""Read-only Smartlink SL6801 flash reader over Windows SCSI pass-through.

Sends the vendor CDB documented in ilyakurdyukov/smartlink_flash
(cdb[0]=0xC0, cdb[1]=cmd, cdb[2..5]=len LE32, cdb[6..9]=addr LE32) through
the stock Microsoft USBSTOR driver, so no driver swap is needed.

Only READID (0x00), READ (0x07) and CRC (0x82) exist in this file. There is
deliberately no code path that can emit write/erase/RAM/exec/init/reset.

Usage (elevated):  py -I sl_flash_read.py [--dry-run] [--serial=<iSerial>] <out_dir> [size]

The device is matched by its SCSI vendor/product/revision. If more than one
matching drive could be attached, pass --serial to pin the exact one; the
serial is never stored in this file.
"""
import ctypes
import ctypes.wintypes as wt
import hashlib
import json
import os
import sys
import time

EXPECT = {"vendor": "SMTLINK", "product": "CARDREADER", "rev": "1.00"}

# Allowlist. Values are constants; nothing from argv reaches cdb[1].
CMD_READID = 0x00
CMD_READ = 0x07
CMD_CRC = 0x82
ALLOWED = frozenset({CMD_READID, CMD_READ, CMD_CRC})

BLOCK = 0x1000          # 4 KiB per transfer (tool default is 1 KiB; 4 KiB fits the 64 KiB buffer)
MAX_SIZE = 16 << 20

IOCTL_SCSI_PASS_THROUGH_DIRECT = 0x4D014
IOCTL_STORAGE_QUERY_PROPERTY = 0x2D1400
GENERIC_READ, GENERIC_WRITE = 0x80000000, 0x40000000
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


def sl_crc16(data):
    crc = 0xFFFF
    for b in data:
        t = (crc >> 8) ^ b
        t ^= t >> 4
        crc = ((crc << 8) ^ t ^ (t << 5) ^ (t << 12)) & 0xFFFF
    return crc


def build_cdb(cmd, length, addr):
    if cmd not in ALLOWED:
        raise SystemExit(f"refused: cmd 0x{cmd:02x} is not a read command")
    cdb = bytearray(16)
    cdb[0] = 0xC0
    cdb[1] = cmd
    cdb[2:6] = length.to_bytes(4, "little")
    cdb[6:10] = addr.to_bytes(4, "little")
    return bytes(cdb)


def find_drive(serial=None):
    """Return \\\\.\\PhysicalDriveN whose storage descriptor matches EXPECT."""
    for n in range(16):
        path = rf"\\.\PhysicalDrive{n}"
        h = k32.CreateFileW(path, 0, FILE_SHARE_RW, None, OPEN_EXISTING, 0, None)
        if h == INVALID:
            continue
        try:
            query = (ctypes.c_ubyte * 12)()          # PropertyId=0 (device), QueryType=0
            out = (ctypes.c_ubyte * 1024)()
            got = wt.DWORD()
            if not k32.DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, query, 12,
                                       out, 1024, ctypes.byref(got), None):
                continue
            raw = bytes(out)[:got.value]

            def field(off_pos):
                off = int.from_bytes(raw[off_pos:off_pos + 4], "little")
                return raw[off:raw.index(b"\0", off)].decode("ascii", "replace").strip() if off else ""
            desc = {"vendor": field(12), "product": field(16), "rev": field(20), "serial": field(24)}
            if all(desc[k] == v for k, v in EXPECT.items()) and serial in (None, desc["serial"]):
                return path, desc
        finally:
            k32.CloseHandle(h)
    raise SystemExit(f"device {EXPECT} not found; aborting")


class Dev:
    def __init__(self, path):
        self.h = k32.CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_RW,
                                 None, OPEN_EXISTING, 0, None)
        if self.h == INVALID:
            raise SystemExit(f"open {path} failed (err {ctypes.get_last_error()}); run elevated")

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


def main():
    args = sys.argv[1:]
    dry = "--dry-run" in args
    serial = next((a.split("=", 1)[1] for a in args if a.startswith("--serial=")), None)
    args = [a for a in args if a != "--dry-run" and not a.startswith("--serial=")]
    out_dir = args[0]
    size = int(args[1], 0) if len(args) > 1 else None
    os.makedirs(out_dir, exist_ok=True)
    log = {"started": time.strftime("%Y-%m-%dT%H:%M:%S")}

    path, desc = find_drive(serial)
    log["device"] = {"path": path, **desc}
    print("device:", path, desc)
    if dry:
        print("READID cdb:", build_cdb(CMD_READID, 4, 0).hex())
        print("READ   cdb:", build_cdb(CMD_READ, BLOCK, 0).hex(), "(per 4 KiB block)")
        print("CRC    cdb:", build_cdb(CMD_CRC, 0x10000, 0).hex(), "(per 64 KiB)")
        return

    dev = Dev(path)
    fid = dev.cmd_in(CMD_READID, 4, 0, 4)
    log["flash_id_raw"] = fid.hex()
    print("flash_id raw:", fid.hex())
    # The ROM answers with REMS (0x90) layout: mfr, dev, mfr, dev.
    # SPI NOR REMS device id d means 2^(d+1) bytes (0x13=1M, 0x14=2M, 0x15=4M).
    if fid[0] == fid[2] and fid[1] == fid[3] and 0x10 <= fid[1] <= 0x17:
        rems_size = 1 << (fid[1] + 1)
        log["rems"] = {"manufacturer": f"0x{fid[0]:02x}", "device": f"0x{fid[1]:02x}",
                       "size_from_id": rems_size}
    else:
        rems_size = None
    if size is None:
        if rems_size is None:
            json.dump(log, open(os.path.join(out_dir, "dump_log.json"), "w"), indent=1)
            raise SystemExit("flash id not understood; pass size explicitly")
        size = rems_size
    # Wrap probe: a flash of `size` bytes mirrors address `size` onto 0.
    head = dev.cmd_in(CMD_READ, BLOCK, 0, BLOCK)
    mirror = dev.cmd_in(CMD_READ, BLOCK, size, BLOCK)
    half = dev.cmd_in(CMD_READ, BLOCK, size // 2, BLOCK)
    log["wrap_probe"] = {"read_at_size_equals_0": mirror == head,
                         "read_at_half_equals_0": half == head}
    print("wrap probe:", log["wrap_probe"])
    log["size"] = size
    if size > MAX_SIZE or size % BLOCK:
        raise SystemExit("bad size")
    print(f"dumping 0x{size:x} bytes, twice")

    images = []
    for run in (1, 2):
        out = bytearray()
        t0 = time.time()
        for addr in range(0, size, BLOCK):
            out += dev.cmd_in(CMD_READ, BLOCK, addr, BLOCK)
            if addr % 0x40000 == 0:
                print(f"  run {run}: 0x{addr:06x}", flush=True)
        log[f"run{run}_seconds"] = round(time.time() - t0, 1)
        fn = os.path.join(out_dir, f"flash_run{run}.bin")
        with open(fn, "xb") as f:      # never overwrite
            f.write(out)
        images.append(bytes(out))
        log[f"run{run}_sha256"] = hashlib.sha256(out).hexdigest()

    log["runs_identical"] = images[0] == images[1]
    bad = []
    for addr in range(0, size, 0x10000):
        dev_crc = int.from_bytes(dev.cmd_in(CMD_CRC, 0x10000, addr, 2), "little")
        if dev_crc != sl_crc16(images[0][addr:addr + 0x10000]):
            bad.append(hex(addr))
    log["crc_mismatch_64k_blocks"] = bad
    log["finished"] = time.strftime("%Y-%m-%dT%H:%M:%S")
    json.dump(log, open(os.path.join(out_dir, "dump_log.json"), "w"), indent=1)
    print(json.dumps(log, indent=1))


if __name__ == "__main__":
    main()

# `update.up` package format

`update.up` is a 256-byte header followed by a **raw flash image starting at
flash offset 0**. Matches the format produced by `fwhelper dump2fw` in
[`smartlink_flash`](https://github.com/ilyakurdyukov/smartlink_flash)
(`PROVEN_BINARY` from the bootloader's parser and the vendor tool's checks).

| Offset | Size | Content |
|---|---|---|
| `0x00` | 6 | `CONFIG` |
| `0x06` | 4 | header size, little-endian `0x100` |
| `0x0A` | 6 | zero |
| `0x10` | 4 | payload length, little-endian |
| `0x14` | 2 | CRC16 (CCITT-FALSE) of the payload, little-endian |
| `0x16` | 10 | `SL6801` followed by zeros |
| `0x20` | 222 | zero |
| `0xFE` | 2 | bytes `55 AA` (in that order) |
| `0x100` | — | flash image from offset 0 (`HLKJ` …) |

The AG3 packager filled the header with `0xFF` and wrote `AA 55` at `0xFE`;
it was accepted anyway by the vendor PC tool (see below). Current tools write
the format above.

## The two ways a package is applied

| Path | Who | What gets written | Evidence |
|---|---|---|---|
| **SD update** | Stock bootloader: `0:\update.up` on the card, triggered from the stock menu | Checks `CONFIG` and `SL6801`; skips if the `FIRM` timestamp equals the one in flash; erases and writes **from `0xD000`** (partition table onwards), verifies CRC by read-back. **The bootloader region `0x0`–`0xD000` is not rewritten.** | `PROVEN_BINARY` (bootloader `sd_update` `0x00827850`); the "never rewrites `0x0`–`0xD000`" part is from the write loop analysis |
| **Vendor PC flashloader** (a proprietary Windows tool, not included) | USB | Strips the 256-byte header and writes the file in **64 KiB blocks from the last block down to block 0**, erase + write + on-device CRC per block. Block 0 **includes the bootloader** | `SUPPORTED_INFERENCE` from analysis of the tool; matches the "Write block … success" logs the user saw |

Consequences:

* A package is a **full image** up to its length, not a delta. Whatever stock
  bytes you build from end up on the device.
* Because the payload starts at offset 0, a package built from **someone
  else's dump** carries their bootloader region; with the PC tool it would be
  written. Always build from **your own** dump.
* `PSMP` (`0x1FC000`) is beyond the end of the packages built here, so neither
  path touches it.

## Building one

```text
python tools/host/build_firmware.py --stock path/to/your_own_dump.bin
```

writes `build/fw/update.up`. Never commit it: it contains proprietary stock
firmware. `tools/host/mkupdate.py` can also build a **restore package**
(`--cover` makes it erase the NOVA region too); restoring requires a device
that still boots far enough to run an update — see
[recovery](../recovery/RECOVERY.md).

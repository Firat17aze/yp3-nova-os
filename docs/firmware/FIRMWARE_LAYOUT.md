# Firmware layout and the NOVA patch

All offsets are **flash offsets**; add `0x00C00000` for the execute-in-place
address (VA). Derived from the stock image of a YP3 2.0.43 unit
(`PROVEN_BINARY` unless marked).

## Stock flash map (2 MiB)

| Offset | Size | Name | Notes |
|---|---|---|---|
| `0x000000` | `0x60` | `HLKJ` header | load base `0x0081FBC0`, entry `0x00820001`, boot at `0x60` len `0xC8EC`, partition table at `0xD000` |
| `0x000060` | `0xC8EC` | Bootloader | runs from RAM; SD/USB update logic, LCD init |
| `0x00D000` | `0x40` | Partition table | count + 16-byte entries `{name[4], offset, length, crc16, …}` |
| `0x00E000` | `0x192570` | `FIRM` | 0x30-byte header `{hdr_len, timestamp, 0, 0, loadToRam 0x804C00, runFromRam 0x804C01, loadLength 0x1000, loadCrc}` then code |
| `0x1A0570` | — | (gap, zero-filled in stock) | NOVA puts the **Gate** here (136 B) and extends `FIRM`'s length to cover it |
| `0x1A1000` | `0x2038` | `TONE` | alarm sounds |
| `0x1A4000` | — | (erased, `0xFF`) | NOVA payload + 16-byte trailer |
| `0x1FC000` | `0x4000` | `PSMP` | settings / NV data **specific to each device** (e.g. Bluetooth address). Never publish it, never overwrite it with someone else's |

Reference hashes of the stock partitions on the studied unit (so you can check
your own dump with [`tools/host/verify_stock.py`](../../tools/host/verify_stock.py)):

| Region | SHA-256 |
|---|---|
| Bootloader region `0x0`–`0xD000` | `47fe9ad6074d83b8d2a0619bdfb66a021bd94ba4e86abdfaeda574952ed038af` |
| `FIRM` `0xE000`, len `0x192570` (CRC16 `0x49A6`, timestamp `0x8F20F1C2`) | `e2a7b86339030b94268dac7d562a167613a3e769c866790353b4921cad85dbdc` |
| `TONE` `0x1A1000`, len `0x2038` (CRC16 `0x9177`) | `7f2882af95534ec56c6261ac14c74ddcf9a83c8deb4b5e97e333b2ee3f8b4ace` |

**CRC16**: CRC-16/CCITT-FALSE (poly `0x1021`, init `0xFFFF`, no reflection,
no final XOR). The same function is used for partition CRCs, the update
package, the on-device CRC command and the NOVA trailer.

## What the NOVA patch changes

```mermaid
flowchart LR
    subgraph FIRM["FIRM (stock code, XIP)"]
      SP["switch_page 0x00D0DAE0"] -->|"0x00D0DD34: bl page24_init<br/>patched to bl Gate"| G
    end
    G["Gate 0x00DA0570<br/>(136 B in the FIRM gap)"] -->|"trailer + CRC OK"| N["nova_entry 0x00DA4001"]
    G -->|"any mismatch"| P24["stock page24_init 0x00D04325"]
    N -->|"returns to 0x00D0DD38"| SP
    P24 -->|"returns to 0x00D0DD38"| SP
```

| Change | Location | Detail |
|---|---|---|
| Hook | `0x00D0DD34` (flash `0x10DD34`) | `bl page24_init` (`f6 f7 f6 fa`) → `bl 0x00DA0570` |
| Gate | `0x1A0570` | 112 bytes of code + 6 literals: magic, base, length, CRC word, entry, fallback ([`gate.s`](../../src/platform/sl6801/gate.s)) |
| Payload | `0x1A4000` | `nova_fw.bin` (linked at `0x00DA4000`, entry `nova_entry` first) |
| Trailer | right after the payload | `{u32 'NOVA' 0x41564F4E, u32 length, u32 crc16 \| ~crc16<<16, u32 entry\|1}` |
| Partition table | `FIRM` entry | length extended to the end of the Gate; CRC16 recomputed |
| `FIRM` timestamp | `0xE004` | incremented — the SD updater skips images whose timestamp equals the flash's |

The Gate pushes `r0–r3`, checks magic, length, CRC word and entry, recomputes
the CRC16 over the payload, and then `bx` either to NOVA or to the stock
`page24_init`, restoring `r0–r3` either way. Both targets return to
`0x00D0DD38` in `switch_page`. The Gate was emulated with mutated inputs in
the AG3/AG4 work (`PROVEN_BINARY` by emulation); AG6's readback showed the
on-chip literals match the payload (`PROVEN_BINARY`). That the success path is
taken at runtime is `PROVEN_PHYSICAL` since D1/AG7 (NOVA pixels appeared).

The patcher [`tools/host/mkpatch_ag7.py`](../../tools/host/mkpatch_ag7.py)
refuses to run unless the stock image has the expected bytes at the hook, a
zero-filled Gate area, an erased payload area, and the older hook sites
(`0x00D00DCE`, page 10/24 stubs) untouched.

## Older hook sites (history)

| Build | Site | Result |
|---|---|---|
| AG3 | `0x00D0F0E6` page-10 dispatch stub | never reached from "Gravador" |
| AG4 | `0x00D0F134` page-24 dispatch stub | reached after the stock page was built |
| AG5 | `0x00D00DCE` dirty-DB dialog callback | not on the normal path |
| AG6, D1, D2, AG7 | `0x00D0DD34` `bl page24_init` | reached (`PROVEN_PHYSICAL`) |

See [UPDATE_UP_FORMAT.md](UPDATE_UP_FORMAT.md) for the package format and
[../bootloader/BOOTLOADER.md](../bootloader/BOOTLOADER.md) for how it is applied.

# Bootloader and boot decision

The bootloader lives in flash `0x000060`–`0x00C94C` (header `HLKJ` at 0),
is copied to RAM at `0x0081FBC0` and starts at `0x00820001`. Everything below
is `PROVEN_BINARY` from the stock image unless marked.

## Boot decision (`0x008204EC`)

```mermaid
flowchart TD
    R["reset / power on"] --> P["read PMU: flag = ((pmu[0x23] >> 6) << 1) | (pmu[0x00] & 1)"]
    P -->|"flag == 7"| PC["clear flag → 'update from PC' USB mode<br/>(0x00820448 → ROM handlers)"]
    P -->|"flag == 6"| SD["clear flag → init HW + LCD,<br/>'Finding file...' → sd_update 0x00827850"]
    P -->|"otherwise"| LF["load FIRM (CRC + loadCrc checks)"]
    LF -->|"ok"| RUN["jump to FIRM reset code 0x00804C01"]
    LF -->|"failure"| PC
```

* The decision reads **only PMU registers** — no key is sampled before it
  (`PROVEN_BINARY` for this code path). The `smartlink_flash` project
  documents entering the ROM bootloader (`301A:2800`) by holding a key while
  plugging USB; on this unit no such key was found and the mode was never
  observed. That entry may happen in the mask ROM, before this code runs
  (`UNVERIFIED`).
* The stock menu's "update" action sets flag 6 (`pmu_set_sd_update` at
  `0x0082844C`) and reboots.
* A `FIRM` that fails its checks routes to the USB update mode, whose protocol
  lives in the mask ROM and was **not** reverse-engineered.

## SD update (`sd_update` `0x00827850`)

1. Open `0:\update.up`.
2. Check `CONFIG` and `SL6801` in the header.
3. Read the partition table pointer from the **current flash**.
4. Compare the `FIRM` timestamp in the file with the one in flash: equal →
   "no update".
5. Erase 4 KiB sectors from `0xD000`, write in 0x200 chunks, CRC16 compare by
   read-back ("crc cmp"), "Update finish!", reboot.

The bootloader region is not part of what it writes. Details of the package:
[UPDATE_UP_FORMAT.md](../firmware/UPDATE_UP_FORMAT.md).

## What this means for safety

* A broken `FIRM` *should* drop into USB update mode rather than brick —
  but nobody has demonstrated writing a recovery image in that mode on this
  unit.
* A broken **bootloader region** (possible with the vendor PC tool, which
  writes block 0) has no known recovery except an external SPI programmer.
* NOVA only changes `FIRM` and unused areas, and is entered from a menu, so a
  NOVA crash so far always returned to a booting stock firmware
  (`PROVEN_PHYSICAL` across AG3–AG7). That is luck plus design, not a
  guarantee.

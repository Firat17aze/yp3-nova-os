# Backup and recovery

> **No recovery method is proven for a player that no longer boots.**
> Read [SECURITY.md](../../SECURITY.md) before installing anything.

## Before you touch the flash

1. **Back up the microSD card** (it holds your music and the stock `DBROOT`
   database).
2. **Dump the SPI flash twice** with the read-only tool and compare:

   ```text
   py -I tools/device-readonly/sl_flash_read.py --dry-run dump_dir   # review the CDBs first
   py -I tools/device-readonly/sl_flash_read.py dump_dir             # elevated prompt
   ```

   It refuses to overwrite files, reads the whole chip twice, compares
   SHA-256 and checks the on-device CRC16 of every 64 KiB block. Keep the
   dump private: it contains proprietary firmware and your device's `PSMP`
   (settings, Bluetooth pairing records).
3. Run `python tools/host/verify_stock.py dump_dir/flash_run1.bin`. If it does
   not say "compatible", stop — every stock address in this project is
   specific to firmware YP3 2.0.43.
4. Battery above 50 %, direct USB cable (no hub), Explorer closed.

## What survives what

| Failure | What still works | Level |
|---|---|---|
| NOVA crashes / resets after entering "Gravador" | Stock firmware boots normally; NOVA runs again only when "Gravador" is selected | `PROVEN_PHYSICAL` (AG4, AG7, AG7 Hotfix) |
| Gate detects a bad payload | Stock recorder opens instead | `PROVEN_BINARY` (emulation); not exercised physically |
| `FIRM` fails to load | Bootloader enters USB "update from PC" mode | `PROVEN_BINARY` (code path); never observed |
| Bootloader region (`0x0`–`0xD000`) corrupted | Only the mask ROM; recovery would need the ROM USB mode or an SPI programmer | `UNVERIFIED` |
| Power loss during erase/write | Unknown | — |

## Restoring stock while the player still boots

Build a restore package **from your own dump**:

```text
python tools/host/mkupdate.py <current_patched_image.bin> <your_stock_dump.bin> restore.up --cover <current_patched_image.bin>
```

and apply it through the same update path you used to install. `--cover`
makes the package extend over the NOVA region so it is erased back to `0xFF`.
The restore package was generated and checked offline during development
(byte-identical to stock after applying, in simulation); **applying it on the
device was not recorded**. Remember: a reboot that lands on stock Home does
not mean the stock image is back — NOVA stays in flash until overwritten.

## If it does not boot

Untested options, in order of preference:

1. **ROM USB mode** (`301A:2800`). The entry method on this unit is unknown.
   `tools/device-readonly/sl_recovery_diag.py` detects whether the player
   enumerates in that mode; it sends nothing that writes. The write commands
   are documented by `smartlink_flash` but were never tried here. A
   one-sector reversible write test in the unused area `0x1F0000` was
   proposed as the first step (see the original plan in
   [`research/reports/01_baseline_rev_eng/NOVA_RECOVERY.md`](../../research/reports/01_baseline_rev_eng/NOVA_RECOVERY.md)).
2. **External SPI programmer** on the Puya 2 MiB SOIC-8 chip.
   * Check the **exact part marking and supply voltage first** — the P25Q16
     family has 3.3 V and 1.8 V variants. A plain CH341A drives ~5 V on its
     data lines.
   * Read twice and compare before writing anything; write **your own** dump
     (writing an old dump also rolls back `PSMP`).
   * In-circuit reading may need the SoC held in reset.

`tools/host/sl_recovery_plan.py` produces an offline sector-by-sector
erase/write/CRC plan for a stock image; no tool in this repository can write
to the device, by design.

# FIRMWARE_MAP — SL6801 / YP3 2.0.43

Source image: `evidence/flash_dump/flash_run1.bin`, 2 097 152 B, SHA-256 `<sha256 of private full-chip dump>`.
Tools: `tools/fw_triage.py`, `find_xip_base2.py`, `find_ram_overlays.py`, `disasm_lit.py`.

## Hardware (FACT unless marked)
| Item | Value | Evidence |
|---|---|---|
| Flash | Puya SPI NOR, 2 MiB | READID `85 14 85 14`; mirror probe at 0x200000 == 0x0 |
| CPU | ARMv7-M (Cortex-M3/M4 class), Thumb-2, little-endian | HardFault @0x804C90 uses `MRS MSP/PSP`; CMSIS `AIRCR` write @0x804CAC |
| Boot ROM API | `printf` @0x2B0 (matches smartlink `sl6801_sys.h`) | `bl 0x2b0` @0x805288 |
| Display | Sitronix ST7789S, RGB565 | strings `st7789s_lcd_init`, `RGB565 lcdc_read` @0xC038 |
| Keys | ADC ladder `/dev/kadc_ch1`, `/dev/key_onoff`, `/dev/key_io` | strings @0x4B4AE.. |
| Audio | hardware EQ (7 presets), WAV/ADPCM recorder, FLAC string | strings @0x4AADE.. |
| Bluetooth | A2DP source+sink, AVRCP; `bt_addr` in PSMP | strings @0x49B7A.. |
| Clocks | 384 MHz, 192 MHz, 32 MHz constants in init | literals @0x8052F8.. (HYPOTHESIS: 192 MHz CPU) |
| Battery check at boot | `printf("-bat=%d")`, threshold 3200 | @0x805286 (HYPOTHESIS: mV) |

## Address map
| Range | Content | Flash source | Evidence |
|---|---|---|---|
| 0x000000–0x05C000 | Boot ROM | — | SVC/PendSV/IRQ vectors point at 0xB4F5/0xB5A9/0x825D |
| 0x804800–0x805800 | FIRM RAM block: vector table (272 entries) + startup | 0xE030 (+0x1000) | `loadCrc` 0x68E1 == crc16(FIRM[0x30:0x1030]); reset code at 0x804C40 |
| 0x80C000–0x81AACC | RAM code/data overlay | va − 0x7D37D0 | pointer/prologue histogram (HYPOTHESIS, strong) |
| 0x81AACC–0x86AE98 | .bss (zeroed by reset), stack top 0x86AE98 | — | reset loop @0x804C70 |
| 0x81FBC0– | Bootloader (runs before FIRM) | 0x60, 51 436 B | HLKJ base; startup @0x820000 |
| 0xC00000–0xE00000 | **Flash XIP window** (main firmware executes here) | va − 0xC00000 | 616 code / 369 string pointer hits vs next 56/38 |

## Flash layout
| Offset | Size | Name | CRC16 |
|---|---|---|---|
| 0x000000 | 0x60 | `HLKJ` header: base 0x81FBC0, entry 0x820001, boot @0x60 len 0xC8EC, ptable @0xD000 | — |
| 0x000060 | 0xC8EC | Bootloader | OK |
| 0x00D000 | 0x40 | Partition table (3 entries, ver 0) | — |
| 0x00E000 | 0x192570 | `FIRM`: 0x30 header {hdr_len, timestamp 0x8F20F1C2, 0, 0, loadToRam 0x804C00, runFromRam 0x804C01, loadLength 0x1000, loadCrc 0x68E1} | OK |
| 0x1A1000 | 0x2038 | `TONE` (alarm sounds, e.g. `alarm1.mp3`) | OK |
| 0x1FC000 | 0x4000 | `PSMP` settings/NV (`bt_addr`), CRC not stored | n/a |

## Display (FACT, bootloader code)
`st7789s_lcd_init` @0x827638: SLPOUT(0x11), 120 ms, MADCTL(0x36)=0x00 portrait, **COLMOD(0x3A)=0x05 RGB565**, PORCTRL B2 0C 0C 00 33 33, GCTRL B7 35, VCOMS BB …
Caller @0x82760C then clears **x=0,y=0,w=0xF0,h=0x140 → 240×320** via `lcd_fill` @0x8213C8.
LCD descriptor @0x8275D2 stores RAMWR 0x2C, RAMRD 0x2E, CASET 0x2A, RASET 0x2B. Command write @0x821960, data write @0x82196C.

## Boot decision (FACT, bootloader main @0x8204EC)
`flag = ((pmu[0x23] >> 6) << 1) | (pmu[0x00] & 1)` (read @0x828490; PMU reg read 0x820BD0 / write 0x820B68)
| flag | path |
|---|---|
| 7 | PC/USB update mode (0x820448), flag cleared |
| 6 | SD update: init HW+LCD, "Finding file...", `sd_update_entry` @0x823CA0 |
| other | "load firmware disp." → load FIRM (0x820DA8/0x820470); **on failure → PC update mode** |
`pmu_set_sd_update(on)` @0x82844C sets pmu[0x23]|=0xC0, pmu[0]&=0xFE (=6); off clears.

## SD update (FACT, `sd_update` @0x827850)
1. open `0:\update.up` via file vtable @0x82C678 (open/read/seek/size/progress); malloc(0x200) = ROM 0xC70.
2. `memcmp(hdr,"CONFIG",5)` (ROM 0xC54) → "header pass"; `memcmp(hdr+0x16,"SL6801",6)` → "mark pass".
3. reads **current flash** ptable pointer (HLKJ+0x20 = 0xD000) = `parition_start`; header size from `hdr+6`.
4. compares FIRM timestamp in file vs flash: **equal → no update**; different → "time is not same".
5. erases 4 KiB sectors from `parition_start` (0x8220E0), progress 0–50 %.
6. writes 0x200 chunks, CRC16 (seed 0xFFFF), "crc cmp %x %x"; then "Update finish!", reboot (0x82851C).
**Writes start at 0xD000: bootloader 0x0–0xD000 is not rewritten by update.up** (HYPOTHESIS until the write loop @0x827AF0 is fully traced).
Format matches smartlink `fwhelper dump2fw`: `CONFIG`, size@6=0x100, fw_size@0x10, crc16@0x14, chip@0x16, 0x55AA@0xFE, then image.

## DBROOT (from device files, see `src/core/nova_dbroot.c`)
`db_audio.db` 542-byte records; `db_artist.db`/`db_album.db` sorted 24-byte groups → u32 byte offsets into `db_audio.db`. Firmware strings: `music init albums/artists total`, `album db is dirty`, `0:\DBROOT\ebook\%08d.idx`.

## Open
- Exact source of 0x80C000 overlay: confirm in init copy routine.
- LCD init sequence → real resolution (CASET/RASET values).
- Update.up verification details (CRC/signature?) in bootloader code.
- Artist-index 8-byte drift.

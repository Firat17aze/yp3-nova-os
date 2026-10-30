# Hardware

The target is an inexpensive MP3 player built around the **Smartlink SL6801**
SoC. The unit studied here shows firmware version **YP3 2.0.43** on screen.
Other players using the same SoC exist under many brand names; nothing here
has been checked on any other unit.

| Item | Finding | Level | Evidence |
|---|---|---|---|
| SoC | Smartlink SL6801 (not SL6806) | `SUPPORTED_INFERENCE` (strong) | USB IDs and SCSI INQUIRY match the SL6801 card-reader signature documented by `smartlink_flash`; SL6806 reports different IDs |
| CPU | ARMv7-M, Thumb-2, little-endian (Cortex-M3/M4 class) | `PROVEN_BINARY` | HardFault handler uses `MRS MSP/PSP`; CMSIS `AIRCR` writes; all code is Thumb-2. The project builds for `-mcpu=cortex-m4 -mfloat-abi=soft`; whether an FPU exists is unknown |
| Clock | 192 MHz assumed for the cycle counter → ms conversion | `UNVERIFIED` | Literals 384/192/32 MHz in init code |
| Boot ROM | Mask ROM at `0x00000000`, ~`0x5C000` bytes; ROM `printf` at `0x2B0`, heap `malloc`/`free` at `0x9D50`/`0x9E3C` | `PROVEN_BINARY` for call sites; ROM contents were never dumped | |
| SRAM | `0x00800000`–`0x00880000` (512 KiB window) | `SUPPORTED_INFERENCE` | Address use in code; exact size not measured |
| SPI NOR flash | Puya, JEDEC/REMS `85 14`, **2 MiB** (P25Q16-class) | `PROVEN_PHYSICAL` | READID over USB; size confirmed by address-wrap probe |
| Flash mapping | Execute-in-place window `0x00C00000`–`0x00E00000` (flash offset + `0xC00000`) | `PROVEN_BINARY` | Pointer histogram, cross-references |
| Display | 128×160, RGB565, SPI with DMA; main firmware initialises a **GC9106**-class controller (`gc9106_lcd_init` at `0x00D6481C`) | `PROVEN_BINARY` for the resolution registered with LVGL (`0x00A00080` = 128×160) and the init routine; `PROVEN_PHYSICAL` that 128×160 fills the panel (D1, AG7) | The bootloader also contains an ST7789S 240×320 init — generic SDK code, not this panel. Some AG7 documents say "ST7735": that name is not backed by evidence |
| Colour order | RGB vs BGR and byte order **not settled** | `UNVERIFIED` | See D1/D2 contradiction in [history](../history/DEVELOPMENT_HISTORY.md) |
| Backlight | on/off and timeout only; no brightness level API found | `SUPPORTED_INFERENCE` | |
| Keys | 5 physical keys; GPIO ×2, ADC ladder, PMU on/off | `PROVEN_PHYSICAL` (count), `PROVEN_BINARY` (drivers) | [keypad](../keypad/KEYPAD.md) |
| Audio | Stock decoders mp3/wav/aac/m4a/wma/flac/ape/ogg; hardware EQ with 7 presets; WAV/ADPCM recorder | `PROVEN_BINARY` (strings, command tables) | |
| Bluetooth | A2DP source and sink; AVRCP **target only** (no controller, no SetAbsoluteVolume sender) | `PROVEN_BINARY` | |
| RTC | No RTC read/set API found | `SUPPORTED_INFERENCE` | NOVA uses a non-persistent software clock |
| Storage | microSD exposed over USB as mass storage (`SMTLINK` / `CARDREADER`), FAT32; stock music database in `DBROOT\` on the card | `PROVEN_PHYSICAL` | |

## USB identity (public, useful for reproduction)

| Mode | VID:PID | SCSI INQUIRY | Status here |
|---|---|---|---|
| Normal (card reader, firmware running) | `301A:2801`, bcdDevice `0x0100` | `SMTLINK` / `CARDREADER` / `1.00` | Observed |
| ROM bootloader ("update from PC") | `301A:2800` | `SMTLINK` / `DEVICE` / `2.00` (per `smartlink_flash`) | **Never observed** on this unit; the key combination to enter it is unknown |

The USB serial string of the unit studied is deliberately not published. The
read-only tool matches devices by vendor/product/revision and accepts an
optional `--serial`.

## What is unknown

* Exact SRAM size, CPU clock, presence of an FPU.
* Panel controller part number from the physical marking.
* Physical key labels and the fifth key.
* Flash chip supply voltage (needed before any clip-on SPI programming: do not
  assume 3.3 V).
* How to enter the ROM bootloader mode.

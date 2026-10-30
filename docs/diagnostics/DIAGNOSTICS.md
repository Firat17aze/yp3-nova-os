# Diagnostics

## READ-ONLY tools (host ↔ device, no writes)

| Tool | What it does | Writes anything? |
|---|---|---|
| [`tools/device-readonly/sl_usb_enum.ps1`](../../tools/device-readonly/sl_usb_enum.ps1) | Lists Smartlink USB devices via PnP | No |
| [`tools/device-readonly/sl_flash_read.py`](../../tools/device-readonly/sl_flash_read.py) | Full SPI flash dump over Windows SCSI pass-through; allowlist READID `0x00`, READ `0x07`, CRC `0x82` only; `--dry-run` prints the CDBs | Only local files; refuses to overwrite |
| [`tools/device-readonly/sl_recovery_diag.py`](../../tools/device-readonly/sl_recovery_diag.py) | Enumeration check (card-reader vs ROM mode), READID, region compare against a known-good dump | No |
| [`tools/device-readonly/check_media.py`](../../tools/device-readonly/check_media.py) | Inspects the mounted card's `DBROOT` (read-only) | No |

The vendor commands are sent through the stock Microsoft USB mass-storage
driver; no driver swap is needed. Elevated (Administrator) prompt required.
There is **no** code path in these files that can emit write, erase, RAM,
execute, init or reset commands. (One historical session used the vendor
`INIT 0x81` command during a readback; the current tools do not include it.)

## OFFLINE tools (no device)

`tools/host/`: `build_firmware.py`, `verify_stock.py`, `mkpatch_ag7.py`,
`mkupdate.py`, `sl_recovery_plan.py`, `fw_triage.py`, `make_demo_data.py`.
`tools/analysis/`: small disassembly/cross-reference helpers used during the
reverse engineering (see [methodology](../reverse-engineering/METHODOLOGY.md)).

## FLASH / ERASE / WRITE operations

**None are provided.** Installing a candidate was always a manual step by the
device owner with the vendor's own update mechanism. If you add a write tool,
keep it in a separate directory, make it refuse to run without an explicit
flag, and document its recovery story first.

## On-device diagnostic ring buffer (`port.c`)

```c
struct { uint32_t head, pump_count; struct { uint32_t ts; uint8_t event, d0, d1, d2; } entries[30]; }
diag_buf __attribute__((section(".noinit")));
```

| Event | Logged when | d0, d1, d2 |
|---|---|---|
| `0x01` | `nova_entry` called | from_page, arg1, ctrl_id |
| `0x02` | after stock `page24_init` | page_state +10, +11, +0x68 |
| `0x03` | `pump` timer created | — |
| `0x10` | every `pump` call | state, page_state +10, +0x68 |
| `0x11` / `0x12` / `0x13` | startup begin / ok / failed | |
| `0x14` | key read | key, state, raw mailbox byte |
| `0x20` / `0x21` | exit requested / teardown done | |
| `0x3E` | LCD DMA still busy after timeout | busy byte |

`ts` is the DWT cycle counter. The buffer sits in NOVA's RAM window, which
the stock reset code does not clear, so it should survive a warm reset
(`SUPPORTED_INFERENCE`).

**Gap:** nothing can read it yet. The read-only USB commands read SPI flash,
not RAM. Ideas, none implemented: render the buffer on the LCD on the next
NOVA entry before anything else; copy it into an unused flash sector (a
write, with all the risk that implies); find a RAM-read vendor command.

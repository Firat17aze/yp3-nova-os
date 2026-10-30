# Tools

| Folder | Talks to a device? | Contents |
|---|---|---|
| [`host/`](host/) | **No** (offline) | `build_firmware.py` (payload build, optional local candidate), `verify_stock.py` (is this dump the expected stock?), `mkpatch_ag7.py` (hook + Gate + payload + trailer), `mkupdate.py` (wrap an image as `update.up`, restore packages with `--cover`), `sl_recovery_plan.py` (offline erase/write/CRC plan), `fw_triage.py` (partition/CRC/strings triage), `make_demo_data.py` (fictional DBROOT for the simulator), `make_lv_conf.py`, `mkfont_gdi.c` (font rasteriser, Windows) |
| [`device-readonly/`](device-readonly/) | **Read-only** | `sl_flash_read.py` (full dump), `sl_recovery_diag.py` (enumeration/ROM-mode check, region compare), `sl_usb_enum.ps1`, `check_media.py` (card) |
| [`analysis/`](analysis/) | No | disassembly and cross-reference helpers (`capstone`, see `requirements.txt`) |

There is **no** tool that writes, erases or executes anything on a device.
Outputs of `fw_triage.py`, `build_firmware.py --stock` and the read-only
dumper contain proprietary firmware and personal device data: keep them in
`build/` or another ignored location.

Most scripts take paths as arguments and were written for Windows (`py -I
script.py …`); the offline ones also run on Linux. The read-only device tools
use Windows SCSI pass-through and need an elevated prompt.

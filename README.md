# YP3 NOVA OS

**Open-source firmware research and an experimental user interface for
Smartlink SL6801-based MP3 players** — ARM reverse engineering, LVGL,
firmware patching and hardware diagnostics.

> [!WARNING]
> **Experimental firmware research — not production-ready. Development
> currently on hold. Contributions welcome.**
> Installing anything derived from this repository modifies your player's
> firmware and can brick it. No recovery method for a non-booting player has
> been proven. Read [SECURITY.md](SECURITY.md) first.

[Leia em português](README.pt-BR.md) ·
[Current status](docs/CURRENT_STATUS.md) ·
[Roadmap](ROADMAP.md) ·
[History](docs/history/DEVELOPMENT_HISTORY.md) ·
[Contributing](CONTRIBUTING.md)

---

## What this is

Cheap MP3 players built on the **Smartlink SL6801** (an ARMv7-M SoC with a
2 MiB SPI NOR flash and a 128×160 SPI LCD) ship with a closed firmware and a
limited interface. **NOVA** is an attempt to run a new music-player interface
— built with [LVGL](https://lvgl.io) — *inside* the stock firmware, reusing
its drivers, file system, music database, audio decoder and Bluetooth stack.

The project has two halves:

1. **NOVA itself**: an LVGL 8.0.2 UI (home carousel, library, search,
   now-playing, favourites, settings, Bluetooth, clock), a library engine that
   streams the stock music database, and a device port that calls stock
   functions found by reverse engineering.
2. **The knowledge needed to get it there**: flash layout, update format,
   boot flow, RTOS tasks, the page system, the keypad pipeline, the LCD path,
   and a careful record of eight physical tests — mostly failures.

The unit studied runs stock firmware **YP3 2.0.43**. Every stock address in
this repository is specific to that version.

## Why it is public

The project consumed a lot of reverse-engineering and hardware testing time
and reached a point where the next steps need fresh eyes. Rather than let the
findings rot on one computer, they are published so that anyone with the same
hardware can understand, reproduce and continue the work.

## Status at a glance

| Area | State |
|---|---|
| NOVA renders on the real player | **Partially** — the first frame appears (`PROVEN_PHYSICAL`) |
| Navigation with the physical keys | **Not working** — no key response observed |
| Stability | **Spontaneous reboot ~5 s after entry**; cause not confirmed |
| Return to the stock UI | Never observed (the reboot returns to stock Home) |
| Audio, Bluetooth, favourites, EQ on the device | Written, **never tested** on hardware |
| Payload build | Reproducible, byte-identical to the last candidate |
| Host tests | 8 suites pass in CI (fictional data) |
| Flash layout, `update.up`, boot flow, hook, gate | Documented from bytes, several confirmed physically |

Full details, the last tested build and its SHA-256, competing hypotheses and
where to start: **[docs/CURRENT_STATUS.md](docs/CURRENT_STATUS.md)**.

> NOVA is **not** a complete operating system and is not close to being one.
> The name stuck from the start of the project.

## Screenshots

These come from the **Windows simulator** with a **fictional** music library.
They show the intended UI, **not** the device. No photograph of NOVA running
on the real player was taken; the only on-device observations are written
descriptions in the [history](docs/history/DEVELOPMENT_HISTORY.md).

| Home | Tracks | Now playing | Search | Settings |
|---|---|---|---|---|
| ![Home](assets/screenshots/simulator/home.png) | ![Tracks](assets/screenshots/simulator/tracks.png) | ![Now playing](assets/screenshots/simulator/now_playing.png) | ![Search](assets/screenshots/simulator/search.png) | ![Settings](assets/screenshots/simulator/settings.png) |

![Home carousel](assets/screenshots/simulator/home_carousel.png)

## How it works

```mermaid
flowchart LR
    U["User selects<br/>'Gravador' on stock Home"] --> SP["stock switch_page<br/>(PreTask)"]
    SP -->|"patched call at 0x00D0DD34"| G["Gate<br/>checks payload CRC"]
    G -->|ok| E["nova_entry<br/>(PreTask)"]
    G -->|mismatch| R["stock recorder"]
    E -->|"registers 20 ms timer<br/>in stock LVGL"| VT["ViewTask runs pump()"]
    VT --> L["NOVA LVGL 8.0.2<br/>+ UI"]
    L -->|flush_cb| LCD["stock /dev/lcd<br/>SPI + DMA"]
    K["keys → stock mailbox"] --> L
```

* **Stock firmware** stays in place and boots normally. NOVA lives in unused
  flash (`0x1A4000`) and is entered only from the "Gravador" (voice recorder)
  menu item, so a crash in NOVA has so far always ended back in a working
  stock firmware.
* **Hook**: one `bl` instruction inside `switch_page` is redirected.
* **Gate**: 136 bytes of Thumb-2 that verify the payload trailer and CRC16
  and fall back to the stock recorder on any mismatch.
* **`nova_entry`** runs on the page task (PreTask), calls the real stock page
  constructor, pauses the stock display refresh and registers a 20 ms timer.
* **`pump`** runs on the graphics task (ViewTask) inside the stock LVGL timer
  handler and drives NOVA's own LVGL instance.
* **Input** comes from the stock key mailbox; **output** goes through the
  stock LCD driver (SPI + DMA).

Read more: [architecture](docs/architecture/ARCHITECTURE.md) ·
[firmware layout](docs/firmware/FIRMWARE_LAYOUT.md) ·
[`update.up`](docs/firmware/UPDATE_UP_FORMAT.md) ·
[bootloader](docs/bootloader/BOOTLOADER.md) ·
[RTOS tasks](docs/rtos/RTOS_TASKS.md) ·
[LVGL](docs/lvgl/LVGL_INTEGRATION.md) ·
[display](docs/display/DISPLAY_PIPELINE.md) ·
[keypad](docs/keypad/KEYPAD.md) ·
[memory map](docs/memory-map/MEMORY_MAP.md) ·
[hardware](docs/hardware/HARDWARE.md) ·
[stock symbols](docs/reverse-engineering/STOCK_SYMBOLS.md)

## Building

Windows 11 was the development platform; Linux works for everything except
the simulator. Details: **[docs/getting-started/BUILDING.md](docs/getting-started/BUILDING.md)**.

```text
git clone --recurse-submodules https://github.com/victormrreis/yp3-nova-os.git
cd yp3-nova-os
python tests/run_host_tests.py          # host tests, fictional data
python tools/host/build_firmware.py     # ARM payload (arm-none-eabi-gcc 14.2.Rel1)
```

The payload build needs no proprietary input and reproduces the last
candidate's `nova_fw.bin` bit-for-bit. Producing an installable package
requires a flash dump of **your own** player:

```text
python tools/host/verify_stock.py my_dump.bin
python tools/host/build_firmware.py --stock my_dump.bin   # output stays in build/, never commit it
```

No stock firmware, dump, or vendor tool is distributed here.

## Risks

* The player can crash, reboot in a loop, corrupt its firmware or stop booting.
* Offline validation has passed for every candidate that later failed on
  hardware.
* A reboot into stock Home does **not** mean the stock firmware was restored.
* Recovery of a non-booting player (ROM USB mode or an external SPI
  programmer) has **never** been demonstrated on this hardware.
* Nothing here is safe "100 %". See [SECURITY.md](SECURITY.md) and
  [recovery](docs/recovery/RECOVERY.md).

## Repository layout

| Path | Content |
|---|---|
| [`src/`](src/) | NOVA: `ui/`, `app/`, `core/`, `platform/sl6801/` (device port, linker script, gate), `lv_conf.h` |
| [`tests/`](tests/) | host unit tests + fixture generator + runner |
| [`sim/`](sim/) | Windows simulator |
| [`tools/host/`](tools/host/) | offline build, patch, package, verify |
| [`tools/device-readonly/`](tools/device-readonly/) | read-only USB tools (dump, diagnose) |
| [`tools/analysis/`](tools/analysis/) | reverse-engineering helpers |
| [`experiments/`](experiments/) | D1/D2 probes, AG6 patcher, AG7 hotfix scripts, legacy validator |
| [`docs/`](docs/) | curated technical documentation |
| [`research/reports/`](research/reports/) | original development reports, sanitized |
| [`third_party/lvgl`](third_party/) | LVGL v8.0.2 (submodule) |
| [`assets/`](assets/) | simulator screenshots |

## Contributing

Issues, documentation, firmware analysis and fixes are welcome — see
[CONTRIBUTING.md](CONTRIBUTING.md) and the
[issues](https://github.com/victormrreis/yp3-nova-os/issues). The best
starting points are listed in [docs/CURRENT_STATUS.md](docs/CURRENT_STATUS.md).
Reviews may be slow: the project is on hold, not abandoned.

## Licence

Code: [MIT](LICENSE). Documentation and screenshots: [CC BY 4.0](LICENSE-DOCS).
Third-party components: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Provenance of every class of material:
[docs/PROVENANCE_AND_LICENSING.md](docs/PROVENANCE_AND_LICENSING.md).
This project is not affiliated with Smartlink or any device vendor.

## Acknowledgements

* [`smartlink_flash`](https://github.com/ilyakurdyukov/smartlink_flash) by
  Ilya Kurdyukov — the public documentation of the SL6801 USB commands and
  image formats that made the first read-only dump possible.
* [LVGL](https://lvgl.io) and the Montserrat font authors.

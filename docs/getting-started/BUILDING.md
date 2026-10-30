# Building and testing

Host tools never talk to the player. Building a payload needs no proprietary
input; building an installable package needs a dump of **your own** player.

## Requirements

| Tool | Version used | Needed for |
|---|---|---|
| Git (with submodules) | any recent | `third_party/lvgl` (LVGL v8.0.2, MIT) |
| Python | 3.11+ (developed on 3.14) | build scripts, tests, packaging |
| Arm GNU Toolchain `arm-none-eabi-gcc` | **14.2.Rel1** | device payload |
| GCC for the host | MinGW-w64 GCC (WinLibs) on Windows; any GCC/Clang on Linux | host tests, simulator |
| `mingw32-make` | — | Windows simulator |
| `capstone`, `numpy` (pip) | — | only `tools/analysis/` |

Development happened on **Windows 11** with the toolchains above on `PATH`.
CI runs the payload build and host tests on Ubuntu.

```text
git clone --recurse-submodules https://github.com/victormrreis/yp3-nova-os.git
cd yp3-nova-os
```

(Already cloned? `git submodule update --init`.)

## 1. Host tests (no device, no firmware)

```text
python tests/run_host_tests.py
```

Generates a fictional 36-track DBROOT (`tests/make_fixture_dbroot.py`), then
builds and runs: `dbroot`, `lib`, `shuffle`, `search`, `stream`, `player`,
`avrcp`, and `keypad` (keypad translation + end-to-end navigation of all
screens, linked against LVGL). Expected output ends with `ALL OK`.

To run the DBROOT tests against your own card's database instead:
`python tests/run_host_tests.py --dbroot X:\DBROOT` (expect the fixture-specific
count assertions to fail; the structural checks still apply).

## 2. Device payload (no proprietary input)

```text
python tools/host/build_firmware.py
```

Produces `build/fw/nova_fw.elf`, `.map`, `.bin` and `gate.bin`, and checks
that `nova_entry` is linked at `0x00DA4000` and that `gate.s` assembles to the
bytes the patcher embeds. With Arm GNU Toolchain 14.2.Rel1 the payload is
byte-identical to the AG7 "Hotfix Final v2" artifact:

```text
nova_fw.bin 250276 B  crc16=0x6C26  sha256=225f0e6361ba821de6feedd04c63af6e3ea798f2f6c70006c6e30595914ad555
```

A different compiler version will most likely give a different (not
necessarily broken) binary.

## 3. Installable candidate (needs your own dump — stays local)

```text
python tools/host/verify_stock.py my_dump/flash_run1.bin
python tools/host/build_firmware.py --stock my_dump/flash_run1.bin
```

Writes `build/fw/flash_candidate.bin` and `build/fw/update.up`. From the stock
image the project used, this reproduces the AG7 Final v2 package
(`update.up` SHA-256 `c0770069…a070`). These files contain proprietary
firmware and your device's data: `build/` is git-ignored; keep it that way.

**Installing is out of scope for the scripts.** Read [SECURITY.md](../../SECURITY.md)
and [recovery](../recovery/RECOVERY.md) first.

## 4. Windows simulator

```text
python tools/host/make_demo_data.py            # fictional library in build/demo_data
mingw32-make -C sim
"build/sim/NOVA OS.exe" --dbroot build/demo_data/DBROOT_FULL
```

Keys: arrows navigate, Enter = confirm, Esc = back, hold Enter = options,
F2 = theme, F12 = screenshot. `--script "wait:300 enter shot:name …"`
automates input (used to produce [`assets/screenshots/simulator/`](../../assets/screenshots/simulator/)).
The simulator stubs every stock service (audio is simulated or uses Windows
playback for local files; Bluetooth shows fictional devices). It shows how the
UI is meant to behave; it says nothing about the device.

## Layout of the build

| Path | Content |
|---|---|
| `build/fw/` | payload, map, optional local candidate |
| `build/host_tests/` | test binaries, fixture DBROOT, host LVGL library |
| `build/sim/` | simulator objects and executable |
| `build/demo_data/` | fictional demo DBROOT |

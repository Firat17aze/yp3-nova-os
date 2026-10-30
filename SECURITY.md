# Security and device safety

## This is experimental firmware research

* Installing anything from this project **modifies the firmware of your
  player**. A mistake, a bug or a power cut can leave it unusable ("bricked").
* **No method of recovering a player that no longer boots has been proven**
  on this hardware ([recovery](docs/recovery/RECOVERY.md)).
* **Back up first**: the microSD card, and two matching read-only dumps of the
  SPI flash. Keep them private.
* **Offline checks do not guarantee anything on hardware.** Every past
  candidate passed its offline validation and its reports declared it ready;
  every one of them failed on the device in a way nobody predicted
  ([history](docs/history/DEVELOPMENT_HISTORY.md)).
* **A reboot into the stock Home screen does not mean the stock firmware was
  restored.** The NOVA image stays in flash and runs again when "Gravador" is
  selected, until a restore image is written.
* All stock addresses are for firmware **YP3 2.0.43**. On any other version
  the patch will call random code. `tools/host/verify_stock.py` checks this.
* Nothing in this repository is "safe" or "tested" in the sense a user would
  expect from a release. There are no releases.

## READ-ONLY vs FLASH / ERASE / WRITE

| Category | In this repository | Location |
|---|---|---|
| Offline (no device) | Build, patch, package, verify, analyse | `tools/host/`, `tools/analysis/` |
| READ-ONLY device access | Enumerate, READID, READ, on-device CRC | `tools/device-readonly/` |
| FLASH / ERASE / WRITE | **None.** Installing has always been a manual step by the device owner with the vendor's own update mechanism | — |

Read-only tools default to safe behaviour (`--dry-run` available; output
files are never overwritten). If you contribute a tool that writes to a
device, put it in its own directory, require an explicit opt-in flag, and
document how to recover from a failure **before** it is merged.

## Never publish

* Flash dumps, extracted partitions or packages built from stock firmware
  (proprietary; also contain your device's `PSMP` with settings and Bluetooth
  pairing records).
* Your card's `DBROOT` database or music file listings.
* USB serial numbers, Bluetooth addresses, local paths with your user name.

Issue templates ask for these to be redacted. Maintainers will remove such
material from issues and PRs.

## Reporting a security problem

This project has no network-facing code. If you find something that could
harm users — for example a tool that can write to a device without the user
asking, or committed data that should not be public — please open a
[private security advisory](../../security/advisories/new) on GitHub instead
of a public issue. There is no guaranteed response time; the project is on
hold.

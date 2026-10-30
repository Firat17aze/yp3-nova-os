# Changelog

There are no releases. This file records the published state and the
attempts that led to it; details in
[docs/history/DEVELOPMENT_HISTORY.md](docs/history/DEVELOPMENT_HISTORY.md).

## Public repository (2026-10-29)

* First public version. Sources are the AG7 "Hotfix Final v2" sources,
  reorganised (`src/fw/` → `src/platform/sl6801/`) without functional change:
  the payload still builds byte-identical (`nova_fw.bin` SHA-256 `225f0e63…d555`).
* LVGL v8.0.2 as a git submodule instead of a vendored copy.
* `tools/host/build_firmware.py` (portable build; the stock image is an
  optional local input), `tools/host/verify_stock.py` (new).
* Host tests run on a fictional fixture database instead of a private copy
  of the device's music database; `tests/run_host_tests.py` added.
* `tools/host/mkupdate.py` now writes the documented header (zero padding,
  bytes `55 AA`).
* Read-only flash reader no longer embeds a device serial number.
* Simulator screenshots regenerated from the current sources with fictional
  data.
* Documentation written; historical reports curated and sanitized.

## Development attempts (not released)

| Attempt | Physical result |
|---|---|
| AG7 Hotfix Final v2 | not tested |
| AG7 Hotfix | NOVA frame static on "Músicas", keys dead, reset ~5 s |
| AG7 | first NOVA frame, black stripes, keys dead, reset |
| D2 probe | permanent red screen |
| D1 probe | solid blue screen |
| AG6 | "Gravador" opens nothing |
| AG5 | stock recorder opens; hook not on the normal path |
| AG4 | stock recorder freezes, reset ~10 s |
| AG3 | stock recorder opens; hook on the wrong page |

# Reverse-engineering methodology

This page explains *how* the findings in `docs/` were obtained, so they can be
re-checked. No stock firmware is distributed: every step starts from a dump of
your own player.

## 1. Get a trustworthy image

1. Read-only dump, twice, compare hashes, compare the on-device CRC16 per
   64 KiB block ([diagnostics](../diagnostics/DIAGNOSTICS.md)).
2. `python tools/host/verify_stock.py dump.bin` to confirm it is the same
   stock build (YP3 2.0.43).
3. `py -I tools/host/fw_triage.py dump.bin out/` — validates the `HLKJ`
   header and partition table (layout as documented by `smartlink_flash`'s
   `fwhelper`), checks CRC16s and writes per-partition files, an entropy map
   and a string inventory. **The output contains proprietary code; keep it
   local.**

## 2. Find the address space

* XIP base: `tools/analysis/find_xip_base.py` / `find_xip_base2.py` score
  candidate bases by how many 32-bit words point at plausible code/strings.
  `0x00C00000` won by an order of magnitude (616 code / 369 string hits vs
  56 / 38 for the runner-up).
* RAM overlays: `find_ram_overlays.py` matches pointer and prologue
  histograms to find code copied into RAM (`0x0080C000` overlay).
* `slmap.py` holds the resulting flash↔VA maps used by the other helpers.

## 3. Navigate the code

* `disasm_at.py <flash> <off> <va> [n]` — Capstone Thumb/M-class disassembly.
* `disasm_lit.py`, `find_lit_users.py` — resolve literal-pool loads; find
  every function that loads a given constant or string address.
* `strref.py` — string → referencing instructions; the stock firmware has many
  `printf` strings (`"-page24 …"`, `"-task %d is dead"`), which were the main
  way to name functions.
* `callers.py` — callers of an address (`bl`/`b.w` scan).
* `find_page_table.py`, `find_page_fns.py` — locate the page dispatcher jump
  table and per-page `init`/`process` functions.
* `subsys.py` — group functions by subsystem from string prefixes.
* `dbroot_probe.py` — explore `DBROOT` database files.

A Ghidra headless project was also used early on for function boundaries;
Ghidra itself and its project files are not part of this repository.

## 4. Turn a reading into evidence

* Prefer **byte comparisons and readbacks** over narrative. The most reliable
  facts in this project came from: read-only readbacks after each install
  (AG5, AG6), reproducible builds, and the few physical observations.
* Check **reachability**: AG5 hooked a branch that does call `switch_page(1,
  24)` but is only reached from an error dialog.
* When a hypothesis explains a failure, ask what *else* would produce the same
  symptom (see [CURRENT_STATUS.md](../CURRENT_STATUS.md)).
* Label every claim ([EVIDENCE_LEVELS.md](../EVIDENCE_LEVELS.md)).

## 5. Publishing findings

Describe addresses, structures and behaviour in your own words; short
instruction excerpts are fine when they are needed to make a point. Do not
commit dumps, extracted partitions, bulk disassembly listings, or anything
from the vendor's tools.

Python requirements for `tools/analysis`: see
[`tools/requirements.txt`](../../tools/requirements.txt) (`capstone`, `numpy`).

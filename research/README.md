# Research archive

`reports/` holds a curated selection (66 files) of the reports written during
development, in their original language (mostly Portuguese, some English).
They are kept as historical evidence, not as documentation.

**Read them with care:**

* Most were produced by AI coding assistants, each in its own workspace and
  with its own conventions. Many state conclusions as `PROVEN`, "irrefutable"
  or "READY FOR PHYSICAL VALIDATION" that were never observed on hardware,
  and several were contradicted by the next physical test. The curated
  [`docs/`](../docs/) re-label those claims with the
  [evidence levels](../docs/EVIDENCE_LEVELS.md).
* They refer to files and workspaces that are **not** in this repository
  (dumps, candidate images, private workspaces). The
  [inventory](../docs/INVENTORY.md) explains what each workspace was.
* **Sanitization applied:** local paths replaced by `<workspace>/` or
  `<home>/`, the user name by `<user>`, the device's USB serial by
  `<usb-serial-redacted>`, hashes of private full-chip dumps by
  `<sha256 of private full-chip dump>`, host-PC peripheral details and
  personal device names removed. Hashes of build artifacts (candidates,
  packages, payloads) are kept because they identify builds, not devices.
  Nothing else was edited.

| Folder | Phase | Highlights |
|---|---|---|
| `01_baseline_rev_eng/` | Oct 22–23: identification, dumps, first integration | `FIRMWARE_MAP`, `HARDWARE_IDENTIFICATION`, `DUMP_METHOD_EVALUATION`, `NOVA_FIRMWARE_INTEGRATION` (many stock addresses), recovery plans |
| `02_ag2_integration/` | AG2: 17 audit findings integrated; keypad layer | `RELATORIO_TECLADO_SL6801` (keypad drivers and state machine), Gate A-01 report, memory map |
| `03_independent_audits/` | Thematic audits | A-08 (concurrency/LVGL lifecycle), C-01 (update/recovery risk), memory, power, data integrity, UX navigation map |
| `04_ag3_install/` | AG3 install and the "final barrier" review | install record, A-08 bootstrap proof, trailer contract, recovery limits, PSMP provenance |
| `05_ag4/` | AG3/AG4 physical failures | why page 10 was wrong, page-24 dispatch, `update.up` format and the vendor PC tool's behaviour, OpenPod comparison |
| `06_ag5/` | AG5 failure | dirty-DB dialog finding, physical readbacks, USB debug capabilities |
| `07_ag6_d1_d2/` | AG6 failure and probe design | field failure analysis; probe sources and notes are in [`experiments/`](../experiments/) |
| `08_ag7/` | AG7 Final v2 (untested) | architecture (ViewTask loop, watchdog, keypad, DMA), implementation, test results, verdict |

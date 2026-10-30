# Provenance and licensing

This project reverse-engineers proprietary firmware. Owning the player does
not grant the right to redistribute its firmware, so the repository was
assembled by classifying every candidate file before publication.

## Licences in this repository

| Material | Licence |
|---|---|
| Original NOVA source code, build/test scripts, host tools (`src/`, `tests/`, `tools/`, `sim/`, `experiments/`) | MIT — [LICENSE](../LICENSE) |
| Original documentation and reports (`docs/`, `research/`, `*.md`) and simulator screenshots (`assets/`) | CC BY 4.0 — [LICENSE-DOCS](../LICENSE-DOCS) |
| LVGL v8.0.2 (`third_party/lvgl`, git submodule, unmodified) | MIT, © LVGL contributors — see the submodule's `LICENCE.txt` |
| Bitmap fonts `src/ui/fonts/nova_font_*.c` | Rasterised from **Montserrat Medium** (SIL Open Font License 1.1, © The Montserrat Project Authors) with `tools/host/mkfont_gdi.c`; see [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) |

## Classification

| Class | Examples | Published? |
|---|---|---|
| Original code written for NOVA | `src/`, `port.c`, `gate.s`, linker script, probes D1/D2, build/patch/package scripts, read-only USB tools, analysis helpers | **Yes** |
| Third-party code, permissive licence | LVGL v8.0.2 | **As a submodule** pointing at upstream (identical to the copy used during development, verified by `diff`) |
| Third-party design or font data | Montserrat (OFL) rasterisations | **Yes**, with notice |
| Third-party projects used as references | [`ilyakurdyukov/smartlink_flash`](https://github.com/ilyakurdyukov/smartlink_flash) (USB protocol, `update.up`/`HLKJ` formats) | **No code copied**; linked and credited. The read-only tool is an independent implementation of the documented commands over Windows SCSI pass-through |
| Stock firmware | flash dumps, extracted partitions (`FIRM`, `TONE`, bootloader), `update.up` / candidate images that embed them | **No** |
| Physical flash dumps and readbacks | dumps taken before/after each test | **No** (also contain device-specific `PSMP` data) |
| Binaries derived from stock firmware | AG3–AG7 candidates, D1/D2 images, restore packages | **No** — rebuild locally from your own dump |
| Vendor tools | the vendor PC flashloader and its extracted files | **No**. Only its observable behaviour is described |
| Other community firmware | "OpenPod" `update.up` used for comparison in AG4 | **No**. Mentioned by name only |
| Bulk disassembly listings of stock code | `temp_*.asm` dumps, Ghidra project | **No**. Docs keep addresses and short excerpts needed for interoperability |
| Reverse-engineering findings, maps, diagrams written by the project | `docs/`, `research/reports/` | **Yes** (sanitized) |
| Personal data | the music library database copy, card backups, USB serial, Bluetooth pairing data, host PC details, local paths | **No** |
| Third-party tools installed during work | Ghidra, toolchains | **No** (download them from their publishers) |

## Dependencies you must supply yourself

* A stock flash dump of **your own** SL6801 player with firmware YP3 2.0.43,
  for anything beyond the payload build (`verify_stock.py` checks it).
* The Arm GNU Toolchain and a host GCC.
* Whatever update mechanism you choose to use. None is provided.

## Authorship

Development was done by the repository owner with heavy use of AI coding
assistants (several vendors), each working in an isolated workspace. The
reports in `research/reports/` keep their original wording, which explains
their uneven style and their tendency to over-claim certainty — see
[EVIDENCE_LEVELS.md](EVIDENCE_LEVELS.md).

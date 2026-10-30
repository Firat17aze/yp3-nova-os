# Third-party notices

## LVGL v8.0.2

* Location: `third_party/lvgl` (git submodule → https://github.com/lvgl/lvgl,
  tag `v8.0.2`, commit `2e942060f077de19667ec200afcfd2b32352064b`), unmodified.
* Licence: MIT. Copyright (c) 2020 LVGL LLC. The full text is in
  `third_party/lvgl/LICENCE.txt` once the submodule is checked out.
* Linked into the NOVA payload, the simulator and the keypad host test.
* NOVA's fonts fall back to LVGL's built-in symbol glyphs (derived from
  Font Awesome, as shipped and licensed within LVGL).

## Montserrat font

* Used for: `src/ui/fonts/nova_font_10.c`, `_12.c`, `_14.c`, `_20.c`
  (4-bpp bitmap rasterisations of Montserrat Medium, Latin-1, produced with
  `tools/host/mkfont_gdi.c`).
* Licence: SIL Open Font License, Version 1.1.
  Copyright 2011 The Montserrat Project Authors
  (https://github.com/JulietaUla/Montserrat).
* Full licence text: https://openfontlicense.org/open-font-license-official-text/
* The generated files are bitmap data derived from the font and are
  distributed under the same OFL 1.1 terms; the name "Montserrat" is not
  used for the derived files. The font file itself is not included.

## References (no code included)

* `smartlink_flash` by Ilya Kurdyukov — https://github.com/ilyakurdyukov/smartlink_flash.
  Its documentation of the SL6801 USB vendor commands, the `HLKJ` header and
  the `update.up` format was the starting point for this project. No code
  from it is included; the read-only tool here is an independent
  implementation using Windows SCSI pass-through.
* Capstone (disassembler) and Ghidra were used as tools; neither is included.

## Trademarks

Smartlink, Puya, Sitronix, GalaxyCore and other names are trademarks of their
owners and are used only to identify hardware. This project is not affiliated
with or endorsed by any of them.

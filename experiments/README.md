# Experiments and historical code

Nothing here is maintained. It is kept so that each physical test in the
[history](../docs/history/DEVELOPMENT_HISTORY.md) can be traced to the code
that produced it. Scripts that once pointed at private workspaces now read
an environment variable or a command-line argument instead; some will not
run without the private files they were written against.

| Folder | Kind | What it is | Hardware result |
|---|---|---|---|
| [`d1_lcd_probe/`](d1_lcd_probe/) | diagnostic probe | 152-byte payload: fill the LCD with one colour from the hook context and return | solid blue (`PROVEN_PHYSICAL`) |
| [`d2_timer_probe/`](d2_timer_probe/) | diagnostic probe | 216-byte payload: paint a marker, register a 20 ms stock LVGL timer whose callback paints green | permanent red, never green (`PROVEN_PHYSICAL`; unexplained) |
| [`ag6_page24_init_hook/`](ag6_page24_init_hook/) | historical tool | AG6 patcher (`bl page24_init` hook) and the xref search that found the site; D1/D2 were built with it | AG6: nothing opened |
| [`ag7_hotfix_scripts/`](ag7_hotfix_scripts/) | historical record | the exact textual patches that turned AG7 into "AG7 Hotfix" (`apply_hotfix_port.py`) and then into "Hotfix Final v2" (`apply_ag7_hotfix_v2.py`, already applied in `src/`) | Hotfix: static frame, reset ~5 s; Final v2: untested |
| [`ag3_legacy_tools/`](ag3_legacy_tools/) | discarded tool | `validate_image.py` for the AG3 layout (page-10 hook). Its checks no longer match AG7 | — |

The probes are the most reusable pieces: they are the smallest known-good
way to run code from the hook and to draw on the panel. A keypad-logging
probe in the same style is the first item of the
[roadmap](../ROADMAP.md).

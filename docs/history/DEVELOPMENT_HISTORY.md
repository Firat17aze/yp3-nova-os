# Development history

All dates are 2026. Each attempt was built **offline**; the device owner then
installed it by hand. The agents that built the candidates never wrote to the
device. Original reports (Portuguese/English, sanitized) are linked per step
from [`research/reports/`](../../research/reports/).

Failures are kept on purpose: most of the knowledge in this project came from
builds that did not work.

```mermaid
timeline
    title Physical tests on the SL6801 player
    Oct 22-23 : Read-only flash dumps : Reverse-engineering baseline : Simulator + host tests (no install)
    Oct 24 : AG3 - hook on page 10 : AG4 - hook on page-24 event stub : AG5 - hook in dirty-DB dialog : AG6 - hook on bl page24_init
    Oct 24-25 : D1 - solid-colour LCD probe : D2 - timer probe : AG7 - first NOVA pixels : AG7 Hotfix - static frame, reset ~5 s
    (untested) : AG7 Hotfix Final v2
```

## Phase 0 — Identification and read-only dumps (Oct 22–23)

* **Objective.** Identify the chip and get a trustworthy copy of the firmware
  without risking the device.
* **Changes.** None on the device. A read-only USB tool was written
  ([`tools/device-readonly/sl_flash_read.py`](../../tools/device-readonly/sl_flash_read.py))
  that only knows the READID / READ / CRC vendor commands documented by
  [`ilyakurdyukov/smartlink_flash`](https://github.com/ilyakurdyukov/smartlink_flash),
  sent through Windows' own USB mass-storage driver.
* **Result.** Puya SPI NOR, ID `85 14`, 2 MiB. Two full reads per session,
  identical hashes, matching the on-device CRC16 per 64 KiB block
  (`PROVEN_PHYSICAL`).
* **Learning.** The flash can be read without swapping drivers. Writing back is
  a different matter: no independent write path was ever proven (see
  [recovery](../recovery/RECOVERY.md)).
* Reports: [`01_baseline_rev_eng/`](../../research/reports/01_baseline_rev_eng/).

## Phase 1 — Baseline NOVA and AG2 integration (Oct 22–23, no install)

* **Objective.** Build a complete LVGL music-player UI ("NOVA") that runs on
  the stock firmware's services: FatFs, the stock DBROOT music database, the
  stock media task, Bluetooth.
* **Changes.** UI (`src/ui`), library/search/shuffle (`src/app`, `src/core`),
  device port (`port.c`) calling stock functions found by disassembly, a
  Windows simulator, host unit tests. A "Gate" (integrity check before
  jumping into the payload) and a patcher.
* **Hypothesis.** Hooking a page handler that is only reached from the menu
  keeps boot and the SD-update menu stock, so a broken NOVA cannot brick the
  device.
* **Offline result.** Host tests and simulator pass; static image validation
  passes. Several independent audits (A-08 concurrency, C-01 recovery, memory,
  power, data integrity) flagged risks; see
  [`03_independent_audits/`](../../research/reports/03_independent_audits/).
* **Physical result.** None (not installed).
* **Learning.** The original target "page 10 is the recorder" came from the
  string `"-page10 record malloc fail"` — a misreading (see AG3).

## AG3 — hook on the page-10 dispatch stub

* **Objective.** First install. Enter NOVA from "Gravador".
* **Changes.** `bl page10_process` stub at `0x00D0F0E6` redirected to the Gate;
  plus one linker fix (`sl_lv_timer_del` pointed at `_lv_timer_core_init`).
* **Hypothesis.** Page 10 is the voice recorder.
* **Offline result.** Static validation passed (41 checks).
* **Physical result** (`PROVEN_PHYSICAL`). Update accepted. Selecting
  "Gravador" opened the **stock recorder**, which worked normally. NOVA never
  appeared. No brick.
* **Failure.** Hook on the wrong page.
* **Learning** (`PROVEN_BINARY`). "Gravador" calls `switch_page(1, 24)`; the
  recorder is **page 24** (`page24_process` `0x00D04110`). In
  `"-page10 record malloc fail"`, *record* means a DBROOT database record
  (Now Playing), not audio recording. → `DISPROVEN`: "page 10 is the recorder".
* **Next direction.** Hook page 24.
* Reports: [`04_ag3_install/`](../../research/reports/04_ag3_install/),
  [`05_ag4/NOVA_FAILURE_ROOT_CAUSE.md`](../../research/reports/05_ag4/NOVA_FAILURE_ROOT_CAUSE.md).

## AG4 — hook on the page-24 event stub

* **Objective.** Intercept page 24.
* **Changes.** Hook moved to the page-24 dispatch stub `0x00D0F134`.
* **Hypothesis.** The stub runs when page 24 is entered.
* **Physical result** (`PROVEN_PHYSICAL`). The **stock recorder UI appeared**,
  then **froze**: keys did nothing. About **10 seconds** later the player
  **rebooted** into stock Home. No brick.
* **Analysis** (mix of `PROVEN_BINARY` and `SUPPORTED_INFERENCE`).
  * The stub only dispatches *events* to an already-built page; the stock
    recorder screen is drawn earlier by `page24_init` inside `switch_page`.
  * NOVA's `start()` paused the stock display **and keypad** timers, so the
    stock recorder could not react either.
  * `pump()` had a guard `if (*(uint8_t*)0x0081BC30 != 1) return;`. The AG4
    analysis calls that byte the start of the **volume table** and concludes
    the guard aborted every `pump` call. The keypad analysis, however, reads
    the same byte as an "device active" flag tested by the stock key filter.
    The structure at `0x0081BC30` holds volume levels at +44/+48/+56 and a
    keylock byte at +2, so it is probably a general settings/state block; what
    byte 0 means at runtime is `UNVERIFIED`. The guard was removed anyway.
  * The LVGL heap had been placed over the stock draw buffers while the stock
    UI was still drawing into them.
  * Reset: interpreted as a watchdog; never confirmed.
* **Next direction.** Intercept *before* the stock page is built.
* Reports: [`05_ag4/`](../../research/reports/05_ag4/).

## AG5 — hook in a Home callback that turned out to be an error dialog

* **Objective.** Intercept the Home → recorder transition.
* **Changes.** Hook at `0x00D00DCE`, a `b.w switch_page` with page 24.
* **Hypothesis.** `0x00D00DA0..0x00D00DCE` is the Home click handler for
  "Gravador".
* **Physical result** (`PROVEN_PHYSICAL`). Stock recorder opened normally;
  NOVA never ran. A read-only readback confirmed the chip held exactly the AG5
  image in the whole executable region.
* **Failure** (`PROVEN_BINARY`). That routine is the confirm callback of the
  *"recorder db is dirty"* dialog, only reached when the recorder database is
  corrupt. The normal click path goes through `page1_process` and a different
  branch to `switch_page(1, 24)`.
* **Learning.** Verify reachability, not only "calls the right function".
* **Next direction.** Hook the call that every path shares: `bl page24_init`
  inside `switch_page`.
* Reports: [`06_ag5/`](../../research/reports/06_ag5/).

## AG6 — hook on `bl page24_init` inside `switch_page`

* **Objective.** Replace the page-24 constructor call.
* **Changes.** `0x00D0DD34`: `bl page24_init` → `bl Gate`; Gate fallback =
  `page24_init`.
* **Physical result** (`PROVEN_PHYSICAL`). Selecting "Gravador" showed
  **nothing new**: neither the stock recorder nor NOVA. Readback confirmed the
  image; the Gate's CRC/trailer matched the bytes on the chip
  (`PROVEN_BINARY`), so the Gate should take the success path.
* **Analysis** (`SUPPORTED_INFERENCE`). The NOVA entry was still written as a
  *per-dispatch* page handler with a "return early, the next call will retry"
  guard. Called once as a constructor, an early return means NOVA never
  starts, and the stock page is never built either.
* **Learning.** Three causes were possible: Gate, NOVA bootstrap, or
  rendering/context. A minimal probe was designed to separate them.
* Reports: [`07_ag6_d1_d2/AG6_FIELD_FAILURE_ANALYSIS.md`](../../research/reports/07_ag6_d1_d2/AG6_FIELD_FAILURE_ANALYSIS.md).

## D1 — solid-colour LCD probe

* **Objective.** Is the Gate's success path taken, and can that context write
  to the LCD?
* **Changes.** Same image as AG6 but the payload is a 152-byte stub that fills
  the screen with `0xF800` through the stock LCD driver and returns.
  Source: [`experiments/d1_lcd_probe/`](../../experiments/d1_lcd_probe/).
* **Physical result** (`PROVEN_PHYSICAL`). **Solid blue screen.** First custom
  pixels ever observed on the device.
* **Learning.** Hook, Gate success path and the stock LCD write all work from
  PreTask. The colour (`0xF800` is red in RGB565) suggested a BGR panel or
  byte-swapped transfer — but see D2.

## D2 — timer scheduling probe

* **Objective.** Does a timer registered in the stock LVGL timer list
  (`lv_timer_create` `0x00D59020`) run on ViewTask?
* **Changes.** Paint `0xF800` ("blue" after D1), register a 20 ms timer whose
  callback pauses itself and paints `0x07E0` (green in both RGB and BGR).
  Source: [`experiments/d2_timer_probe/`](../../experiments/d2_timer_probe/).
* **Physical result** (`PROVEN_PHYSICAL`, user report). **Permanent red
  screen.** No green.
* **Open questions** (`UNVERIFIED`). D1 and D2 used the same colour value and
  the same driver flag, yet were reported as different colours. Either the
  colour pipeline is not deterministic in this context, the second write
  happened through a different path, or the observations were swapped. The
  absence of green says either the timer never ran, or it ran and its write
  did not reach the panel; the probe could not distinguish these.
* **Learning.** Colour order is not settled; "timer runs on ViewTask" was not
  demonstrated.

## AG7 — first NOVA interface on hardware

* **Objective.** Fully integrated NOVA entered from the `bl page24_init` hook,
  with start-up moved to ViewTask.
* **Changes** (see [architecture](../architecture/ARCHITECTURE.md)).
  `nova_entry` runs on PreTask, calls the real `page24_init`, pauses the stock
  refresh, registers `pump` (20 ms) in the stock timer list and returns;
  `pump` on ViewTask initialises LVGL, registers display and keypad, builds
  the UI and calls `lv_refr_now()`.
* **Physical result** (`PROVEN_PHYSICAL`). **NOVA's "Músicas" screen
  appeared**, with **black horizontal stripes**. Keys produced no visible
  response. The player **rebooted spontaneously**.
* **Analysis** (`SUPPORTED_INFERENCE`). Stripes: `flush_cb` reported "ready"
  immediately, so LVGL could overwrite the buffer while SPI DMA was still
  sending it.
* **Learning.** The whole chain hook → Gate → NOVA → LVGL → stock LCD driver
  works at least once.

## AG7 Hotfix — static frame, reset after ~5 s (last physical test)

* **Changes** ([`apply_hotfix_port.py`](../../experiments/ag7_hotfix_scripts/apply_hotfix_port.py)).
  `flush_cb` waits (bounded) on the LCD DMA busy byte `0x0081D46A`; `start()`
  clears the key mailbox and forces the first refresh; `pump()` forces every
  watchdog alive bit (`0x0081D124 |= 0xFF`); `nova_entry` writes the page
  state bytes by hand.
* **Physical result** (`PROVEN_PHYSICAL`). NOVA appeared on "Músicas"; **no
  stripes**; screen **static**; **no key response**; **reboot after about five
  seconds**; back to stock Home.
* **Learning.** The stripes fix is consistent with the DMA theory (one run).
  Everything after the first frame is still unknown. See
  [CURRENT_STATUS.md](../CURRENT_STATUS.md) for the competing hypotheses.

## AG7 Hotfix Final v2 — built, not tested

Described in [CURRENT_STATUS.md](../CURRENT_STATUS.md). This is the code in
`src/`. Its reports ([`08_ag7/`](../../research/reports/08_ag7/)) declare it
ready; nobody has installed it.

## Hypotheses discarded along the way

| Hypothesis | Status | Why |
|---|---|---|
| Page 10 is the voice recorder | `DISPROVEN` | AG3 hardware test + `switch_page(1, 24)` disassembly |
| The page-24 event stub runs before the page is drawn | `DISPROVEN` | AG4 showed the stock recorder first |
| `0x00D00DCE` is on the normal "Gravador" click path | `DISPROVEN` | AG5 readback + `page1_process` disassembly |
| `0x0081BC30` byte 0 is a power-state flag | Contested (`UNVERIFIED`) | AG4 report: start of the volume table; keypad report: "device active" flag in the stock key filter |
| The LCD is 240×320 ST7789S | `DISPROVEN` for the app panel | That init lives in the bootloader; the main firmware registers a 128×160 display and initialises a GC9106-class controller (see [display](../display/DISPLAY_PIPELINE.md)) |

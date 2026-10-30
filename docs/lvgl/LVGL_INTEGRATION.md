# LVGL integration

## Two LVGL instances

| | Stock | NOVA |
|---|---|---|
| Version | LVGL 8.x compiled into `FIRM` (exact minor version not pinned; structure offsets match 8.0–8.1) | **LVGL v8.0.2** from `third_party/lvgl` (commit `2e94206`) |
| Globals | stock RAM | NOVA `.data/.bss` in `0x0086B000`–`0x00870000` |
| Heap | stock | 20,472 B at `0x0081E880`, **the stock draw buffers** (valid only while the stock refresh timer is paused) |
| Driven by | stock `lv_timer_handler` on ViewTask | NOVA `lv_timer_handler`, called from `pump`, which is itself a stock timer |
| Display | stock `lv_disp_t` at `*0x0081D198` | own `lv_disp_drv_t`, 128×160, one buffer of 128×20 px |
| Input | stock keypad indev `0x0081CDF8` | own keypad indev reading the stock mailbox via stock `read_cb` |

The two instances never share objects. They share **the display hardware**
and **ViewTask**. Only `pump` enters NOVA's LVGL, so NOVA's LVGL is always
called from one task (`SUPPORTED_INFERENCE`: assumes the stock code never
calls `pump` re-entrantly; `pump` also has its own re-entry guard).

## Initialisation (`start()` in `port.c`, runs once per entry on ViewTask)

1. Clear the stock key mailbox pending flag (`0x00823D7C`).
2. Pause the stock display refresh timer (`lv_timer_t.paused`, offset +20).
3. Enable the DWT cycle counter (tick source).
4. `lv_init()`, draw buffer, display driver (`flush_cb`), keypad driver.
5. Open the music library (`DBROOT\db_audio.db`), allocate indexes from the
   ROM heap after a free-space check; fall back to an empty library.
6. `nova_ui_init()` and `lv_refr_now()` to force the first frame.

`crt_init()` copies `.data` and zeroes `.bss` before step 1 on every entry, so
each entry gets a fresh LVGL.

## Tick

`lv_tick_inc()` is fed from the DWT cycle counter (`0xE0001004`) assuming
**192 MHz** (`UNVERIFIED`; a wrong value only changes animation speed and
timeouts).

## Colour format

* `LV_COLOR_DEPTH 16`, `LV_COLOR_16_SWAP 1` on the device; the stock driver
  is told (`req.flag = 1`) not to swap again.
* Host builds use `-DLV_COLOR_16_SWAP=0`.
* Whether this produces correct colours on the panel was **not checked**: the
  only on-device NOVA frames were described by layout ("Músicas", stripes),
  not by colour accuracy. The D1/D2 probes disagree with each other.

## Teardown

`nova_lifecycle_teardown()` flushes volume to NV, closes the library file,
frees heap blocks, marks the whole stock screen invalid, un-pauses the stock
refresh timer and calls stock `sl_page_back(24, 0, 0)`. **Never observed on
hardware.** NOVA's LVGL is not de-initialised; the next entry re-runs
`crt_init`.

## Known concurrency concerns

Recorded by the A-08 audits ([`research/reports/03_independent_audits/`](../../research/reports/03_independent_audits/)):

* The stock UI could still hold pointers into its draw buffers while NOVA uses
  them as heap — safe only if the stock refresh timer is paused **and** no
  stock code draws outside that timer.
* `pump` calls FatFs, the ROM heap and MediaTask queues from ViewTask; whether
  those are safe from that task is unproven.
* PreTask (`nova_entry`) and ViewTask (`pump`) both touch `st`; ordering relies
  on single-byte state writes and `dmb`.

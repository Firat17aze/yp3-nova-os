# Current development status

> **Development paused — community contributions welcome.**
> This page is the place to start if you want to pick the project up.
> Evidence labels are defined in [EVIDENCE_LEVELS.md](EVIDENCE_LEVELS.md).

## One-paragraph summary

NOVA OS can reach a **partial rendering of its interface on the real player**
(`PROVEN_PHYSICAL`), entered from the stock "Gravador" (voice recorder) menu
item. It does **not** yet offer working navigation: no physical key produced a
visible response, the screen stayed on the first frame ("Músicas"), and the
player **rebooted spontaneously about five seconds later**, coming back to the
stock Home screen. A follow-up build with a different theory of the failure
was produced and is byte-for-byte reproducible from this repository, but it
has **never been installed on hardware**.

## Last build tested on hardware

| Item | Value |
|---|---|
| Build | AG7 Hotfix (the second AG7 build) |
| SHA-256 recorded for it | `19c925732210dacd64f47517d091bda742c6d6ef0c7057d6f7b3cc68b77fec73` |
| Which artifact that hash identifies | Not recorded in the surviving report (it is quoted as "the previous AG7 Hotfix candidate"). The exact source of this build was overwritten in place by the next iteration; its textual changes are preserved in [`experiments/ag7_hotfix_scripts/apply_hotfix_port.py`](../experiments/ag7_hotfix_scripts/apply_hotfix_port.py). |
| How it was entered | Home → "Gravador" (page 24 of the stock UI) |
| Install path | Vendor update mechanism with an `update.up` package (see [firmware/UPDATE_UP_FORMAT.md](firmware/UPDATE_UP_FORMAT.md)) |

### What was observed (`PROVEN_PHYSICAL`, single run, user report)

1. Selecting "Gravador" on the stock Home screen showed the **NOVA interface**
   instead of the stock recorder.
2. The screen showed the **"Músicas" carousel page** (frame 0) and stayed static.
3. The black horizontal stripes seen with the first AG7 build were **no longer
   visible**.
4. **No key produced a visible response.** All physical keys were tried
   during the ~5 s window; which key was pressed when was not logged.
5. About **five seconds** after entry the player **rebooted on its own**.
6. After the reboot the player came back to the **stock Home** screen and kept
   working. A reboot into stock Home does **not** mean the stock firmware was
   restored: the NOVA image stays in flash and re-runs on the next "Gravador".

No serial console, debugger, or RAM readback was available. The `.noinit`
diagnostic ring buffer in `port.c` survives a warm reset in RAM, but **no tool
exists yet to read it out** (see [diagnostics](diagnostics/DIAGNOSTICS.md)).

## Build that exists but was never tested: AG7 "Hotfix Final v2"

This is the code in [`src/`](../src/). Building it with
[`tools/host/build_firmware.py`](../tools/host/build_firmware.py) reproduces the
original artifacts exactly (`PROVEN_BINARY`, checked during publication):

| Artifact | SHA-256 |
|---|---|
| `nova_fw.bin` (payload, 250,276 B, CRC16 `0x6C26`) | `225f0e6361ba821de6feedd04c63af6e3ea798f2f6c70006c6e30595914ad555` |
| `update.up` (needs your own stock dump to rebuild) | `c0770069dedd9c77fd7115e921f8bdf6270fe51630be79ae56e194e96977a070` |
| full 2 MiB candidate (needs your own stock dump) | `13264e1e24ea085d9e769bbe4a35445c80ea6d1b4142033283a82b1e6973fcd0` |

Changes relative to the tested hotfix (all `UNVERIFIED` on hardware):

| Change | Why it was made |
|---|---|
| Removed `*(uint32_t*)0x0081D124 \|= 0xFF` (forcing every watchdog "alive" bit) | Considered a mask over a real stall rather than a fix. |
| `pump()` keeps `*(uint8_t*)0x0081BC6C \|= 1` while NOVA is active | Theory: ViewTask only runs `lv_timer_handler` when this flag is set; otherwise it sleeps in `wfi` and stops feeding its watchdog slot. |
| `nova_entry()` sets that flag **before** calling stock `page24_init` | Theory: the page-24 IPC helpers drop their messages while the flag is 0, so PreTask never marks the page as "ready for keys" (`page_state[0x68] = 0x5A`). |
| Removed the manual writes `page_state[10] = 24`, `page_state[0x68] = 0x5A` | Let the stock handshake set them instead of faking them. |
| `flush_cb` no longer calls `lv_disp_flush_ready()` if the LCD DMA busy flag is still set after the timeout | Never hand a buffer back to LVGL while DMA may still read it. |
| `stock_gui_pause()` only pauses the stock display refresh timer, not the stock keypad timer | The stock key path should keep running. |
| 30-entry `.noinit` diagnostic ring buffer | Post-mortem data across warm resets (no reader yet). |

The reports written with this build call it "READY FOR PHYSICAL VALIDATION"
and mark every root cause `PROVEN`. **Treat that as `SUPPORTED_INFERENCE` at
best**: the same pattern ("root cause demonstrated, irrefutable") appears
before every earlier failed attempt.

## Open hypotheses (competing, none confirmed)

| Symptom | Hypotheses on record | Level |
|---|---|---|
| Static frame after entry | (a) ViewTask sleeps in `wfi` because the work flag at `0x0081BC6C` is not set, so stock `lv_timer_handler` — and NOVA's `pump` timer inside it — stops running. (b) `pump` runs but returns early (re-entry guard, state machine stuck in `PENDING_START`/`PARKED`). (c) A HardFault or lock-up inside NOVA's LVGL instance after the first flush. (d) The LCD DMA busy flag never clears, `flush_cb` never signals ready and LVGL stops refreshing. | `SUPPORTED_INFERENCE` for (a) from disassembly; (b)–(d) `UNVERIFIED`, not excluded |
| ~5 s reboot | (a) Software task monitor in MainTask declares ViewTask (task 3) dead and resets (`"-task %d is dead"` path). (b) Hardware watchdog from a lock-up/HardFault. (c) A deliberate reset path elsewhere. Note: the tested hotfix **already forced all alive bits to 0xFF** from `pump()` — if `pump` had kept running, (a) should not have fired, which is consistent with "pump stopped" but does not prove it. AG4 rebooted after ~10 s rather than ~5 s, so the timing is not a reliable fingerprint either. | `SUPPORTED_INFERENCE` (a); `UNVERIFIED` (b), (c) |
| Keys ignored | (a) Same stall as above: `keypad_read` is only polled from `pump`. (b) Stock key filter drops keys until `page_state[0x68] == 0x5A`, which the stock handshake never set. (c) The raw-code-to-key mapping is wrong (see [keypad](keypad/KEYPAD.md)). | `SUPPORTED_INFERENCE` (a), (b); `UNVERIFIED` (c) |
| Colour / byte order | `LV_COLOR_16_SWAP=1` plus driver flag `1` is the current choice. The D1 and D2 probes sent the **same** value (`0xF800`, same flag) and were reported as **blue** (D1) and **red** (D2). That contradiction is unresolved. | `UNVERIFIED` |

## Fixes not yet validated physically

Everything in the "Final v2" table above, plus every feature in
[`src/`](../src/) beyond the first frame: library browsing, playback through the
stock MediaTask, volume, Bluetooth screen, favourites, equalizer, software
clock. Those were exercised only in host unit tests and the Windows simulator.

## Known blockers (where to start)

Ordered by how much they unblock. Details and acceptance criteria are in
[ROADMAP.md](../ROADMAP.md) and the GitHub issues.

1. **ViewTask stability** — prove whether ViewTask keeps looping after NOVA's
   first frame (a GPIO/backlight toggle or an LCD corner pixel per `pump` tick
   would do).
2. **Watchdog and the real cause of the reset** — read the `.noinit` ring
   buffer after a reset, or find a way to log the stock `"-task %d is dead"`
   message (ROM `printf` output goes nowhere visible today).
3. **Physical keypad and the fifth key** — the player has five keys; the code
   knows four raw codes (`0x42`, `0x43`, `0x25`, `0x45`), none of them validated
   on hardware.
4. **Event processing** — confirm `sl_key_read` (`0x00D21110`) delivers events
   while NOVA owns the screen.
5. **NOVA page lifecycle** — the page-24 hook runs inside PreTask's
   `switch_page`; NOVA starts later on ViewTask. The handshake between the two
   is the least understood part.
6. **LCD synchronisation** — the meaning of `0x0081D46A` as "DMA busy" is
   inferred from one ISR.
7. **DMA buffer ownership** — NOVA's draw buffer is in its own `.bss`; the
   LVGL heap re-uses the stock draw buffers at `0x0081E880` while the stock
   refresh timer is paused.
8. **Concurrency with the stock LVGL** — two LVGL instances (stock 8.x in flash
   and NOVA's 8.0.2) share one task and one display.
9. **Start-up and teardown of the interface** — `nova_lifecycle_startup/teardown`.
10. **Returning to Home without a reset** — never observed.

## What is solid

* Flash layout, partition table, CRC16 variant, `update.up` header — all
  re-derived from bytes and used to produce packages the vendor tooling
  accepted (`PROVEN_PHYSICAL` for acceptance, AG3–AG7).
* The page-24 hook site `0x00D0DD34` is reached when "Gravador" is selected:
  AG7 rendered NOVA from it (`PROVEN_PHYSICAL`).
* Writing to the LCD through the stock driver from the hooked context works
  (D1, AG7: `PROVEN_PHYSICAL`).
* Read-only flash dumping over the stock USB mass-storage interface with
  vendor CDBs (`PROVEN_PHYSICAL`, repeated twice per session with identical
  hashes).
* The host-side library code (DBROOT parsing, search, shuffle, player queue,
  AVRCP frame encoding) and the keypad translation table are covered by
  host tests that pass in CI — but host tests say nothing about the device.

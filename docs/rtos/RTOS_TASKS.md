# Stock RTOS: tasks, queues, watchdog

The stock firmware runs a small preemptive RTOS (vendor-specific; not
identified as a known open-source kernel). What follows was reconstructed from
disassembly of the stock image. **None of it was observed at runtime** —
there is no debugger or trace on this device.

## Tasks

| Task id | Name used here | Role | Entry / loop | Level |
|---|---|---|---|---|
| 2 | MainTask | System timer, periodic events, software task monitor | monitor `0x00D46B14`, called from a periodic timer around `0x00CF7FBE` | `PROVEN_BINARY` (code), `SUPPORTED_INFERENCE` (role) |
| 3 | ViewTask | Owns graphics: runs stock `lv_timer_handler` (`0x00D590B4`), LCD | loop at `0x00CF8274` | `PROVEN_BINARY` |
| 8 | MediaTask | Audio decoding, playback state machine; receives type-7 commands | created `0x00D40354`, queue handler `0x00D40308`, dispatcher `0x00D43E40` | `PROVEN_BINARY` |
| 9 | MgrTask | System manager, coordinates audio/power | `0x00D400B8` | `SUPPORTED_INFERENCE` |
| 11 | PreTask | Page management: `switch_page`, page dispatcher, IPC receiver | dispatcher `0x00D0ED0C` | `PROVEN_BINARY` |

## ViewTask loop (`PROVEN_BINARY`)

```text
loop (0x00CF8274):
    n = pending messages in its queue
    if n == 0:
        if (*(u8*)0x0081BC6C & 1) == 0:      ; work flag, read via 0x00CFE708
            cpsid i ; dsb ; wfi ; isb ; cpsie i   ; sleep until an interrupt
        else:
            lv_timer_handler()                ; 0x00D590B4 (stock LVGL timers, incl. NOVA's pump)
    feed task-3 alive bit                     ; bl 0x00D46BBC at 0x00CF82A4
    goto loop
```

Two consequences shaped AG7 (both `SUPPORTED_INFERENCE`):

* If nothing sets the work flag, ViewTask sleeps; NOVA's `pump` (a stock
  timer) only runs when ViewTask runs `lv_timer_handler`.
* ViewTask only marks itself alive after a loop iteration. A ViewTask stuck
  inside a callback (or never woken) stops feeding its slot.

## Software task monitor (`PROVEN_BINARY` for the code path)

* Registration bitmap at `0x0081D120` (bit 0 = task 3, bit 1 = task 9);
  alive bitmap at `0x0081D124`.
* A periodic check in MainTask clears the alive bits it finds set; a registered
  task whose bit is still 0 is reported with `"-task %d is dead"` and the SoC
  is reset.
* Period: described as ~5 s in the AG7 reports. AG4 reset after ~10 s,
  AG7 after ~5 s; the period was not measured independently (`UNVERIFIED`).
* Whether a *hardware* watchdog also exists and what its period is:
  `UNVERIFIED`.

## Page system and IPC

* `switch_page(from, to, …)` (`0x00D0DAE0`) runs on PreTask, calls the target
  page's `init` (for page 24: `page24_init` `0x00D04324`), then updates the
  page state.
* Page state block at `0x00823D05`: `+10` current/old page, `+11` new page,
  `+0x68` = `0x5A` when the page is ready to receive keys. The stock key filter
  drops keys (except power) unless that byte is `0x5A` (`PROVEN_BINARY`).
* `page24_init` posts messages through helpers `0x00D0D818` / `0x00D0D880`;
  per the AG7 analysis these helpers **drop** the message when the ViewTask
  work flag is clear (`SUPPORTED_INFERENCE`; this is the basis of the "Final
  v2" change).
* PreTask handles the resulting message in `0x00D0ED0C`, which sets `+0x68 =
  0x5A` and `+10 = 24` (`PROVEN_BINARY` for the stores).
* GUI → app bus: `msg(page, type, param, event)` at `0x00D23510`.

## MediaTask commands (`PROVEN_BINARY`, labels from stock `printf` strings)

`sl_media_cmd(req, cmd)` at `0x00CFEBC8` posts a type-7 message to task 8.
Payload: `cmd`, `mode`, `index`, `arg1`, `arg2`.

| cmd | Meaning |
|---|---|
| 0 | play (mode 0: `index` = record number in `db_audio.db`) |
| 1 / 2 / 3 | stop / pause / resume |
| 4 / 5 | previous / next |
| 6 | time query |
| 7 | speed (`arg2`) |
| 8 | EQ mode (`arg2`, 0–6) |
| 9 | A-B seek |
| 10 | seek to `arg1` seconds (`arg2 = 1`) |
| 11 | volume (`arg2 = type<<16 \| level`) |
| 18 / 19 | Bluetooth audio open / close |

MediaTask state byte `*0x0081CF4C`: 0 idle, 2 speaker playing, 16 BT ready,
17 BT playing. Whether NOVA's calls produce sound was **never tested**.

## Interrupts, timers, ring buffers

* Keys: a 20 ms state machine (RAM overlay `0x008125C4`) feeds a queue →
  [keypad](../keypad/KEYPAD.md).
* LCD DMA completion: the ISR around `0x00C3EFF6` clears the busy byte
  `0x0081D46A` (`SUPPORTED_INFERENCE` from one store instruction).
* Stock LVGL timers: `lv_timer_create` `0x00D59020` — note it **loops forever
  on allocation failure** instead of returning NULL (`PROVEN_BINARY`).
  `lv_timer_t`: period `+0`, callback `+8`, repeat `+16`, flags `+20`
  (bit 0 = paused).

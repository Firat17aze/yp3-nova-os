# Keypad and input pipeline

> **No key mapping in this document has been validated on hardware.**
> The player has **five physical keys**. The NOVA code handles **four raw
> codes**: `0x42`, `0x43`, `0x25`, `0x45`. Which physical key produces which
> code, and what the fifth key is, are open questions.

## Stock input drivers (`PROVEN_BINARY`, from the stock image)

Registered by the stock input init at `0x00CFC378`:

| Driver | Source | Raw codes produced | Notes |
|---|---|---|---|
| `/dev/key_io` | 2 active-low GPIOs, table at `0x0081A0BC` | pin 0 → `0x42`, pin 1 → `0x43` | Labelled left/right in the code — `UNVERIFIED` physically |
| `/dev/kadc_ch1` | ADC channel 1, 12-bit, idle ≥ `0xF50`; 15 ranges at `0x0081A044` (`{u16 threshold, u16 raw, u32 mode}`) | ranges 0–6 → `0x45`; 7–12 → `0x25`; 13 → none (dead zone); 14 → `0x38` (`mode=1`, double-click enabled) | A resistor ladder: several keys share one ADC pin |
| `/dev/key_onoff` | PMU | `0x37` (on/off), `0x47` (power) | Handled by the stock power logic, never reaches the UI |

`0x21`, `0x22`, `0x20`, `0x34` are understood by the stock `read_cb` but do not
appear in any of these hardware tables: they look like leftovers of the
vendor SDK (`SUPPORTED_INFERENCE`).

### Candidate answers for the fifth key (all `UNVERIFIED`)

* The power/on-off key (PMU, `0x37`/`0x47`) — never delivered to LVGL.
* A key on the ADC ladder producing `0x38` (keylock / double-click), filtered
  by the stock code at `0x00CFE604` before the mailbox.
* A key on the ADC ladder whose ranges overlap `0x45` or `0x25`.

Validating this needs a physical test that logs raw codes (see the
"keypad logger" issue in the roadmap).

## Event pipeline

```mermaid
flowchart TD
    HW["GPIO / ADC / PMU"] --> SM["20 ms key state machine<br/>0x008125C4 (RAM overlay)"]
    SM -->|"{type=2, action, raw}"| Q["event queue"]
    Q --> F["watch_key_work_process 0x00CFC7A8"]
    F -->|"power 0x37/0x47, keylock 0x38,<br/>long back"| STOCK["stock power / lock handling"]
    F -->|"page_state[0x68] != 0x5A ?"| DROP["key dropped (except power)"]
    F --> MB["mailbox write 0x00D21374<br/>0x00823D7A raw, 0x00823D7B action, 0x00823D7C pending=1"]
    MB --> RD["stock read_cb sl_key_read 0x00D21110"]
    RD --> NK["NOVA keypad_read (port.c)"]
    NK --> TR["nova_key_translate_stock (nova_ui.c)"]
    TR --> LV["LVGL keypad indev → focused screen"]
```

Labels: queue/state machine/mailbox addresses `PROVEN_BINARY`; the "drop unless
`0x5A`" condition is from disassembly of `0x00CFC7A8` (`PROVEN_BINARY`) but its
role in the AG7 failure is `SUPPORTED_INFERENCE`; NOVA polls the mailbox only
from `pump()`, so if `pump` stops, keys are never read.

### Stock action codes (from the 20 ms state machine, `PROVEN_BINARY`)

| Action | Condition | Meaning |
|---|---|---|
| `0x10` | held 2 ticks (40 ms) | press confirmed |
| `0x30` | released after 40–720 ms | short click |
| `0x20` | second press within 300 ms, `mode=1` keys only | double click |
| `0x40` | held 37 ticks (740 ms) | long press start |
| `0x60` | at 1000 ms then every 260 ms, `mode≠1` | long press repeat |
| `0x50` | released after ≥ 740 ms | long press release |

### Values seen by NOVA after the stock `read_cb` (`PROVEN_BINARY` for the table, `UNVERIFIED` that they arrive at runtime)

| Raw | Short | Hold | Repeat | Long release | NOVA meaning |
|---|---|---|---|---|---|
| `0x42` | `0x14` | `0x85` | `0x87` | `0x86` | previous item; hold = page up / volume − |
| `0x43` | `0x13` | `0x88` | `0x8A` | `0x89` | next item; hold = page down / volume + |
| `0x25` | `0xA0` | `0xA1` | `0xA3` | `0xA2` | confirm / play-pause; hold = options |
| `0x45` | `0x81` | (`0x82`–`0x84` intercepted by stock at `0x00CFCE84`) | | | back / leave NOVA |

Note the inconsistency in the AG7 reports: one table calls `0x45` "GPIO
Back/Power", while the driver table above puts `0x45` on the ADC ladder.

## Where it lives in the code

* [`src/platform/sl6801/port.c`](../../src/platform/sl6801/port.c) — `keypad_read()`
  calls stock `sl_key_read`, logs event `0x14` into the diagnostic ring buffer,
  then translates.
* [`src/ui/nova_ui.c`](../../src/ui/nova_ui.c) — `nova_key_translate_stock()`
  and `nova_key_to_action()`.
* [`tests/test_keypad_nav.c`](../../tests/test_keypad_nav.c) — a host model of
  the mailbox and translation plus end-to-end navigation of all 9 screens
  (137 checks). It validates the **model**, not the hardware.

## What a contributor can do

1. Build a tiny probe (in the style of [`experiments/d1_lcd_probe`](../../experiments/d1_lcd_probe/))
   that draws the last raw/action byte from `0x00823D7A/7B` as coloured blocks
   on the LCD, and press each key.
2. Record: physical key → raw code → action codes for short/long press.
3. Update this page and the translation table; mark the result `PROVEN_PHYSICAL`.

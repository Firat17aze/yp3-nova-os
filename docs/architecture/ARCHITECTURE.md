# Architecture

NOVA is **not** a standalone operating system. It is a payload that lives in
unused flash next to the unmodified stock firmware, is entered from one stock
menu item, and runs a second LVGL instance on top of the stock RTOS, calling
stock functions (LCD, FatFs, heap, media task, Bluetooth) at fixed addresses.

```mermaid
flowchart TB
    subgraph Device["SL6801 player"]
      ROM["Mask ROM<br/>printf, heap"]
      BL["Bootloader<br/>(flash 0x0-0xD000)"]
      subgraph Stock["Stock firmware (FIRM, XIP)"]
        RTOS["RTOS tasks:<br/>MainTask(2), ViewTask(3), MediaTask(8), MgrTask(9), PreTask(11)"]
        SLV["stock LVGL 8.x<br/>+ stock pages"]
        DRV["drivers: /dev/lcd, keys, FatFs, BT"]
      end
      GATE["Gate (FIRM gap)"]
      NOVA["NOVA payload<br/>port.c + LVGL 8.0.2 + UI"]
    end
    BL --> Stock
    SLV -- "Home → Gravador → switch_page → bl page24_init (patched)" --> GATE
    GATE --> NOVA
    NOVA -- "calls by absolute address<br/>(src/platform/sl6801/nova_fw.ld)" --> DRV
    NOVA -- "pump timer registered in<br/>stock lv_timer list" --> SLV
    NOVA --> ROM
```

## Components

| Component | Where | Role |
|---|---|---|
| Stock firmware | flash, unmodified except the hook and partition metadata | Everything that works on the player today |
| Hook | `0x00D0DD34` in `switch_page` | Diverts the page-24 ("Gravador") constructor call to the Gate |
| Gate | [`gate.s`](../../src/platform/sl6801/gate.s), 136 B at `0x00DA0570` | Integrity check of the payload; falls back to stock `page24_init` if anything is off |
| `nova_entry` | [`port.c`](../../src/platform/sl6801/port.c), first function of the payload | Runs on **PreTask**. Calls the real `page24_init`, pauses stock display refresh, registers `pump` in the stock timer list once, sets state `PENDING_START`, returns |
| `pump` | `port.c`, 20 ms stock `lv_timer` | Runs on **ViewTask** (inside the stock `lv_timer_handler`). Lifecycle state machine; while active: tick, NOVA `lv_timer_handler`, UI processing, volume flush |
| NOVA LVGL | `third_party/lvgl` v8.0.2, `.data/.bss` in `0x0086B000`–`0x00870000`, heap over the stock draw buffers | Second LVGL instance, own display and keypad drivers |
| UI | [`src/ui`](../../src/ui) | 9 screens: Home carousel, Tracks, Artists/Albums (groups), Now Playing, Favourites, Search, Settings, Bluetooth, Clock; 3 themes |
| Library | [`src/app`](../../src/app), [`src/core`](../../src/core) | Streams the stock `DBROOT\db_audio.db` (542-byte records) through FatFs with an 8-record cache; search, shuffle with history, player queue, AVRCP frame builder |

## Lifecycle state machine (`port.c`)

```mermaid
stateDiagram-v2
    [*] --> OFF
    OFF --> PENDING_START: nova_entry (PreTask)
    PARKED --> PENDING_START: nova_entry (PreTask)
    PENDING_START --> ACTIVE: pump → startup ok (ViewTask)
    PENDING_START --> PARKED: startup failed
    PENDING_START --> OFF: stock page is no longer 24
    ACTIVE --> PENDING_EXIT: Back on Home (nova_exit)
    ACTIVE --> PARKED: stock page left 24 → teardown
    PENDING_EXIT --> PARKED: teardown + sl_page_back(24)
    PARKED --> OFF: stock page is no longer 24
```

The `st` structure and the diagnostic ring buffer live in `.noinit`, so they
survive a warm reset; `nova_entry` revalidates `st` (magic, state range, and
that `st.pump` still points at a stock timer whose callback is `pump`) before
trusting it.

## Start-up sequence (AG7 Final v2 design)

```mermaid
sequenceDiagram
    autonumber
    actor U as User
    participant PT as PreTask (11)
    participant G as Gate
    participant NE as nova_entry
    participant VT as ViewTask (3)
    participant LCD as /dev/lcd
    U->>PT: selects "Gravador" on Home
    PT->>G: switch_page → bl 0x00DA0570 (was bl page24_init)
    G->>G: check trailer + CRC16
    G->>NE: bx 0x00DA4001
    NE->>NE: set ViewTask work flag 0x0081BC6C bit0
    NE->>PT: stock page24_init() (posts page-24 IPC)
    NE->>NE: pause stock display timer, create pump (20 ms) once, state=PENDING_START
    NE-->>PT: return to 0x00D0DD38
    VT->>VT: stock lv_timer_handler → pump()
    VT->>VT: crt_init, lv_init, register display + keypad, build UI
    VT->>LCD: lv_refr_now → flush_cb → sl_lcd_write (DMA)
    loop every 20 ms while ACTIVE
      VT->>VT: re-assert 0x0081BC6C, tick, lv_timer_handler, keys
    end
```

Steps 1–4 and the first flush are `PROVEN_PHYSICAL` (AG7 rendered a frame).
Everything inside the loop is **unconfirmed on hardware** — that is exactly
where the last physical test failed. See [CURRENT_STATUS.md](../CURRENT_STATUS.md).

## Design decisions and their reasons

* **Enter from a menu item, not from boot.** A crash inside NOVA must not
  prevent the stock firmware from booting and reaching its update menu. This
  held in every physical test so far: every failure ended back on stock Home.
* **Gate with fallback.** A corrupt or partially written payload falls back to
  the stock recorder instead of jumping into garbage.
* **Run LVGL on ViewTask, not PreTask.** ViewTask is the task that owns the
  display in the stock firmware; drawing from PreTask (AG4–AG6) races it.
* **Reuse the stock timer list** rather than creating an RTOS task: the stock
  RTOS task-creation API was not mapped.
* **Call stock code by absolute address** (`PROVIDE()` in
  [`nova_fw.ld`](../../src/platform/sl6801/nova_fw.ld)) — see
  [stock symbol table](../reverse-engineering/STOCK_SYMBOLS.md). Every address
  is specific to firmware YP3 2.0.43.

Related: [RTOS tasks](../rtos/RTOS_TASKS.md), [LVGL](../lvgl/LVGL_INTEGRATION.md),
[display](../display/DISPLAY_PIPELINE.md), [keypad](../keypad/KEYPAD.md),
[memory map](../memory-map/MEMORY_MAP.md).

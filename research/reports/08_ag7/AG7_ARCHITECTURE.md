# AG7 Architecture & Technical Foundation (Hotfix Final v2)
**YP3 NOVA OS AG7 — Functional UI Integration for Smartlink SL6801 (MP3 GENAI)**

---

## 1. System Overview & The Multi-Task Architecture

The Smartlink SL6801 is an ARM Cortex-M4 SoC running a proprietary preemptive RTOS with 512 KiB SRAM (`0x00800000..0x00880000`) and a 2 MiB SPI NOR flash mapped via XIP at `0x00C00000..0x00E00000`.

The GUI and system control are divided across distinct tasks:

```
+-----------------------------------------------------------------------------------------+
|                                    SL6801 RTOS TASKS                                    |
+-----------------------------------------------------------------------------------------+
| Task 11 (PreTask)   : Page management, switch_page, IPC queue receiver (0x00D0ED0C)     |
| Task 3  (ViewTask)  : Single owner of graphics, ST7735 LCD DMA, stock lv_timer_handler  |
| Task 2  (MainTask)  : System timer, periodic events, /dev/wdog task monitor (0x00D46B14) |
| Task 9  (MgrTask)   : System manager, audio decoder coordination, power management       |
| Task 8  (MediaTask) : MP3/WAV/FLAC native audio decoding and speaker/headphone routing  |
+-----------------------------------------------------------------------------------------+
```

---

## 2. The ViewTask Event Loop & Watchdog Feeding Contract

### A. ViewTask Event-Driven Loop (`0x00CF8274`)
Unlike generic LVGL implementations that sleep in `os_delay(5)` or `vTaskDelay`, `ViewTask` on SL6801 is **100% event-driven**:

```arm
00cf8274: ldr.w fp, [r7, #8]       @ Load message queue from task descriptor
00cf8278: mov   r0, fp
00cf827a: bl    0x80d81e           @ Check pending queue messages (returns count in r0)
00cf827e: mov   r6, r0
00cf8280: cbz   r0, 0xcf828a       @ If no messages, check pending work flag
...
00cf828a: bl    0xcfe708           @ Reads *(uint8_t *)0x0081BC6C
00cf828e: cbnz  r0, 0xcf82d8       @ IF BIT 0 != 0 -> EXECUTE LVGL TIMERS & REFRESH!
00cf8290: bl    0x804ec8           @ cpsid i (disable interrupts)
00cf8294: dsb   sy
00cf8298: wfi                      @ SLEEP IN WFI UNTIL HARDWARE INTERRUPT!
00cf829a: isb   sy
00cf829e: bl    0x804ec4           @ cpsie i (enable interrupts)
00cf82a2: mov   r0, r7             @ r7 = Task 3 descriptor
00cf82a4: bl    0xd46bbc           @ FEED WATCHDOG FOR TASK 3!
00cf82a8: b.n   0xcf8274           @ Loop back to top
```

When `0x0081BC6C` is non-zero, ViewTask branches to `0x00CF82D8`:
```arm
00cf8304: bl    0xd590b4           @ stock lv_timer_handler()
00cf8308: b.n   0xcf82a2           @ branches to 0xcf82a2: mov r0, r7; bl 0xd46bbc (FEED WATCHDOG)!
```

### B. The Watchdog Monitor (`MainTask` @ `0x00CF7FBE -> 0x00D46B14`)
- Hardware watchdog timer expires every **5 seconds**.
- Monitored task registration table is at `0x0081D120`:
  - Bit 0: Task 3 (`ViewTask`)
  - Bit 1: Task 9 (`MgrTask`)
- Alive bitmask is at `0x0081D124`.
- Every 5 seconds, `MainTask` checks whether each registered task has set its alive bit.
  - If set: `MainTask` clears the bit to 0 for the next round.
  - If 0: `MainTask` calls `printf("-task %d is dead")` and triggers SoC reboot!

**Critical Discovery**:
In previous builds, `0x0081BC6C` was 0 after frame 0. ViewTask entered `wfi` (`0x00CF8298`) and never woke up. It never reached `0x00CF82A4: bl 0xd46bbc`. Exactly 5 seconds later, `MainTask` saw Task 3's alive bit was 0 and rebooted the SoC!

**The Legitimate Solution**:
In `port.c`, `*(volatile uint8_t *)0x0081BC6Cu |= 1;` is maintained while `st.state == NOVA_ACTIVE`. ViewTask loops continuously, calls `lv_timer_handler()` on every cycle (pumping `st.pump` every 20 ms), feeds the watchdog at `0x00CF82A4`, and never enters `wfi`!

---

## 3. Physical Keypad & State Machine Protocol

### A. The Hardware Key Pipeline
```
[Physical Button Pressed / Released]
        │
        ▼
Hardware GPIO / ADC ISR
        │
        ▼
watch_key_wake_up_process (0x00CFC7A8)
        │
        ├─► Checks sl_page_state[0x68] == 0x5A (bl 0x00D0FAD4)
        │     ├── If != 0x5A: DROPS KEY (Except Power button)!
        │     └── If == 0x5A: CONTINUES!
        │
        ├─► sl_wake_viewtask(1) (0x00CFC180: sets 0x0081BC6C |= 1)
        │
        ▼
0x00D21374 (Write Key to Mailbox)
        │
        ├─► *(uint8_t *)0x00823D7A = raw_key;
        ├─► *(uint8_t *)0x00823D7B = raw_action;
        └─► *(uint8_t *)0x00823D7C = 1; (Mailbox Pending Flag)
        │
        ▼
ViewTask Loop (woken by 0x0081BC6C != 0)
        │
        ▼
lv_timer_handler() ──► st.pump (every 20 ms)
        │
        ▼
NOVA lv_timer_handler() ──► keypad_read (sl_key_read @ 0x00D21110)
        │
        ├─► Reads key & action from 0x00823D7A / 0x00823D7B
        ├─► Clears *(uint8_t *)0x00823D7C = 0
        └─► nova_key_translate_stock() converts to LVGL Key
        │
        ▼
NOVA UI Screen Navigation / Playback Response!
```

### B. Legitimate Page Transition Handshake (`sl_page24_init` + `0x00D0ED0C`)
When entering Page 24, `sl_page24_init` formats IPC messages using `0x00D0D818` and `0x00D0D880`.
Both helpers check `*(uint8_t *)0x0081BC6C`. If 0, they drop the message!
By calling `*(volatile uint8_t *)0x0081BC6Cu |= 1;` *before* `sl_page24_init()`:
1. `sl_page24_init` succeeds in dispatching the message to `MainTask` (Task 2) and `ViewTask`.
2. `MainTask` passes message command 1 to `PreTask` (Task 11).
3. `PreTask` receives the message in its loop at `0x00CF811A` and calls `0x00D0ED0C(msg)`.
4. `0x00D0ED0C` executes the legitimate stock initialization:
   - Sets `sl_page_state[0x68] = 0x5A` at `0x00D0ED96`.
   - Sets `sl_page_state[10] = 24` at `0x00D0ED9C`.
   - Awakens `ViewTask` via device ioctl.
5. Zero artificial state falsifications are needed.

---

## 4. LCD SPI/DMA Flush Protocol (`flush_cb`)

The ST7735 LCD driver `/dev/lcd` operates asynchronously via hardware SPI DMA:
- `sl_lcd_write(sl_lcd_dev, px, 0, &r)` with `r.cmd = 4` starts DMA transmission.
- Hardware DMA ISR at `0x00C3EFF6` clears `*(volatile uint8_t *)0x0081D46Au = 0` upon completion.
- In `flush_cb`:
  ```c
  if (sl_lcd_dev) {
      sl_lcd_write(sl_lcd_dev, px, 0, &r);
      volatile uint8_t *lcd_busy = (volatile uint8_t *)0x0081D46Au;
      uint32_t timeout = 500000;
      while (*lcd_busy && --timeout) {
          __asm volatile("nop");
      }
      if (*lcd_busy) {
          /* Timeout: DMA hardware is still accessing px.
           * Never authorize buffer reuse while DMA can access it! */
          diag_log(0x3E, 0, 0, *lcd_busy);
          return;
      }
  }
  lv_disp_flush_ready(drv);
  ```
  If timeout expires while DMA is still busy, `lv_disp_flush_ready(drv)` is **NOT** called. Buffer `b1` is never released to LVGL while DMA is active.

---

## 5. End-to-End Sequence Diagram

```mermaid
sequenceDiagram
    autonumber
    actor User as Physical User
    participant PT as PreTask (Task 11)
    participant Gate as Gate (0x00DA0570)
    participant NOVA_E as nova_entry
    participant VT as ViewTask (Task 3)
    participant MT as MainTask (Task 2)
    participant LCD as ST7735 LCD

    User->>PT: Selects "Gravador" on Home
    PT->>Gate: bl 0x00DA0570 (Hook @ 0x00D0DD34)
    Gate->>Gate: Verify CRC16 (0x6C26) & Magic
    Gate->>NOVA_E: bx 0x00DA4001
    NOVA_E->>NOVA_E: 0x0081BC6C |= 1 (Wake ViewTask)
    NOVA_E->>PT: sl_page24_init() -> dispatches IPC
    PT->>MT: IPC message command 1
    NOVA_E->>NOVA_E: stock_gui_pause(1) [Pause sl_disp_def only]
    NOVA_E->>NOVA_E: sl_lv_timer_create(pump, 20ms)
    NOVA_E->>NOVA_E: st.state = NOVA_PENDING_START
    NOVA_E->>PT: Return lr = 0x00D0DD38
    MT->>PT: Post message to PreTask queue
    PT->>PT: 0x00D0ED0C() -> sets 0x68=0x5A, page_state[10]=24
    VT->>VT: 0x0081BC6C != 0 -> calls lv_timer_handler()
    VT->>VT: Runs st.pump -> nova_lifecycle_startup()
    VT->>VT: start() -> registers disp, kp, builds UI
    VT->>LCD: lv_refr_now() -> renders first frame
    VT->>VT: 0x00CF82A4: bl 0xd46bbc (Feeds Task 3 Watchdog!)
    loop Every 20 ms (NOVA Active)
        VT->>VT: 0x0081BC6C |= 1 (Keep ViewTask active)
        VT->>VT: tick(), lv_timer_handler(), nova_ui_process()
        VT->>LCD: flush_cb() -> wait 0x0081D46A == 0
        VT->>VT: 0x00CF82A4: bl 0xd46bbc (Feeds Task 3 Watchdog!)
    end
    User->>VT: Back button on Home carousel
    VT->>VT: nova_lifecycle_teardown()
    VT->>PT: sl_page_back(24, 0, 0)
    VT->>VT: stock_gui_pause(0)
    VT->>LCD: stock_invalidate_all() -> returns to Home stock
```

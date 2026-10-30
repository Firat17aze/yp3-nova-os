# AG7 Implementation Report (Hotfix Final v2)
**YP3 NOVA OS AG7 — Codebase Changes & Binary Architecture**

---

## 1. Source Modifications Summary (`src/fw/port.c`)

### A. Watchdog Bypass Removal & Natural Feeding
- **Problem**: Previous hotfix added `*(volatile uint32_t *)0x0081D124u |= 0xFFu;` to blindly set all task alive bits. This bypassed legitimate task monitoring and masked deadlocks.
- **Fix**: The artificial write was **completely removed**. Instead, `ViewTask` (Task 3) feeds the watchdog legitimately via the stock loop at `0x00CF82A4: bl 0xd46bbc` by keeping `*(volatile uint8_t *)0x0081BC6Cu |= 1;` active during `NOVA_ACTIVE`.
- **Implementation in `pump()`**:
  ```c
  case NOVA_ACTIVE:
      if (!STOCK_PAGE_ACTIVE) {
          nova_lifecycle_teardown();
          break;
      }
      /* Assert ViewTask active flag so ViewTask continuously loops,
       * runs lv_timer_handler, and legitimately feeds Task 3 watchdog at 0x00CF82A4 */
      *(volatile uint8_t *)0x0081BC6Cu |= 1;

      diag_buf.pump_count++;
      tick();
      lv_timer_handler();
      nova_ui_process();
      if (st.state == NOVA_ACTIVE) volume_flush(0);
      break;
  ```

### B. LCD Flush DMA Busy Timeout Protection (`flush_cb`)
- **Problem**: Previous hotfix had a timeout waiting on `*(volatile uint8_t *)0x0081D46Au`, but called `lv_disp_flush_ready(drv)` even if the timeout expired while DMA was still active.
- **Fix**: If timeout expires and `*lcd_busy != 0`, `flush_cb` logs event `0x3E` and returns immediately without calling `lv_disp_flush_ready(drv)`.
- **Implementation**:
  ```c
  static void flush_cb(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *px) {
      sl_lcd_req_t r;
      memset(&r, 0, sizeof r);
      r.cmd = 4;
      r.x = (uint16_t)a->x1;
      r.y = (uint16_t)a->y1;
      r.w = (uint16_t)(a->x2 - a->x1 + 1);
      r.h = (uint16_t)(a->y2 - a->y1 + 1);
      r.flag = 1; /* Pre-swapped RGB565 via LV_COLOR_16_SWAP 1, driver skips rev16 */
      if (sl_lcd_dev) {
          sl_lcd_write(sl_lcd_dev, px, 0, &r);
          /* Wait for LCD SPI/DMA hardware transfer to finish before releasing buffer */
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
  }
  ```

### C. State Machine Handshake & IPC Unblocking (`nova_entry`)
- **Problem**: Previous code manually forced `sl_page_state[10] = 24` and `sl_page_state[0x68] = 0x5A`. Furthermore, because `0x0081BC6C` was 0, `sl_page24_init()` IPC helpers (`0x00D0D818`, `0x00D0D880`) dropped handshake messages, failing to complete page transition.
- **Fix**: Reverted the artificial state writes. Asserted `*(volatile uint8_t *)0x0081BC6Cu |= 1;` *before* `sl_page24_init()`.
- **Implementation**:
  ```c
  void __attribute__((section(".text.nova_entry"))) nova_entry(uint32_t from_page, uint32_t arg1, uint32_t ctrl_id) {
      diag_log(0x01, (uint8_t)from_page, (uint8_t)arg1, (uint8_t)ctrl_id);

      /* 1. Wake ViewTask first so sl_page24_init IPC helpers (0x00D0D818, 0x00D0D880)
       * successfully post handshake messages to Task 2 (MainTask) and ViewTask */
      *(volatile uint8_t *)0x0081BC6Cu |= 1;
      sl_page24_init(from_page, arg1, ctrl_id);
      diag_log(0x02, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11], (uint8_t)sl_page_state[0x68]);

      /* Discard any residual keystroke in mailbox from before page switch */
      *(volatile uint8_t *)0x00823D7Cu = 0;
  ```

### D. Scoping `stock_gui_pause`
- **Problem**: Previous code paused `sl_indev_drv + 20` (stock keypad driver read timer).
- **Fix**: Removed pause on `sl_indev_drv + 20`; only paused `sl_disp_def + 4` (stock display refresh timer).
- **Implementation**:
  ```c
  static void stock_gui_pause(int pause) {
      uint8_t *t;
      if (sl_disp_def && (t = *(uint8_t **)(sl_disp_def + 4)))
          t[LV_TIMER_PAUSED_OFS] = (uint8_t)(pause ? (t[LV_TIMER_PAUSED_OFS] | 1) : (t[LV_TIMER_PAUSED_OFS] & ~1));
  }
  ```

### E. Enhanced Diagnostic Ring Buffer (`diag_buf`)
- **Structure**:
  ```c
  typedef struct {
      uint32_t ts;
      uint8_t event;
      uint8_t d0;
      uint8_t d1;
      uint8_t d2;
  } nova_diag_entry_t;

  static struct {
      uint32_t head;
      uint32_t pump_count;
      nova_diag_entry_t entries[30];
  } diag_buf __attribute__((section(".noinit")));
  ```
  Survives warm reboots and crt_init. Records pump iteration count, entry events, DMA errors, and key codes (`0x14`).

---

## 2. Linker & Flash Layout Details

```
+-----------------------------------------------------------------------------------------+
|                                SPI FLASH MEMORY MAP (2 MiB)                             |
+-----------------------------------------------------------------------------------------+
| 0x000000 - 0x00D000 : Bootloader & Hardware Headers (HLKJ, 0x0081FBC0)                 |
| 0x00D000 - 0x00E000 : Partition Table (PTABLE)                                         |
| 0x00E000 - 0x1A0000 : FIRM Partition (Stock code, XIP 0x00C0E000..0x00DA0000)          |
| 0x1A0000 - 0x1A1000 : Padding Area between FIRM and TONE                                |
|   * 0x1A0570 - 0x1A05F8 : AG7 Gate (136 bytes, VA 0x00DA0570)                          |
| 0x1A1000 - 0x1A4000 : TONE Partition (Audio tones, unpatched)                           |
| 0x1A4000 - 0x1E11A4 : NOVA OS Payload (250,276 bytes, VA 0x00DA4000..0x00DE11A4)       |
| 0x1E11A4 - 0x1E11B4 : NOVA 16-byte Trailer ('NOVA', len=250276, CRC=0x6C26)            |
| 0x1E11B4 - 0x1FB000 : Free Padding (Clean 0xFF)                                        |
| 0x1FC000 - 0x200000 : PSMP Partition (Smartlink system metadata)                       |
+-----------------------------------------------------------------------------------------+
```

---

## 3. Package Verification Metrics

| Property | Value |
|---|---|
| **NOVA Payload Size** | 250,276 bytes (`0x3D1A4`) |
| **NOVA CRC16 (CCITT-FALSE)** | `0x6C26` |
| **Gate Literal CRC Word** | `0x93D96C26` (`0x6C26` \| `~0x6C26 << 16`) |
| **Trailer Physical Offset** | `0x1E11A4` (VA `0x00DE11A4`) |
| **Old Trailer Address Check** | `0x1E0DF4` contains intact payload code |
| **update.up Payload Size** | 1,974,272 bytes (0x000000..0x1E2000) |
| **update.up Total Size** | 1,974,528 bytes (with 256 B header) |
| **update.up SHA-256** | `c0770069dedd9c77fd7115e921f8bdf6270fe51630be79ae56e194e96977a070` |

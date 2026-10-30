# HISTORICAL RECORD - do not run. This script was applied once to the AG7
# port.c to produce the hotfix builds; src/platform/sl6801/port.c already
# contains its result. Kept so the exact textual changes stay auditable.
import os

port_path = "port.c"
with open(port_path, "r", encoding="utf-8") as f:
    txt = f.read()

# 1. diag_buf
old_diag = """static struct {
	uint32_t head;
	nova_diag_entry_t entries[32];
} diag_buf __attribute__((section(".noinit")));

static inline void diag_log(uint8_t ev, uint8_t d0, uint8_t d1, uint8_t d2) {
	uint32_t idx = diag_buf.head & 31;
	diag_buf.entries[idx].ts = sl_dwt_cyccnt;
	diag_buf.entries[idx].event = ev;
	diag_buf.entries[idx].d0 = d0;
	diag_buf.entries[idx].d1 = d1;
	diag_buf.entries[idx].d2 = d2;
	diag_buf.head++;
}"""

new_diag = """static struct {
	uint32_t head;
	uint32_t pump_count;
	nova_diag_entry_t entries[30];
} diag_buf __attribute__((section(".noinit")));

static inline void diag_log(uint8_t ev, uint8_t d0, uint8_t d1, uint8_t d2) {
	uint32_t idx = diag_buf.head % 30;
	diag_buf.entries[idx].ts = sl_dwt_cyccnt;
	diag_buf.entries[idx].event = ev;
	diag_buf.entries[idx].d0 = d0;
	diag_buf.entries[idx].d1 = d1;
	diag_buf.entries[idx].d2 = d2;
	diag_buf.head++;
}"""

assert old_diag in txt, "old_diag not found in port.c"
txt = txt.replace(old_diag, new_diag, 1)

# 2. flush_cb
old_flush = """		volatile uint8_t *lcd_busy = (volatile uint8_t *)0x0081D46Au;
		uint32_t timeout = 500000;
		while (*lcd_busy && --timeout) {
			__asm volatile("nop");
		}
	}
	lv_disp_flush_ready(drv);"""

new_flush = """		volatile uint8_t *lcd_busy = (volatile uint8_t *)0x0081D46Au;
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
	lv_disp_flush_ready(drv);"""

assert old_flush in txt, "old_flush not found in port.c"
txt = txt.replace(old_flush, new_flush, 1)

# 3. keypad_read
old_kp = """static void keypad_read(lv_indev_drv_t *drv, lv_indev_data_t *d) {
	d->key = 0;
	d->state = LV_INDEV_STATE_RELEASED;
	sl_key_read(drv, d);
	d->key = nova_key_translate_stock(d->key, &d->state);
}"""

new_kp = """static void keypad_read(lv_indev_drv_t *drv, lv_indev_data_t *d) {
	d->key = 0;
	d->state = LV_INDEV_STATE_RELEASED;
	sl_key_read(drv, d);
	if (d->key) {
		diag_log(0x14, (uint8_t)d->key, (uint8_t)d->state, *(volatile uint8_t *)0x00823D7Au);
	}
	d->key = nova_key_translate_stock(d->key, &d->state);
}"""

assert old_kp in txt, "old_kp not found in port.c"
txt = txt.replace(old_kp, new_kp, 1)

# 4. stock_gui_pause
old_pause = """static void stock_gui_pause(int pause) {
	uint8_t *t;
	if (sl_disp_def && (t = *(uint8_t **)(sl_disp_def + 4)))
		t[LV_TIMER_PAUSED_OFS] = (uint8_t)(pause ? (t[LV_TIMER_PAUSED_OFS] | 1) : (t[LV_TIMER_PAUSED_OFS] & ~1));
	if ((t = *(uint8_t **)(sl_indev_drv + 20)))
		t[LV_TIMER_PAUSED_OFS] = (uint8_t)(pause ? (t[LV_TIMER_PAUSED_OFS] | 1) : (t[LV_TIMER_PAUSED_OFS] & ~1));
}"""

new_pause = """static void stock_gui_pause(int pause) {
	uint8_t *t;
	if (sl_disp_def && (t = *(uint8_t **)(sl_disp_def + 4)))
		t[LV_TIMER_PAUSED_OFS] = (uint8_t)(pause ? (t[LV_TIMER_PAUSED_OFS] | 1) : (t[LV_TIMER_PAUSED_OFS] & ~1));
}"""

assert old_pause in txt, "old_pause not found in port.c"
txt = txt.replace(old_pause, new_pause, 1)

# 5. pump
old_pump = """static void pump(void *timer) {
	(void)timer;
	if (st.reentry) return;
	st.reentry = 1;

	diag_log(0x10, st.state, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11]);

	/* Keep watchdog alive mask refreshed while NOVA is running */
	*(volatile uint32_t *)0x0081D124u |= 0xFFu;

	switch (st.state) {
	case NOVA_PENDING_START:
		nova_lifecycle_startup();
		break;
	case NOVA_PENDING_EXIT:
		nova_lifecycle_teardown();
		break;
	case NOVA_PARKED:
		if (!STOCK_PAGE_ACTIVE) st.state = NOVA_OFF;
		break;
	case NOVA_ACTIVE:
		if (!STOCK_PAGE_ACTIVE) {
			nova_lifecycle_teardown();
			break;
		}
		tick();
		lv_timer_handler();
		nova_ui_process();
		if (st.state == NOVA_ACTIVE) volume_flush(0);
		break;
	default:
		break;
	}
	st.reentry = 0;
}"""

new_pump = """static void pump(void *timer) {
	(void)timer;
	if (st.reentry) return;
	st.reentry = 1;

	diag_log(0x10, st.state, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[0x68]);

	switch (st.state) {
	case NOVA_PENDING_START:
		nova_lifecycle_startup();
		break;
	case NOVA_PENDING_EXIT:
		nova_lifecycle_teardown();
		break;
	case NOVA_PARKED:
		if (!STOCK_PAGE_ACTIVE) st.state = NOVA_OFF;
		break;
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
	default:
		break;
	}
	st.reentry = 0;
}"""

assert old_pump in txt, "old_pump not found in port.c"
txt = txt.replace(old_pump, new_pump, 1)

# 6. nova_entry
old_entry = """void __attribute__((section(".text.nova_entry"))) nova_entry(uint32_t from_page, uint32_t arg1, uint32_t ctrl_id) {
	diag_log(0x01, (uint8_t)from_page, (uint8_t)arg1, (uint8_t)ctrl_id);

	/* 1. Call stock page24_init to ensure job queues & IPC are formatted and ViewTask is alerted */
	sl_page24_init(from_page, arg1, ctrl_id);
	diag_log(0x02, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11], 0);

	/* Set active page ID and unlock physical keypad */
	sl_page_state[10] = RECORDER_PAGE;   /* Ensure active page ID stays 24 for STOCK_PAGE_ACTIVE */
	sl_page_state[0x68] = 0x5A;          /* Set page-ready flag: watch_key_work_process dispatches keys */
	*(volatile uint8_t *)0x00823D7Cu = 0; /* Discard any stale keystroke in mailbox */"""

new_entry = """void __attribute__((section(".text.nova_entry"))) nova_entry(uint32_t from_page, uint32_t arg1, uint32_t ctrl_id) {
	diag_log(0x01, (uint8_t)from_page, (uint8_t)arg1, (uint8_t)ctrl_id);

	/* 1. Wake ViewTask first so sl_page24_init IPC helpers (0x00D0D818, 0x00D0D880)
	 * successfully post handshake messages to Task 2 (MainTask) and ViewTask */
	*(volatile uint8_t *)0x0081BC6Cu |= 1;
	sl_page24_init(from_page, arg1, ctrl_id);
	diag_log(0x02, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11], (uint8_t)sl_page_state[0x68]);

	/* Discard any residual keystroke in mailbox from before page switch */
	*(volatile uint8_t *)0x00823D7Cu = 0;"""

assert old_entry in txt, "old_entry not found in port.c"
txt = txt.replace(old_entry, new_entry, 1)

with open(port_path, "w", encoding="utf-8") as f:
    f.write(txt)

print("All 6 patches applied successfully to port.c!")

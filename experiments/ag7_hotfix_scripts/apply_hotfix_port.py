# HISTORICAL RECORD - do not run. This script was applied once to the AG7
# port.c to produce the hotfix builds; src/platform/sl6801/port.c already
# contains its result. Kept so the exact textual changes stay auditable.
import os

PORT_C = "port.c"

with open(PORT_C, "rb") as f:
    content = f.read()

# 1. Update flush_cb
old_flush = (
    b"\tif (sl_lcd_dev) sl_lcd_write(sl_lcd_dev, px, 0, &r);\r\n"
    b"\tlv_disp_flush_ready(drv);"
)
new_flush = (
    b"\tif (sl_lcd_dev) {\r\n"
    b"\t\tsl_lcd_write(sl_lcd_dev, px, 0, &r);\r\n"
    b"\t\t/* Wait for LCD SPI/DMA hardware transfer to finish before releasing buffer */\r\n"
    b"\t\tvolatile uint8_t *lcd_busy = (volatile uint8_t *)0x0081D46Au;\r\n"
    b"\t\tuint32_t timeout = 500000;\r\n"
    b"\t\twhile (*lcd_busy && --timeout) {\r\n"
    b"\t\t\t__asm volatile(\"nop\");\r\n"
    b"\t\t}\r\n"
    b"\t}\r\n"
    b"\tlv_disp_flush_ready(drv);"
)
assert old_flush in content, "old_flush not found in port.c"
content = content.replace(old_flush, new_flush, 1)

# 2. Update start()
old_start = (
    b"static int start(void) {\r\n"
    b"\tstatic lv_disp_draw_buf_t buf;\r\n"
    b"\tstatic lv_color_t b1[NOVA_W * 20];\r\n"
    b"\tstatic lv_disp_drv_t disp;\r\n"
    b"\tstatic lv_indev_drv_t kp;\r\n"
    b"\tlv_indev_t *indev;\r\n"
    b"\tnova_app_t app = { 0 };\r\n\r\n"
    b"\tstock_gui_pause(1);"
)
new_start = (
    b"static int start(void) {\r\n"
    b"\tstatic lv_disp_draw_buf_t buf;\r\n"
    b"\tstatic lv_color_t b1[NOVA_W * 20];\r\n"
    b"\tstatic lv_disp_drv_t disp;\r\n"
    b"\tstatic lv_indev_drv_t kp;\r\n"
    b"\tlv_indev_t *indev;\r\n"
    b"\tnova_app_t app = { 0 };\r\n\r\n"
    b"\t/* Discard any pending keystroke in mailbox from previous screens */\r\n"
    b"\t*(volatile uint8_t *)0x00823D7Cu = 0;\r\n\r\n"
    b"\tstock_gui_pause(1);"
)
assert old_start in content, "old_start not found in port.c"
content = content.replace(old_start, new_start, 1)

# 3. Update pump()
old_pump = (
    b"static void pump(void *timer) {\r\n"
    b"\t(void)timer;\r\n"
    b"\tif (st.reentry) return;\r\n"
    b"\tst.reentry = 1;\r\n\r\n"
    b"\tdiag_log(0x10, st.state, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11]);\r\n\r\n"
    b"\tswitch (st.state) {"
)
new_pump = (
    b"static void pump(void *timer) {\r\n"
    b"\t(void)timer;\r\n"
    b"\tif (st.reentry) return;\r\n"
    b"\tst.reentry = 1;\r\n\r\n"
    b"\tdiag_log(0x10, st.state, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11]);\r\n\r\n"
    b"\t/* Keep watchdog alive mask refreshed while NOVA is running */\r\n"
    b"\t*(volatile uint32_t *)0x0081D124u |= 0xFFu;\r\n\r\n"
    b"\tswitch (st.state) {"
)
assert old_pump in content, "old_pump not found in port.c"
content = content.replace(old_pump, new_pump, 1)

# 4. Update nova_entry()
old_entry = (
    b"\t/* 1. Call stock page24_init to ensure job queues & IPC are formatted and ViewTask is alerted */\r\n"
    b"\tsl_page24_init(from_page, arg1, ctrl_id);\r\n"
    b"\tdiag_log(0x02, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11], 0);\r\n\r\n"
    b"\t/* 2. Validate .noinit against this boot */"
)
new_entry = (
    b"\t/* 1. Call stock page24_init to ensure job queues & IPC are formatted and ViewTask is alerted */\r\n"
    b"\tsl_page24_init(from_page, arg1, ctrl_id);\r\n"
    b"\tdiag_log(0x02, (uint8_t)sl_page_state[10], (uint8_t)sl_page_state[11], 0);\r\n\r\n"
    b"\t/* Set active page ID and unlock physical keypad */\r\n"
    b"\tsl_page_state[10] = RECORDER_PAGE;   /* Ensure active page ID stays 24 for STOCK_PAGE_ACTIVE */\r\n"
    b"\tsl_page_state[0x68] = 0x5A;          /* Set page-ready flag: watch_key_work_process dispatches keys */\r\n"
    b"\t*(volatile uint8_t *)0x00823D7Cu = 0; /* Discard any stale keystroke in mailbox */\r\n\r\n"
    b"\t/* 2. Validate .noinit against this boot */"
)
assert old_entry in content, "old_entry not found in port.c"
content = content.replace(old_entry, new_entry, 1)

with open(PORT_C, "wb") as f:
    f.write(content)

print("port.c updated successfully!")

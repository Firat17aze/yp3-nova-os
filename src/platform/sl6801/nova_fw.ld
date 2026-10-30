/* NOVA OS AG7 Linker Script for Smartlink SL6801 (ARMv7-M Cortex-M4)
 * Flash layout: XIP window 0x00DA4000 (Flash offset 0x1A4000)
 * RAM layout:   0x0086B000 (size 0x5000, 20 KiB)
 * LVGL Heap:    Shares stock draw buffer area at 0x0081E880
 */
MEMORY
{
	XIP (rx)  : ORIGIN = 0x00DA4000, LENGTH = 0x58000
	RAM (rwx) : ORIGIN = 0x0086B000, LENGTH = 0x5000
}

/* Stock firmware symbols resolved from disassembly */
PROVIDE(sl_page24_init     = 0x00D04325); /* stock recorder init in switch_page (0xD0DD34) */
PROVIDE(sl_page_back       = 0x00D0E139); /* stock page_back / switch to previous page */
PROVIDE(sl_page_state      = 0x00823D05); /* stock page state base: +10=active/old, +11=new */
PROVIDE(sl_lcd_write       = 0x00D637AB); /* stock LCD flush routine */
PROVIDE(sl_lcd_dev         = 0x0081D3B4); /* opened "/dev/lcd" handle */
PROVIDE(sl_key_read        = 0x00D21111); /* stock keypad read_cb */
PROVIDE(sl_disp_def        = 0x0081D198); /* stock lv_disp_t* */
PROVIDE(sl_indev_drv       = 0x0081CDF8); /* stock lv_indev_drv_t */
PROVIDE(sl_lv_timer_create = 0x00D59021); /* stock lv_timer_create(cb, period, user_data) */

PROVIDE(sl_malloc          = 0x00009D51); /* ROM heap malloc */
PROVIDE(sl_free            = 0x00009E3D); /* ROM heap free */
PROVIDE(sl_heap_free       = 0x00009E89); /* ROM heap available bytes query */
PROVIDE(sl_f_open          = 0x00D777CD); /* FatFs open */
PROVIDE(sl_f_lseek         = 0x00D76C0B); /* FatFs lseek */
PROVIDE(sl_f_read          = 0x00D76855); /* FatFs read */
PROVIDE(sl_f_close         = 0x00D77C9D); /* FatFs close */
PROVIDE(sl_printf          = 0x000002B1); /* ROM printf */

PROVIDE(sl_media_cmd       = 0x00CFEBC9); /* MediaTask command (task 8) */
PROVIDE(sl_music_set_mode  = 0x00CFF261); /* stock player list mode */
PROVIDE(sl_music_set_index = 0x00CFF23D); /* stock player index */
PROVIDE(sl_media_info      = 0x00D40B59); /* decoder info (duration, elapsed) */
PROVIDE(sl_media           = 0x0081CF4C); /* MediaTask state */
PROVIDE(sl_music           = 0x0081BC84); /* stock music player state */
PROVIDE(sl_vol_type        = 0x00CFC5C5); /* volume output type */
PROVIDE(sl_vol_level       = 0x00CFC5A9); /* volume level */
PROVIDE(sl_vol_nv_save     = 0x00CFE79D); /* save volume to NV */
PROVIDE(sl_vol             = 0x0081BC30); /* volume levels table */

PROVIDE(sl_bt_open          = 0x00D923BD); /* BT power on */
PROVIDE(sl_bt_close         = 0x00D923E5); /* BT power off */
PROVIDE(sl_bt_inquiry_start = 0x00D92409); /* BT scan start */
PROVIDE(sl_bt_inquiry_stop  = 0x00D92429); /* BT scan stop */
PROVIDE(sl_bt_connect       = 0x00D9247D); /* BT connect */
PROVIDE(sl_bt_disconnect    = 0x00D924B1); /* BT disconnect */
PROVIDE(sl_bt_unpair        = 0x00D92449); /* BT unpair */
PROVIDE(sl_bt_mgr           = 0x0081BC0C); /* BT manager state */

PROVIDE(sl_like_refresh    = 0x00CFF0A9); /* refresh track like status */
PROVIDE(sl_like_toggle     = 0x00CFF355); /* toggle track like */

PROVIDE(sl_dwt_ctrl        = 0xE0001000); /* DWT control register */
PROVIDE(sl_dwt_cyccnt      = 0xE0001004); /* DWT cycle counter */

ENTRY(nova_entry)

SECTIONS
{
	.text : {
		KEEP(*(.text.nova_entry))
		*(.text*)
		*(.rodata*)
		. = ALIGN(4);
	} > XIP

	.data : {
		_sdata = .;
		*(.data*)
		. = ALIGN(4);
		_edata = .;
	} > RAM AT > XIP
	_sidata = LOADADDR(.data);

	.bss (NOLOAD) : {
		_sbss = .;
		*(.bss*)
		*(COMMON)
		. = ALIGN(4);
		_ebss = .;
		end = .;
	} > RAM

	.noinit (NOLOAD) : {
		*(.noinit*)
	} > RAM

	/DISCARD/ : {
		*(.ARM.exidx*)
	}
}

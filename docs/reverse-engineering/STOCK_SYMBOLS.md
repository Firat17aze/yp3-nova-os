# Stock symbols used by NOVA

Generated from [`src/platform/sl6801/nova_fw.ld`](../../src/platform/sl6801/nova_fw.ld).
Every address is specific to stock firmware **YP3 2.0.43** (verify your dump with
`tools/host/verify_stock.py`). Function addresses are listed without the Thumb bit;
the linker script adds it. Names were chosen by this project; the stock image has
no symbol table.

Level: `PROVEN_BINARY` for "this address is the function/variable the comment
describes", from disassembly and stock call sites. Behaviour when called from NOVA
is `UNVERIFIED`, except `sl_lcd_write`, `sl_page24_init` and `sl_lv_timer_create`,
which were exercised on hardware by D1/AG7 (`PROVEN_PHYSICAL` that they return
and, for the LCD, draw).

| Symbol | Address | Kind | Description |
|---|---|---|---|
| `sl_page24_init` | `0x00D04324` | function | stock recorder init in switch_page (0xD0DD34) |
| `sl_page_back` | `0x00D0E138` | function | stock page_back / switch to previous page |
| `sl_page_state` | `0x00823D04` | function | stock page state base: +10=active/old, +11=new |
| `sl_lcd_write` | `0x00D637AA` | function | stock LCD flush routine |
| `sl_lcd_dev` | `0x0081D3B4` | data | opened "/dev/lcd" handle |
| `sl_key_read` | `0x00D21110` | function | stock keypad read_cb |
| `sl_disp_def` | `0x0081D198` | data | stock lv_disp_t* |
| `sl_indev_drv` | `0x0081CDF8` | data | stock lv_indev_drv_t |
| `sl_lv_timer_create` | `0x00D59020` | function | stock lv_timer_create(cb, period, user_data) |
| `sl_malloc` | `0x00009D50` | function | ROM heap malloc |
| `sl_free` | `0x00009E3C` | function | ROM heap free |
| `sl_heap_free` | `0x00009E88` | function | ROM heap available bytes query |
| `sl_f_open` | `0x00D777CC` | function | FatFs open |
| `sl_f_lseek` | `0x00D76C0A` | function | FatFs lseek |
| `sl_f_read` | `0x00D76854` | function | FatFs read |
| `sl_f_close` | `0x00D77C9C` | function | FatFs close |
| `sl_printf` | `0x000002B0` | function | ROM printf |
| `sl_media_cmd` | `0x00CFEBC8` | function | MediaTask command (task 8) |
| `sl_music_set_mode` | `0x00CFF260` | function | stock player list mode |
| `sl_music_set_index` | `0x00CFF23C` | function | stock player index |
| `sl_media_info` | `0x00D40B58` | function | decoder info (duration, elapsed) |
| `sl_media` | `0x0081CF4C` | data | MediaTask state |
| `sl_music` | `0x0081BC84` | data | stock music player state |
| `sl_vol_type` | `0x00CFC5C4` | function | volume output type |
| `sl_vol_level` | `0x00CFC5A8` | function | volume level |
| `sl_vol_nv_save` | `0x00CFE79C` | function | save volume to NV |
| `sl_vol` | `0x0081BC30` | data | volume levels table |
| `sl_bt_open` | `0x00D923BC` | function | BT power on |
| `sl_bt_close` | `0x00D923E4` | function | BT power off |
| `sl_bt_inquiry_start` | `0x00D92408` | function | BT scan start |
| `sl_bt_inquiry_stop` | `0x00D92428` | function | BT scan stop |
| `sl_bt_connect` | `0x00D9247C` | function | BT connect |
| `sl_bt_disconnect` | `0x00D924B0` | function | BT disconnect |
| `sl_bt_unpair` | `0x00D92448` | function | BT unpair |
| `sl_bt_mgr` | `0x0081BC0C` | data | BT manager state |
| `sl_like_refresh` | `0x00CFF0A8` | function | refresh track like status |
| `sl_like_toggle` | `0x00CFF354` | function | toggle track like |
| `sl_dwt_ctrl` | `0xE0001000` | register | DWT control register |
| `sl_dwt_cyccnt` | `0xE0001004` | register | DWT cycle counter |

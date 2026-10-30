/* Host test for the SL6801 stock keypad driver pipeline, translation layer,
 * and complete end-to-end navigation across all 9 NOVA OS screens using only
 * the 4 real physical UI keys (raw 0x42, 0x43, 0x25, 0x45). */
#include "nova_test.h"
#include "ui/nova_ui.h"
#include <string.h>

/* ---- Stock SL6801 keypad pipeline model (proven from flash_run1.bin) ----
 *   - 0x8125C4: 20ms state machine (0x10@40ms, 0x30@<740ms rel, 0x40@740ms,
 *               0x60@1000ms+260ms, 0x50@>=740ms rel, 0x20 dbl-click for mode=1)
 *   - 0xCFC7A8: watch_key_work_process (filters 0x37/0x47 power, 0x38 keylock,
 *               and 0x45 long-press before calling 0xD21374)
 *   - 0xD21374: writes {raw, action, pending=1} to 0x823D7A..0x823D7C
 *   - 0xD21110: sl_key_read converts mailbox into (lv_indev_data_t){key, state}
 */
typedef struct {
	uint8_t mb_raw;       /* 0x823D7A */
	uint8_t mb_action;    /* 0x823D7B */
	uint8_t mb_pending;   /* 0x823D7C */
	int power_events;
	int keylock_events;
	int back_long_intercepted;
} stock_key_hw_t;

static stock_key_hw_t hw;
static lv_indev_t *test_indev;
static uint32_t sim_tick_ms;

/* Emulates 0xD21374: mailbox setter */
static void sl_mailbox_set(uint8_t raw, uint8_t action) {
	hw.mb_raw = raw;
	hw.mb_action = action;
	hw.mb_pending = 1;
}

/* Emulates 0xCFC7A8 (watch_key_work_process) in work state 1 (0x81BC30 == 1) */
static void sl_watch_key_work_process(uint8_t raw, uint8_t action) {
	if (raw == 0x37 || raw == 0x47) {
		hw.power_events++;
		return;   /* handled by power/backlight manager; never reaches 0xD21374 */
	}
	if (raw == 0x38) {
		if (action == 0x20 || action == 0x50) hw.keylock_events++;
		return;   /* handled by 0xCFE604; never reaches 0xD21374 */
	}
	if (raw == 0x45) {
		/* At 0xCFCE84: action 0x60 or (action & 0xEF) == 0x40 is intercepted */
		if (action == 0x40 || action == 0x50 || action == 0x60) {
			hw.back_long_intercepted++;
			return;
		}
		if (action == 0x10 || action == 0x30) {
			sl_mailbox_set(raw, action);
		}
		return;
	}
	if (raw == 0x42 || raw == 0x43 || raw == 0x25) {
		sl_mailbox_set(raw, action);
	}
}

/* Emulates 0xD21110 (sl_key_read) byte-for-byte */
static void sl_key_read_emul(lv_indev_drv_t *drv, lv_indev_data_t *d) {
	(void)drv;
	if (hw.mb_pending != 1) return;
	hw.mb_pending = 0;
	uint8_t raw = hw.mb_raw, act = hw.mb_action;
	struct { uint8_t raw, k10_30, k40, k60, k50; } tbl[] = {
		{ 0x45, 0x81, 0x82, 0x84, 0x83 },
		{ 0x42, 0x14, 0x85, 0x87, 0x86 },
		{ 0x43, 0x13, 0x88, 0x8A, 0x89 },
		{ 0x21, 0x0A, 0x8B, 0x8D, 0x8C },
		{ 0x34, 0x92, 0x93, 0x95, 0x94 },
		{ 0x22, 0x11, 0x96, 0x98, 0x97 },
		{ 0x20, 0x12, 0x99, 0x9B, 0x9A },
		{ 0x25, 0xA0, 0xA1, 0xA3, 0xA2 },
	};
	for (unsigned i = 0; i < sizeof tbl / sizeof tbl[0]; i++) {
		if (tbl[i].raw != raw) continue;
		if (act == 0x10) { d->key = tbl[i].k10_30; d->state = LV_INDEV_STATE_RELEASED; }
		else if (act == 0x30) { d->key = tbl[i].k10_30; d->state = LV_INDEV_STATE_PRESSED; }
		else if (act == 0x40) { d->key = tbl[i].k40; d->state = LV_INDEV_STATE_PRESSED; }
		else if (act == 0x60) { d->key = tbl[i].k60; d->state = LV_INDEV_STATE_PRESSED; }
		else if (act == 0x50) { d->key = tbl[i].k50; d->state = LV_INDEV_STATE_PRESSED; }
		return;
	}
}

/* Exact port.c keypad_read implementation under test */
static void port_keypad_read(lv_indev_drv_t *drv, lv_indev_data_t *d) {
	d->key = 0;
	d->state = LV_INDEV_STATE_RELEASED;
	sl_key_read_emul(drv, d);
	d->key = nova_key_translate_stock(d->key, &d->state);
}

static void step_lvgl(uint32_t ms) {
	sim_tick_ms += ms;
	lv_tick_inc(ms);
	lv_timer_handler();
	nova_ui_process();
}

/* Simulates a real physical short press (<740ms):
 * 1) 40ms press-start (action 0x10) -> LVGL tick
 * 2) short release (action 0x30) -> LVGL tick
 * 3) idle release tick (mb_pending == 0) -> LVGL tick */
static void press_short(uint8_t raw) {
	sl_watch_key_work_process(raw, 0x10);
	step_lvgl(40);
	sl_watch_key_work_process(raw, 0x30);
	step_lvgl(40);
	step_lvgl(40);
}

/* Simulates a real physical long press (>=740ms, with `repeats` 260ms ticks at 1000ms+):
 * 1) 40ms press-start (0x10)
 * 2) 740ms long-start (0x40)
 * 3) optional 1000ms+260ms long-repeats (0x60)
 * 4) long-release (0x50) + idle tick */
static void press_long(uint8_t raw, int repeats) {
	sl_watch_key_work_process(raw, 0x10);
	step_lvgl(40);
	sl_watch_key_work_process(raw, 0x40);
	step_lvgl(40);
	step_lvgl(40);
	for (int r = 0; r < repeats; r++) {
		sl_watch_key_work_process(raw, 0x60);
		step_lvgl(40);
		step_lvgl(40);
	}
	sl_watch_key_work_process(raw, 0x50);
	step_lvgl(40);
	step_lvgl(40);
}

/* ---- Dummy display & app backends for full UI navigation ---- */
static void dummy_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *px) {
	(void)area; (void)px;
	lv_disp_flush_ready(drv);
}

static int mock_vol = 50, mock_clk = 12 * 60, mock_fav = 0, mock_eq = 0, mock_exit_called = 0;
static int mock_bt_on = 0, mock_bt_scan = 0, mock_bt_conn_calls = 0, mock_bt_disc_calls = 0, mock_bt_forget_calls = 0;
static int mock_last_forget_idx = -1;
static nova_bt_dev_t mock_paired[2] = {
	{ NOVA_BT_CONNECTED, { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 }, 0x240404, "Fone BT 1" },
	{ 0, { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF }, 0x240404, "Caixa BT 2" },
};
static int mock_paired_n = 2;

static void cb_set_vol(int v) { mock_vol = v; }
static int cb_clk_get(void) { return mock_clk; }
static void cb_clk_set(int m) { mock_clk = m; }
static int cb_fav_get(void) { return mock_fav; }
static void cb_fav_toggle(void) { mock_fav ^= 1; }
static void cb_eq_set(int p) { mock_eq = p; }
static int cb_fav_list(uint16_t *out, int cap) {
	uint16_t ids[3] = { 0, 2, 4 };
	int n = cap < 3 ? cap : 3;
	for (int i = 0; i < n; i++) out[i] = ids[i];
	return n;
}
static void cb_exit(void) { mock_exit_called++; }

static int bt_en(void *c) { (void)c; return mock_bt_on; }
static void bt_set_en(void *c, int on) { (void)c; mock_bt_on = on; }
static int bt_rt(void *c) { (void)c; return mock_bt_on && mock_paired[0].state == NOVA_BT_CONNECTED; }
static int bt_ls(void *c, int paired, nova_bt_dev_t *out, int cap) {
	(void)c;
	if (!paired) return 0;
	int n = mock_paired_n < cap ? mock_paired_n : cap;
	for (int i = 0; i < n; i++) out[i] = mock_paired[i];
	return n;
}
static void bt_inq(void *c, int s) { (void)c; mock_bt_scan = s; }
static void bt_con(void *c, int paired, int idx) {
	(void)c;
	mock_bt_conn_calls++;
	if (paired && idx >= 0 && idx < mock_paired_n) mock_paired[idx].state = NOVA_BT_CONNECTED;
}
static void bt_dis(void *c) {
	(void)c;
	mock_bt_disc_calls++;
	mock_paired[0].state = 0;
}
static void bt_fgt(void *c, int idx) {
	(void)c;
	mock_bt_forget_calls++;
	mock_last_forget_idx = idx;
}
static const nova_bt_t mock_bt = {
	NULL, bt_en, bt_set_en, bt_rt, bt_ls, bt_inq, bt_con, bt_dis, bt_fgt
};

#define TEST_DB_REC_SIZE 542

/* Helper to build a synthetic 10-track DBROOT image in memory (542-byte layout:
 * +0 path[255], +255 name[255], +510 album[16], +526 artist[16]) */
static void build_test_db(uint8_t *buf, size_t count) {
	memset(buf, 0, count * TEST_DB_REC_SIZE);
	for (size_t i = 0; i < count; i++) {
		uint8_t *r = buf + i * TEST_DB_REC_SIZE;
		char path[64], name[32], artist[16], album[16];
		snprintf(path, sizeof path, "0:\\MUSICAS\\%c_Track_%02u.mp3", (char)('a' + (i % 5)), (unsigned)i);
		snprintf(name, sizeof name, "%c_Track_%02u.mp3", (char)('a' + (i % 5)), (unsigned)i);
		snprintf(album, sizeof album, "Album_%u", (unsigned)(i / 2));
		snprintf(artist, sizeof artist, "Artist_%u", (unsigned)(i / 3));
		memcpy(r + 0, path, strlen(path));
		memcpy(r + 255, name, strlen(name));
		memcpy(r + 510, album, strlen(album));
		memcpy(r + 526, artist, strlen(artist));
	}
}

static void test_translation_table(void) {
	lv_indev_state_t st;

	/* 1. Press-start (action 0x10 -> state RELEASED) must never emit a pressed key */
	st = LV_INDEV_STATE_RELEASED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_LEFT_SHORT, &st), 0u);
	CHECK_EQ(st, LV_INDEV_STATE_RELEASED);
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_ACT_SHORT, &st), 0u);
	CHECK_EQ(st, LV_INDEV_STATE_RELEASED);

	/* 2. Short releases (action 0x30 -> state PRESSED) */
	st = LV_INDEV_STATE_PRESSED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_LEFT_SHORT, &st), (uint32_t)LV_KEY_LEFT);
	CHECK_EQ(st, LV_INDEV_STATE_PRESSED);
	CHECK_EQ(nova_key_to_action(LV_KEY_LEFT), NOVA_ACT_NAV_PREV);

	st = LV_INDEV_STATE_PRESSED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_RIGHT_SHORT, &st), (uint32_t)LV_KEY_RIGHT);
	CHECK_EQ(st, LV_INDEV_STATE_PRESSED);
	CHECK_EQ(nova_key_to_action(LV_KEY_RIGHT), NOVA_ACT_NAV_NEXT);

	st = LV_INDEV_STATE_PRESSED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_ACT_SHORT, &st), (uint32_t)LV_KEY_ENTER);
	CHECK_EQ(st, LV_INDEV_STATE_PRESSED);
	CHECK_EQ(nova_key_to_action(LV_KEY_ENTER), NOVA_ACT_CONFIRM);

	st = LV_INDEV_STATE_PRESSED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_BACK_SHORT, &st), (uint32_t)LV_KEY_ESC);
	CHECK_EQ(st, LV_INDEV_STATE_PRESSED);
	CHECK_EQ(nova_key_to_action(LV_KEY_ESC), NOVA_ACT_BACK);

	/* 3. Long hold (0x40 @ 740ms) and repeat (0x60 @ 1000ms+260ms) */
	st = LV_INDEV_STATE_PRESSED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_LEFT_HOLD, &st), (uint32_t)NOVA_KEY_HOLD_LEFT);
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_LEFT_REPEAT, &st), (uint32_t)NOVA_KEY_HOLD_LEFT);
	CHECK_EQ(nova_key_to_action(NOVA_KEY_HOLD_LEFT), NOVA_ACT_PAGE_PREV);

	st = LV_INDEV_STATE_PRESSED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_RIGHT_HOLD, &st), (uint32_t)NOVA_KEY_HOLD_RIGHT);
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_RIGHT_REPEAT, &st), (uint32_t)NOVA_KEY_HOLD_RIGHT);
	CHECK_EQ(nova_key_to_action(NOVA_KEY_HOLD_RIGHT), NOVA_ACT_PAGE_NEXT);

	st = LV_INDEV_STATE_PRESSED;
	CHECK_EQ(nova_key_translate_stock(NOVA_STOCK_KEY_ACT_HOLD, &st), (uint32_t)LV_KEY_HOME);
	CHECK_EQ(st, LV_INDEV_STATE_PRESSED);
	CHECK_EQ(nova_key_to_action(LV_KEY_HOME), NOVA_ACT_OPTIONS);

	/* 4. Long-release (0x50) and raw 0x25 repeat (0xA3) must be suppressed to RELEASED/0 */
	uint32_t suppressed[] = {
		NOVA_STOCK_KEY_LEFT_LREL, NOVA_STOCK_KEY_RIGHT_LREL,
		NOVA_STOCK_KEY_ACT_LREL, NOVA_STOCK_KEY_ACT_REPEAT,
		NOVA_STOCK_KEY_BACK_LREL, NOVA_STOCK_KEY_BACK_REPEAT,
		0x8C, 0x8D, 0x93, 0x94, 0x95, 0x97, 0x9A
	};
	for (unsigned i = 0; i < sizeof suppressed / sizeof suppressed[0]; i++) {
		st = LV_INDEV_STATE_PRESSED;
		CHECK_EQ(nova_key_translate_stock(suppressed[i], &st), 0u);
		CHECK_EQ(st, LV_INDEV_STATE_RELEASED);
	}

	/* 5. Power (0x37/0x47), Keylock double-click (0x38), and Back long-press (0x45+0x40/0x60/0x50)
	 * are intercepted in watch_key_work_process before mailbox 0xD21374. */
	memset(&hw, 0, sizeof hw);
	sl_watch_key_work_process(0x37, 0x30);
	sl_watch_key_work_process(0x47, 0x40);
	CHECK_EQ(hw.power_events, 2);
	CHECK_EQ(hw.mb_pending, 0);

	sl_watch_key_work_process(0x38, 0x20);   /* double click */
	sl_watch_key_work_process(0x38, 0x50);   /* long release */
	CHECK_EQ(hw.keylock_events, 2);
	CHECK_EQ(hw.mb_pending, 0);

	sl_watch_key_work_process(0x45, 0x40);   /* back long start */
	sl_watch_key_work_process(0x45, 0x60);   /* back long repeat */
	sl_watch_key_work_process(0x45, 0x50);   /* back long release */
	CHECK_EQ(hw.back_long_intercepted, 3);
	CHECK_EQ(hw.mb_pending, 0);
}

static void test_end_to_end_navigation(void) {
	static lv_disp_draw_buf_t draw_buf;
	static lv_color_t buf1[NOVA_W * 20];
	static lv_disp_drv_t disp_drv;
	static lv_indev_drv_t indev_drv;
	static uint8_t db_raw[10 * TEST_DB_REC_SIZE];
	static uint8_t lib_storage[65536];
	static nova_lib_t lib;
	static nova_player_t player;
	static uint16_t queue[16];
	static nova_track_t order[16];
	nova_app_t app;

	lv_init();
	lv_disp_draw_buf_init(&draw_buf, buf1, NULL, NOVA_W * 20);
	lv_disp_drv_init(&disp_drv);
	disp_drv.hor_res = NOVA_W;
	disp_drv.ver_res = NOVA_H;
	disp_drv.flush_cb = dummy_flush;
	disp_drv.draw_buf = &draw_buf;
	CHECK(lv_disp_drv_register(&disp_drv) != NULL);

	lv_indev_drv_init(&indev_drv);
	indev_drv.type = LV_INDEV_TYPE_KEYPAD;
	indev_drv.read_cb = port_keypad_read;
	test_indev = lv_indev_drv_register(&indev_drv);
	CHECK(test_indev != NULL);
	lv_group_set_default(lv_group_create());
	lv_indev_set_group(test_indev, lv_group_get_default());

	build_test_db(db_raw, 10);
	CHECK_EQ(nova_lib_build(&lib, db_raw, sizeof db_raw, lib_storage, sizeof lib_storage), 0);
	CHECK_EQ(lib.track_count, 10);
	nova_player_init(&player, &lib, NULL, queue, order);

	memset(&app, 0, sizeof app);
	app.lib = &lib;
	app.player = &player;
	app.volume = mock_vol;
	app.set_volume = cb_set_vol;
	app.clock_minutes = cb_clk_get;
	app.clock_set = cb_clk_set;
	app.bt = &mock_bt;
	app.fav_get = cb_fav_get;
	app.fav_toggle = cb_fav_toggle;
	app.eq_set = cb_eq_set;
	app.fav_list = cb_fav_list;
	app.exit_request = cb_exit;

	nova_ui_init(&app);
	step_lvgl(20);

	/* Starts on Home at IT_SONGS (1) since no track is playing yet */
	CHECK(nova_ui_top_screen() == &nova_scr_home);
	CHECK_EQ(nova_ui_depth(), 1);
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);   /* IT_SONGS */

	/* 1. Enter Tracks screen using short press on raw 0x25 (0xA0 -> LV_KEY_ENTER) */
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_tracks);
	CHECK_EQ(nova_ui_depth(), 2);
	CHECK_EQ(nova_ui_top_entry()->state[0], 0);   /* row 0 = "Tocar aleatório" */

	/* Navigate down 1 row at a time using short press on raw 0x43 (0x13 -> LV_KEY_RIGHT) */
	press_short(0x43);
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);   /* track row 1 (impossible before fix!) */
	press_short(0x43);
	CHECK_EQ(nova_ui_top_entry()->state[0], 2);   /* track row 2 */
	/* Navigate up 1 row using short press on raw 0x42 (0x14 -> LV_KEY_LEFT) */
	press_short(0x42);
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);
	/* Page-down using long press on raw 0x43 (0x88 -> LV_KEY_NEXT) */
	press_long(0x43, 0);
	CHECK(nova_ui_top_entry()->state[0] > 2);
	/* Page-up using long press on raw 0x42 (0x85 -> LV_KEY_PREV) */
	press_long(0x42, 0);
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);

	/* 2. Start playing selected track with short press on raw 0x25 (0xA0 -> LV_KEY_ENTER) */
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_now);
	CHECK_EQ(nova_ui_depth(), 3);
	CHECK_EQ(player.playing, 1);

	/* 3. Now Playing controls with physical buttons:
	 * - Short raw 0x25 (0xA0): toggle play/pause
	 * - Short raw 0x43 (0x13) / 0x42 (0x14): next / prev track
	 * - Long raw 0x43 (0x88) / 0x42 (0x85): volume +5 / -5
	 * - Long raw 0x25 (0xA1): toggle favorite & enter seek/options mode
	 */
	press_short(0x25);
	CHECK_EQ(player.playing, 0);
	press_short(0x25);
	CHECK_EQ(player.playing, 1);

	uint16_t t0 = nova_player_track(&player);
	press_short(0x43);   /* next track */
	uint16_t t1 = nova_player_track(&player);
	CHECK(t1 != t0);
	press_short(0x42);   /* prev track */
	CHECK_EQ(nova_player_track(&player), t0);

	int v0 = mock_vol;
	press_long(0x43, 1); /* hold + 1 repeat -> +10% volume */
	CHECK_EQ(mock_vol, v0 + 10);
	press_long(0x42, 0); /* hold -> -5% volume */
	CHECK_EQ(mock_vol, v0 + 5);

	/* Long raw 0x25 (0xA1): toggles favorite and enters Seek/Options mode (state[0]=1) */
	CHECK_EQ(mock_fav, 0);
	press_long(0x25, 2); /* even with repeats (0xA3) and long release (0xA2), triggers ONCE! */
	CHECK_EQ(mock_fav, 1);
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);

	/* In Seek/Options mode: short 0x43 seeks +10s, short 0x42 seeks -10s,
	 * long 0x42 toggles shuffle, long 0x43 cycles repeat */
	press_short(0x43);
	CHECK(player.pos_ms >= 10000);
	press_short(0x42);
	CHECK(player.pos_ms < 10000);
	CHECK_EQ(player.shuffle, 0);
	press_long(0x42, 0);
	CHECK_EQ(player.shuffle, 1);
	press_long(0x42, 0);
	CHECK_EQ(player.shuffle, 0);
	uint8_t r0 = player.repeat;
	press_long(0x43, 0);
	CHECK(player.repeat != r0);

	/* Long raw 0x25 (0xA1) exits Seek/Options mode back to Normal mode (state[0]=0) */
	press_long(0x25, 0);
	CHECK_EQ(nova_ui_top_entry()->state[0], 0);

	/* Short raw 0x45 (0x81 -> LV_KEY_ESC) pops Now Playing -> Tracks -> Home */
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_tracks);
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_home);
	CHECK_EQ(nova_ui_depth(), 1);

	/* Global play/pause from Home via long raw 0x25 (0xA1 -> LV_KEY_HOME) */
	CHECK_EQ(player.playing, 1);
	press_long(0x25, 0);
	CHECK_EQ(player.playing, 0);
	press_long(0x25, 0);
	CHECK_EQ(player.playing, 1);

	/* 4. Navigate Home to Artists (IT_ARTISTS = 2), open artist, open track, pop back */
	while (nova_ui_top_entry()->state[0] != 2) press_short(0x43);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_groups);
	press_short(0x43);
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_tracks);
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_groups);
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_home);

	/* 5. Navigate Home to Favorites (IT_FAVORITES = 4), select row 1, play, pop back */
	while (nova_ui_top_entry()->state[0] != 4) press_short(0x43);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_favorites);
	press_short(0x43);
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_now);
	press_short(0x45);
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_home);

	/* 6. Navigate Home to Search (IT_SEARCH = 5), pick 'a' with 4-button picker,
	 * switch to results with long raw 0x25 (0xA1), play result, pop back */
	while (nova_ui_top_entry()->state[0] != 5) press_short(0x43);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_search);
	press_short(0x25);   /* inserts 'a' (kpos=0) and runs search (3 artists + 10 tracks) */
	press_long(0x25, 0); /* switches to results list (mode=1) */
	press_short(0x43);   /* move down in results list to row 1 (Artist hit, idx < s.na=3) */
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);
	press_short(0x25);   /* open selected Artist result -> Artist's tracks screen */
	CHECK(nova_ui_top_screen() == &nova_scr_tracks);
	press_short(0x45);   /* pop back to Search results */
	CHECK(nova_ui_top_screen() == &nova_scr_search);
	press_short(0x43);   /* row 2 (Artist hit) */
	press_short(0x43);   /* row 3 (first Track hit, idx == s.na=3) */
	CHECK_EQ(nova_ui_top_entry()->state[0], 3);
	press_short(0x25);   /* play selected Track result -> Now Playing */
	CHECK(nova_ui_top_screen() == &nova_scr_now);
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_search);
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_home);

	/* 7. Navigate Home to Settings (IT_SETTINGS = 7), step rows with raw 0x43 short,
	 * adjust EQ, open Bluetooth, navigate paired devices, unpair with long press,
	 * open Clock, adjust hour & minute, save & exit */
	while (nova_ui_top_entry()->state[0] != 7) press_short(0x43);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_settings);
	CHECK_EQ(nova_ui_top_entry()->state[0], 0);   /* S_THEME */

	/* Move down to S_EQ (row 4) using short raw 0x43 (0x13 -> LV_KEY_RIGHT) */
	for (int i = 0; i < 4; i++) press_short(0x43);
	CHECK_EQ(nova_ui_top_entry()->state[0], 4);   /* S_EQ */
	press_short(0x25);                            /* EQ +1 */
	CHECK_EQ(mock_eq, 1);
	press_long(0x25, 0);                          /* EQ -1 */
	CHECK_EQ(mock_eq, 0);

	/* Move to S_BLUETOOTH (row 5) and enter */
	press_short(0x43);
	CHECK_EQ(nova_ui_top_entry()->state[0], 5);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_bt);
	CHECK_EQ(mock_bt_on, 0);
	press_short(0x25);   /* toggle BT on */
	CHECK_EQ(mock_bt_on, 1);

	/* Move down across paired devices using short raw 0x43 WITHOUT triggering unpair! */
	press_short(0x43);   /* row 1: paired[0] */
	CHECK_EQ(nova_ui_top_entry()->state[0], 1);
	CHECK_EQ(mock_bt_forget_calls, 0);
	press_short(0x43);   /* row 2: paired[1] */
	CHECK_EQ(nova_ui_top_entry()->state[0], 2);
	CHECK_EQ(mock_bt_forget_calls, 0);

	/* Long raw 0x25 (0xA1 -> LV_KEY_HOME) unpairs paired[1] */
	press_long(0x25, 0);
	CHECK_EQ(mock_bt_forget_calls, 1);
	CHECK_EQ(mock_last_forget_idx, 1);

	/* Pop Bluetooth back to Settings */
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_settings);

	/* Move to S_CLOCK (row 6) and enter */
	press_short(0x43);
	CHECK_EQ(nova_ui_top_entry()->state[0], 6);
	press_short(0x25);
	CHECK(nova_ui_top_screen() == &nova_scr_clock);
	mock_clk = 12 * 60;
	press_short(0x43);   /* hour +1 -> 13 */
	press_short(0x25);   /* switch field to minutes */
	press_long(0x43, 0); /* minutes +5 -> 05 */
	press_short(0x45);   /* ESC saves clock (13:05) and pops back to Settings */
	CHECK(nova_ui_top_screen() == &nova_scr_settings);
	CHECK_EQ(mock_clk, 13 * 60 + 5);

	/* 8. Pop Settings -> Home, then press Back (raw 0x45) on Home to exit to Stock OS */
	press_short(0x45);
	CHECK(nova_ui_top_screen() == &nova_scr_home);
	CHECK_EQ(mock_exit_called, 0);
	press_short(0x45);
	CHECK_EQ(mock_exit_called, 1);
}

int main(void) {
	RUN(test_translation_table);
	RUN(test_end_to_end_navigation);
	return nova_test_report();
}

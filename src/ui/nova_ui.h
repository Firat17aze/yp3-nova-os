/* nova_ui — NOVA OS screen stack, key routing and shared widgets (128x160).
 *
 * Only the top screen exists as LVGL objects; screens below are rebuilt from
 * their saved state on pop, which keeps lv_mem usage flat on the device.
 * Keys arrive as LV_EVENT_KEY on a per-screen sink object and are queued, so
 * a handler may replace the screen without deleting the object LVGL is
 * still dispatching to.
 */
#ifndef NOVA_UI_H
#define NOVA_UI_H

#include "lvgl.h"
#include "nova_theme.h"
#include "nova_fonts.h"
#include "../app/nova_lib.h"
#include "../app/nova_player.h"
#include "nova_bt.h"

#define NOVA_W 128
#define NOVA_H 160
#define NOVA_STATUS_H 16

typedef struct {
	nova_lib_t *lib;
	nova_player_t *player;
	void (*set_volume)(int percent);   /* optional */
	int volume;                        /* 0..100 */
	int (*clock_minutes)(void);        /* minutes since midnight, or -1; optional */
	void (*clock_set)(int minutes);    /* set software clock; optional */
	const nova_bt_t *bt;               /* optional Bluetooth backend */
	int  (*fav_get)(void);             /* current track liked? optional */
	void (*fav_toggle)(void);          /* toggle current track like (persists) */
	void (*eq_set)(int preset);        /* 0..6, applies live; optional */
	int  (*fav_list)(uint16_t *out, int cap);  /* liked track ids; optional */
	int  eq_preset;                    /* NOVA-tracked current preset */
	void (*exit_request)(void);        /* back at the root screen; optional (device: return to stock UI) */
} nova_app_t;

extern nova_app_t nova_app;

typedef struct nova_entry nova_entry_t;

typedef struct {
	void (*build)(nova_entry_t *e, lv_obj_t *root);
	/* Returns 1 when the key was consumed; unconsumed ESC/BACKSPACE pop. */
	int (*key)(nova_entry_t *e, uint32_t key);
	void (*tick)(nova_entry_t *e);     /* ~every 100 ms, optional */
	void (*leave)(nova_entry_t *e);    /* before objects are deleted, optional */
} nova_screen_t;

struct nova_entry {
	const nova_screen_t *scr;
	intptr_t arg;
	int32_t state[4];                  /* survives push/pop (cursor, top, ...) */
};

void nova_ui_init(nova_app_t *app);
void nova_ui_push(const nova_screen_t *s, intptr_t arg);
void nova_ui_pop(void);
/* Rebuilds the top screen, e.g. after a theme change. */
void nova_ui_rebuild(void);
/* Call from the main loop after lv_timer_handler(). */
void nova_ui_process(void);

/* ---- shared widgets ---- */

/* Screen-wide background + status bar with title; returns the root content area. */
lv_obj_t *nova_ui_status(lv_obj_t *root, const char *title);
lv_obj_t *nova_ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text);
/* Formats n with '.' thousands separators. */
void nova_ui_fmt_count(char *dst, size_t cap, uint32_t n);
void nova_ui_fmt_time(char *dst, size_t cap, uint32_t ms);
/* Deterministic pair of cover colours from a text. */
void nova_ui_cover_colors(const char *seed, lv_color_t *a, lv_color_t *b);

/* Virtual list: a fixed set of row objects over `count` items. */
#define NOVA_VLIST_MAX_ROWS 8

typedef void (*nova_row_fn)(nova_entry_t *e, int idx, char *l1, char *l2, size_t cap, const char **icon);

typedef struct {
	nova_entry_t *e;
	nova_row_fn row;
	int count, rows, row_h, two_line;
	int32_t *cursor, *top;             /* point into e->state */
	lv_obj_t *box, *bar;
	lv_obj_t *row_obj[NOVA_VLIST_MAX_ROWS];
	lv_obj_t *icon[NOVA_VLIST_MAX_ROWS], *l1[NOVA_VLIST_MAX_ROWS], *l2[NOVA_VLIST_MAX_ROWS];
} nova_vlist_t;

void nova_vlist_create(nova_vlist_t *v, nova_entry_t *e, lv_obj_t *parent, lv_coord_t y, lv_coord_t h,
		int two_line, int count, nova_row_fn row);
void nova_vlist_set_count(nova_vlist_t *v, int count);
/* Handles UP/DOWN/LEFT/RIGHT (item step) and PREV/NEXT (page step). Returns 1 if consumed. */
int nova_vlist_key(nova_vlist_t *v, uint32_t key);
void nova_vlist_refresh(nova_vlist_t *v);

/* ---- SL6801 stock keypad translation layer (proven from 0xD21110 & 0xCFC7A8) ----
 * Physical buttons reaching sl_key_read (0xD21110) via 0xD21374 (0x823D7A..0x823D7C):
 *   - GPIO raw 0x42 (left):  short=0x14, hold(740ms)=0x85, repeat(1000ms+260ms)=0x87, lrel=0x86
 *   - GPIO raw 0x43 (right): short=0x13, hold(740ms)=0x88, repeat(1000ms+260ms)=0x8A, lrel=0x89
 *   - ADC  raw 0x25 (mode):  short=0xA0, hold(740ms)=0xA1, repeat(1000ms+260ms)=0xA3, lrel=0xA2
 *   - ADC  raw 0x45 (back):  short=0x81 (long 0x82..0x84 intercepted at 0xCFCE84 in state 1)
 *   - ADC  raw 0x38 (dbl):   mode=1, intercepted at 0xCFE604 (keylock), never reaches sl_key_read
 *   - PMU  raw 0x37/0x47:    onoff/power, handled at 0xCFC8F4, never reaches sl_key_read
 *   - Raw 0x21 (enter), 0x22 (up), 0x20 (down), 0x34 (0x92 record) are absent from HW tables.
 */
enum {
	NOVA_STOCK_KEY_LEFT_SHORT   = 0x14,
	NOVA_STOCK_KEY_LEFT_HOLD    = 0x85,
	NOVA_STOCK_KEY_LEFT_LREL    = 0x86,
	NOVA_STOCK_KEY_LEFT_REPEAT  = 0x87,
	NOVA_STOCK_KEY_RIGHT_SHORT  = 0x13,
	NOVA_STOCK_KEY_RIGHT_HOLD   = 0x88,
	NOVA_STOCK_KEY_RIGHT_LREL   = 0x89,
	NOVA_STOCK_KEY_RIGHT_REPEAT = 0x8A,
	NOVA_STOCK_KEY_BACK_SHORT   = 0x81,
	NOVA_STOCK_KEY_BACK_HOLD    = 0x82,
	NOVA_STOCK_KEY_BACK_LREL    = 0x83,
	NOVA_STOCK_KEY_BACK_REPEAT  = 0x84,
	NOVA_STOCK_KEY_ACT_SHORT    = 0xA0,
	NOVA_STOCK_KEY_ACT_HOLD     = 0xA1,
	NOVA_STOCK_KEY_ACT_LREL     = 0xA2,
	NOVA_STOCK_KEY_ACT_REPEAT   = 0xA3,
	NOVA_STOCK_KEY_REC_SHORT    = 0x92,

	/* Translated hold/repeat directional keys (< 0x20, distinct from LV_KEY_PREV/NEXT
	 * which LVGL 8.0.2 indev_keypad_proc intercepts for group focus navigation). */
	NOVA_KEY_HOLD_LEFT          = 0x15,
	NOVA_KEY_HOLD_RIGHT         = 0x16,
};

typedef enum {
	NOVA_ACT_NONE = 0,
	NOVA_ACT_NAV_PREV,     /* short left (0x14) or up: previous item / field */
	NOVA_ACT_NAV_NEXT,     /* short right (0x13) or down: next item / field */
	NOVA_ACT_PAGE_PREV,    /* hold/repeat left (0x85/0x87): page up / vol- / step- */
	NOVA_ACT_PAGE_NEXT,    /* hold/repeat right (0x88/0x8A): page down / vol+ / step+ */
	NOVA_ACT_CONFIRM,      /* short raw 0x25 (0xA0): confirm / select / play-pause */
	NOVA_ACT_OPTIONS,      /* hold raw 0x25 (0xA1): options / context / fav / mode */
	NOVA_ACT_BACK,         /* short raw 0x45 (0x81): back / exit to stock */
	NOVA_ACT_PLAY_PAUSE,   /* explicit play/pause toggle */
} nova_action_t;

/* Translates (stock_key, *io_state) from sl_key_read into an LVGL key and updates *io_state.
 * Suppresses press-start (state==RELEASED), long-release (0x50) and non-repeating hold tails. */
uint32_t nova_key_translate_stock(uint32_t stock_key, lv_indev_state_t *io_state);
nova_action_t nova_key_to_action(uint32_t lv_key);
void nova_ui_inject_key(uint32_t lv_key);
const nova_screen_t *nova_ui_top_screen(void);
nova_entry_t *nova_ui_top_entry(void);
int nova_ui_depth(void);

/* ---- screens ---- */
extern const nova_screen_t nova_scr_home, nova_scr_tracks, nova_scr_groups,
	nova_scr_now, nova_scr_settings, nova_scr_search, nova_scr_bt, nova_scr_favorites, nova_scr_clock;

/* nova_scr_tracks arg: source of the track list */
enum { NOVA_SRC_ALL = 0, NOVA_SRC_ARTIST = 0x10000, NOVA_SRC_ALBUM = 0x20000, NOVA_SRC_KIND = 0xF0000 };
/* nova_scr_groups arg */
enum { NOVA_GROUP_ARTISTS, NOVA_GROUP_ALBUMS };

/* Starts playback of a queue and opens Now Playing. */
void nova_ui_play(const uint16_t *ids, uint16_t n, uint16_t start, int shuffle);

#endif

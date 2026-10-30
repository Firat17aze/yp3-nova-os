#include "nova_ui.h"
#include <stdio.h>
#include <string.h>

nova_app_t nova_app;

#define STACK_MAX 12
static nova_entry_t stack[STACK_MAX];
static int depth;
static lv_obj_t *cur_root, *status_clock, *status_play;

#define KEYQ 16
static uint32_t keyq[KEYQ];
static int kq_n;
static uint32_t last_tick;

static void sink_cb(lv_event_t *ev) {
	if (kq_n < KEYQ) keyq[kq_n++] = lv_event_get_key(ev);
}

static void build_top(void) {
	nova_entry_t *e = &stack[depth - 1];
	lv_obj_t *old = cur_root, *sink;
	lv_obj_t *scr = lv_obj_create(NULL);
	const nova_palette_t *p = nova_theme();
	status_clock = status_play = NULL;
	lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
	/* flat: a bg->surface gradient is under one RGB565 step and shows as a hard band */
	lv_obj_set_style_bg_color(scr, p->bg, 0);
	lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
	sink = lv_obj_create(scr);   /* invisible focus target for the keypad */
	lv_obj_remove_style_all(sink);
	lv_obj_set_size(sink, 0, 0);
	lv_obj_add_event_cb(sink, sink_cb, LV_EVENT_KEY, NULL);
	lv_group_add_obj(lv_group_get_default(), sink);
	lv_group_focus_obj(sink);
	cur_root = scr;
	/* drop the old screen before building: two screens at once do not fit the 20 KB device heap */
	lv_scr_load(scr);
	if (old) lv_obj_del(old);
	e->scr->build(e, scr);
}

static void leave_top(void) {
	if (depth && stack[depth - 1].scr->leave) stack[depth - 1].scr->leave(&stack[depth - 1]);
}

void nova_ui_init(nova_app_t *app) {
	nova_app = *app;
	depth = 0;
	nova_ui_push(&nova_scr_home, 0);
}

void nova_ui_push(const nova_screen_t *s, intptr_t arg) {
	if (depth == STACK_MAX) return;
	leave_top();
	memset(&stack[depth], 0, sizeof stack[depth]);
	stack[depth].scr = s;
	stack[depth].arg = arg;
	depth++;
	build_top();
}

void nova_ui_pop(void) {
	if (depth <= 1) return;
	leave_top();
	depth--;
	build_top();
}

void nova_ui_rebuild(void) {
	leave_top();
	build_top();
}

void nova_ui_play(const uint16_t *ids, uint16_t n, uint16_t start, int shuffle) {
	nova_player_t *pl = nova_app.player;
	if (!n) return;
	if (shuffle) {
		nova_player_set_shuffle(pl, 1);
		/* random start; shuffle_select inside set_queue consumes it from the cycle */
		start = (uint16_t)(nova_pcg32_bounded(&pl->shuf.rng, n));
	} else if (pl->shuffle) {
		nova_player_set_shuffle(pl, 0);
	}
	nova_player_set_queue(pl, ids, n, start);
	/* reuse Now Playing if it is already on top of the stack */
	if (stack[depth - 1].scr == &nova_scr_now) nova_ui_rebuild();
	else nova_ui_push(&nova_scr_now, 0);
}

static void status_update(void) {
	char b[16];
	int m = nova_app.clock_minutes ? nova_app.clock_minutes() : -1;
	if (!status_clock) return;
	if (m < 0) lv_snprintf(b, sizeof b, "--:--");
	else lv_snprintf(b, sizeof b, "%02d:%02d", m / 60 % 24, m % 60);
	lv_label_set_text(status_clock, b);
	lv_label_set_text(status_play, nova_player_track(nova_app.player) == NOVA_NO_TRACK ? "" :
		nova_app.player->playing ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
}

void nova_ui_inject_key(uint32_t lv_key) {
	if (lv_key && kq_n < KEYQ) keyq[kq_n++] = lv_key;
}

const nova_screen_t *nova_ui_top_screen(void) {
	return depth > 0 ? stack[depth - 1].scr : NULL;
}

nova_entry_t *nova_ui_top_entry(void) {
	return depth > 0 ? &stack[depth - 1] : NULL;
}

int nova_ui_depth(void) {
	return depth;
}

uint32_t nova_key_translate_stock(uint32_t stock_key, lv_indev_state_t *io_state) {
	if (!io_state || *io_state != LV_INDEV_STATE_PRESSED) {
		if (io_state) *io_state = LV_INDEV_STATE_RELEASED;
		return 0;
	}
	switch (stock_key) {
	/* GPIO raw 0x42 (Left): short -> LV_KEY_LEFT, hold(740ms)/repeat(260ms) -> NOVA_KEY_HOLD_LEFT */
	case NOVA_STOCK_KEY_LEFT_SHORT:
		return LV_KEY_LEFT;
	case NOVA_STOCK_KEY_LEFT_HOLD:
	case NOVA_STOCK_KEY_LEFT_REPEAT:
		return NOVA_KEY_HOLD_LEFT;

	/* GPIO raw 0x43 (Right): short -> LV_KEY_RIGHT, hold(740ms)/repeat(260ms) -> NOVA_KEY_HOLD_RIGHT */
	case NOVA_STOCK_KEY_RIGHT_SHORT:
		return LV_KEY_RIGHT;
	case NOVA_STOCK_KEY_RIGHT_HOLD:
	case NOVA_STOCK_KEY_RIGHT_REPEAT:
		return NOVA_KEY_HOLD_RIGHT;

	/* ADC raw 0x25 (Action/Mode): short -> LV_KEY_ENTER (confirm), hold(740ms) -> LV_KEY_HOME (options) */
	case NOVA_STOCK_KEY_ACT_SHORT:
	case LV_KEY_ENTER:
		return LV_KEY_ENTER;
	case NOVA_STOCK_KEY_ACT_HOLD:
	case 0x8B: /* synthetic raw 0x21 hold */
		return LV_KEY_HOME;

	/* ADC raw 0x45 (Back): short -> LV_KEY_ESC (long press is swallowed at 0xCFCE84 in state 1) */
	case NOVA_STOCK_KEY_BACK_SHORT:
	case NOVA_STOCK_KEY_BACK_HOLD:
	case LV_KEY_ESC:
		return LV_KEY_ESC;

	/* Synthetic / simulator directional & media codes */
	case LV_KEY_UP:
		return LV_KEY_UP;
	case 0x96:
	case 0x98:
		return NOVA_KEY_HOLD_LEFT;
	case LV_KEY_DOWN:
		return LV_KEY_DOWN;
	case 0x99:
	case 0x9B:
		return NOVA_KEY_HOLD_RIGHT;
	case NOVA_STOCK_KEY_REC_SHORT:
		return ' ';

	/* Long-release (0x50) and non-repeating hold tails (0xA3, 0x83, 0x84, etc.) must not re-fire */
	case NOVA_STOCK_KEY_LEFT_LREL:
	case NOVA_STOCK_KEY_RIGHT_LREL:
	case NOVA_STOCK_KEY_ACT_LREL:
	case NOVA_STOCK_KEY_ACT_REPEAT:
	case NOVA_STOCK_KEY_BACK_LREL:
	case NOVA_STOCK_KEY_BACK_REPEAT:
	default:
		if (stock_key >= 0x80 || stock_key == 0) {
			*io_state = LV_INDEV_STATE_RELEASED;
			return 0;
		}
		return stock_key;
	}
}

nova_action_t nova_key_to_action(uint32_t lv_key) {
	switch (lv_key) {
	case LV_KEY_LEFT:
	case LV_KEY_UP:
		return NOVA_ACT_NAV_PREV;
	case LV_KEY_RIGHT:
	case LV_KEY_DOWN:
		return NOVA_ACT_NAV_NEXT;
	case NOVA_KEY_HOLD_LEFT:
	case LV_KEY_PREV:
		return NOVA_ACT_PAGE_PREV;
	case NOVA_KEY_HOLD_RIGHT:
	case LV_KEY_NEXT:
		return NOVA_ACT_PAGE_NEXT;
	case LV_KEY_ENTER:
		return NOVA_ACT_CONFIRM;
	case LV_KEY_HOME:
		return NOVA_ACT_OPTIONS;
	case LV_KEY_ESC:
	case LV_KEY_BACKSPACE:
		return NOVA_ACT_BACK;
	case ' ':
		return NOVA_ACT_PLAY_PAUSE;
	default:
		return NOVA_ACT_NONE;
	}
}

void nova_ui_process(void) {
	uint32_t now = lv_tick_get();
	for (int i = 0; i < kq_n; i++) {
		nova_entry_t *e = &stack[depth - 1];
		uint32_t k = keyq[i];
		int used = e->scr->key ? e->scr->key(e, k) : 0;
		if (!used && (k == LV_KEY_HOME || k == ' ')) {
			if (nova_app.player && nova_player_track(nova_app.player) != NOVA_NO_TRACK) {
				nova_player_toggle(nova_app.player);
				status_update();
			}
		} else if (!used && (k == LV_KEY_ESC || k == LV_KEY_BACKSPACE)) {
			if (depth > 1) {
				nova_ui_pop();
			} else if (nova_app.exit_request) {
				kq_n = 0;
				nova_app.exit_request();   /* tears NOVA down: touch nothing afterwards */
				return;
			}
		}
	}
	kq_n = 0;
	if (now - last_tick >= 100) {
		uint32_t dt = last_tick ? now - last_tick : 0;
		last_tick = now;
		nova_player_tick(nova_app.player, dt);
		if (stack[depth - 1].scr->tick) stack[depth - 1].scr->tick(&stack[depth - 1]);
		status_update();
	}
}

/* ---- widgets ---- */

lv_obj_t *nova_ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text) {
	lv_obj_t *l = lv_label_create(parent);
	lv_obj_set_style_text_font(l, font, 0);
	lv_obj_set_style_text_color(l, color, 0);
	lv_label_set_text(l, text);
	return l;
}

lv_obj_t *nova_ui_status(lv_obj_t *root, const char *title) {
	const nova_palette_t *p = nova_theme();
	lv_obj_t *bar = lv_obj_create(root), *t, *batt;
	lv_obj_remove_style_all(bar);
	lv_obj_set_size(bar, NOVA_W, NOVA_STATUS_H);
	t = nova_ui_label(bar, &nova_font_10, p->text_dim, title);
	lv_obj_set_size(t, 70, lv_font_get_line_height(&nova_font_10));
	lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
	lv_obj_align(t, LV_ALIGN_LEFT_MID, 6, 0);
	batt = nova_ui_label(bar, &nova_font_10, p->text_dim, LV_SYMBOL_BATTERY_3);
	lv_obj_align(batt, LV_ALIGN_RIGHT_MID, -5, 0);
	status_clock = nova_ui_label(bar, &nova_font_10, p->text, "00:00");
	lv_obj_align_to(status_clock, batt, LV_ALIGN_OUT_LEFT_MID, -4, 0);
	status_play = nova_ui_label(bar, &nova_font_10, p->accent, "");
	lv_obj_align(status_play, LV_ALIGN_RIGHT_MID, -56, 0);
	status_update();
	return bar;
}

void nova_ui_fmt_count(char *dst, size_t cap, uint32_t n) {
	if (n >= 1000) lv_snprintf(dst, cap, "%u.%03u", (unsigned)(n / 1000), (unsigned)(n % 1000));
	else lv_snprintf(dst, cap, "%u", (unsigned)n);
}

void nova_ui_fmt_time(char *dst, size_t cap, uint32_t ms) {
	uint32_t s = ms / 1000;
	lv_snprintf(dst, cap, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

void nova_ui_cover_colors(const char *seed, lv_color_t *a, lv_color_t *b) {
	uint32_t h = 2166136261u;
	while (*seed) h = (h ^ (uint8_t)*seed++) * 16777619u;
	*a = lv_color_hsv_to_rgb((uint16_t)(h % 360), 70, 85);
	*b = lv_color_hsv_to_rgb((uint16_t)((h % 360 + 40 + (h >> 16) % 80) % 360), 80, 45);
}

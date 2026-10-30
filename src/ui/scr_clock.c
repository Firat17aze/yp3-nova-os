/* Software clock adjuster (no RTC): LEFT/RIGHT pick field, UP/DOWN change, ESC saves. */
#include "nova_ui.h"
#include <stdio.h>

static lv_obj_t *lbl_h, *lbl_m;
static int hh, mm, field;   /* field 0=hour 1=min; e->state[0] unused */

static void paint(void) {
	const nova_palette_t *p = nova_theme();
	char b[8];
	lv_snprintf(b, sizeof b, "%02d", hh); lv_label_set_text(lbl_h, b);
	lv_snprintf(b, sizeof b, "%02d", mm); lv_label_set_text(lbl_m, b);
	lv_obj_set_style_text_color(lbl_h, field == 0 ? p->accent : p->text, 0);
	lv_obj_set_style_text_color(lbl_m, field == 1 ? p->accent : p->text, 0);
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	const nova_palette_t *p = nova_theme();
	int cur = nova_app.clock_minutes ? nova_app.clock_minutes() : 12 * 60;
	lv_obj_t *colon;
	if (cur < 0) cur = 12 * 60;
	hh = cur / 60; mm = cur % 60; field = 0;
	nova_ui_status(root, "Relógio");
	lbl_h = nova_ui_label(root, &nova_font_20, p->text, "00");
	lv_obj_align(lbl_h, LV_ALIGN_CENTER, -24, -6);
	colon = nova_ui_label(root, &nova_font_20, p->text, ":");
	lv_obj_align(colon, LV_ALIGN_CENTER, 0, -8);
	lbl_m = nova_ui_label(root, &nova_font_20, p->text, "00");
	lv_obj_align(lbl_m, LV_ALIGN_CENTER, 24, -6);
	lv_obj_t *hint = nova_ui_label(root, &nova_font_10, p->text_dim, "Esq/Dir ajusta · OK campo · Voltar salva");
	lv_obj_set_width(hint, NOVA_W - 8);
	lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -6);
	paint();
}

static int key(nova_entry_t *e, uint32_t k) {
	switch (k) {
	case LV_KEY_ENTER:
		field = !field;
		break;
	case LV_KEY_RIGHT:
	case LV_KEY_UP:
		if (field == 0) hh = (hh + 1) % 24;
		else mm = (mm + 1) % 60;
		break;
	case LV_KEY_LEFT:
	case LV_KEY_DOWN:
		if (field == 0) hh = (hh + 23) % 24;
		else mm = (mm + 59) % 60;
		break;
	case NOVA_KEY_HOLD_RIGHT:
	case LV_KEY_NEXT:
		if (field == 0) hh = (hh + 4) % 24;
		else mm = (mm + 5) % 60;
		break;
	case NOVA_KEY_HOLD_LEFT:
	case LV_KEY_PREV:
		if (field == 0) hh = (hh + 20) % 24;
		else mm = (mm + 55) % 60;
		break;
	case LV_KEY_HOME:
		if (nova_app.clock_set) nova_app.clock_set(hh * 60 + mm);
		nova_ui_pop();
		return 1;
	case LV_KEY_ESC: case LV_KEY_BACKSPACE:
		if (nova_app.clock_set) nova_app.clock_set(hh * 60 + mm);
		return 0;   /* let the stack pop */
	default: return 0;
	}
	paint();
	return 1;
}

const nova_screen_t nova_scr_clock = { build, key, NULL, NULL };

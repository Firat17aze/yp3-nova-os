#include "nova_ui.h"

#define BAR_W 2

void nova_vlist_create(nova_vlist_t *v, nova_entry_t *e, lv_obj_t *parent, lv_coord_t y, lv_coord_t h,
		int two_line, int count, nova_row_fn row) {
	const nova_palette_t *p = nova_theme();
	v->e = e;
	v->row = row;
	v->count = count;
	v->two_line = two_line;
	v->row_h = two_line ? 29 : 21;
	v->rows = h / v->row_h;
	if (v->rows > NOVA_VLIST_MAX_ROWS) v->rows = NOVA_VLIST_MAX_ROWS;
	v->cursor = &e->state[0];
	v->top = &e->state[1];

	v->box = lv_obj_create(parent);
	lv_obj_remove_style_all(v->box);
	lv_obj_set_pos(v->box, 0, y);
	lv_obj_set_size(v->box, NOVA_W, h);
	lv_obj_clear_flag(v->box, LV_OBJ_FLAG_SCROLLABLE);

	for (int r = 0; r < v->rows; r++) {
		lv_obj_t *o = lv_obj_create(v->box);
		lv_obj_remove_style_all(o);
		lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
		lv_obj_set_pos(o, 3, r * v->row_h);
		lv_obj_set_size(o, NOVA_W - 6 - BAR_W, v->row_h - 1);
		lv_obj_set_style_radius(o, 7, 0);
		lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_HOR, 0);
		v->row_obj[r] = o;
		v->icon[r] = nova_ui_label(o, &nova_font_12, p->text_dim, "");
		lv_obj_align(v->icon[r], LV_ALIGN_LEFT_MID, 5, 0);
		v->l1[r] = nova_ui_label(o, two_line ? &nova_font_12 : &nova_font_12, p->text, "");
		v->l2[r] = two_line ? nova_ui_label(o, &nova_font_10, p->text_dim, "") : NULL;
	}

	v->bar = lv_obj_create(v->box);
	lv_obj_remove_style_all(v->bar);
	lv_obj_set_style_bg_color(v->bar, p->accent, 0);
	lv_obj_set_style_bg_opa(v->bar, LV_OPA_70, 0);
	lv_obj_set_style_radius(v->bar, 1, 0);
	nova_vlist_refresh(v);
}

void nova_vlist_set_count(nova_vlist_t *v, int count) {
	v->count = count;
	if (*v->cursor >= count) *v->cursor = count ? count - 1 : 0;
	if (*v->top > *v->cursor) *v->top = *v->cursor;
	nova_vlist_refresh(v);
}

static void style_row(nova_vlist_t *v, int r, int sel, int has_icon) {
	const nova_palette_t *p = nova_theme();
	lv_obj_t *o = v->row_obj[r];
	lv_coord_t x = has_icon ? 21 : 7, w = NOVA_W - 6 - BAR_W - x - 5;
	lv_color_t white = lv_color_white();
	lv_obj_set_style_bg_opa(o, sel ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
	lv_obj_set_style_bg_color(o, p->accent, 0);
	lv_obj_set_style_bg_grad_color(o, p->accent2, 0);
	lv_obj_set_style_text_color(v->l1[r], sel ? white : p->text, 0);
	lv_obj_set_style_text_color(v->icon[r], sel ? white : p->accent, 0);
	lv_label_set_long_mode(v->l1[r], sel ? LV_LABEL_LONG_SCROLL_CIRCULAR : LV_LABEL_LONG_DOT);
	lv_obj_set_size(v->l1[r], w, lv_font_get_line_height(&nova_font_12));   /* one line: DOT would wrap */
	if (v->two_line) {
		lv_obj_set_style_text_color(v->l2[r], sel ? lv_color_mix(white, p->accent, 210) : p->text_dim, 0);
		lv_label_set_long_mode(v->l2[r], LV_LABEL_LONG_DOT);
		lv_obj_set_size(v->l2[r], w, lv_font_get_line_height(&nova_font_10));
		lv_obj_set_pos(v->l1[r], x, 1);
		lv_obj_set_pos(v->l2[r], x, 15);
	} else {
		lv_obj_align(v->l1[r], LV_ALIGN_LEFT_MID, x, 0);
	}
}

void nova_vlist_refresh(nova_vlist_t *v) {
	char a[96], b[96];
	int32_t *cur = v->cursor, *top = v->top;
	if (*cur < *top) *top = *cur;
	if (*cur >= *top + v->rows) *top = *cur - v->rows + 1;
	if (*top > v->count - v->rows) *top = v->count - v->rows;
	if (*top < 0) *top = 0;
	for (int r = 0; r < v->rows; r++) {
		int idx = *top + r;
		const char *icon = NULL;
		if (idx >= v->count) {
			lv_obj_add_flag(v->row_obj[r], LV_OBJ_FLAG_HIDDEN);
			continue;
		}
		lv_obj_clear_flag(v->row_obj[r], LV_OBJ_FLAG_HIDDEN);
		a[0] = b[0] = 0;
		v->row(v->e, idx, a, b, sizeof a, &icon);
		lv_label_set_text(v->icon[r], icon ? icon : "");
		lv_label_set_text(v->l1[r], a);
		if (v->l2[r]) lv_label_set_text(v->l2[r], b);
		style_row(v, r, idx == *cur, icon != NULL);
	}
	if (v->count > v->rows) {
		lv_coord_t h = lv_obj_get_height(v->box), th = h * v->rows / v->count;
		if (th < 10) th = 10;
		lv_obj_clear_flag(v->bar, LV_OBJ_FLAG_HIDDEN);
		lv_obj_set_size(v->bar, BAR_W, th);
		lv_obj_set_pos(v->bar, NOVA_W - BAR_W - 1, (h - th) * *top / (v->count - v->rows));
	} else {
		lv_obj_add_flag(v->bar, LV_OBJ_FLAG_HIDDEN);
	}
}

int nova_vlist_key(nova_vlist_t *v, uint32_t key) {
	int32_t c = *v->cursor;
	if (!v->count) return 0;
	switch (key) {
	case LV_KEY_UP:
	case LV_KEY_LEFT:
		c = c ? c - 1 : v->count - 1;
		break;
	case LV_KEY_DOWN:
	case LV_KEY_RIGHT:
		c = c + 1 < v->count ? c + 1 : 0;
		break;
	case LV_KEY_END:
		c = v->count - 1;
		break;
	case NOVA_KEY_HOLD_LEFT:
	case LV_KEY_PREV:
		c = c - v->rows < 0 ? 0 : c - v->rows;
		break;
	case NOVA_KEY_HOLD_RIGHT:
	case LV_KEY_NEXT:
		c = c + v->rows >= v->count ? v->count - 1 : c + v->rows;
		break;
	default:
		return 0;
	}
	/* page jumps keep the cursor's screen row */
	if (key == NOVA_KEY_HOLD_LEFT || key == NOVA_KEY_HOLD_RIGHT || key == LV_KEY_PREV || key == LV_KEY_NEXT)
		*v->top += c - *v->cursor;
	*v->cursor = c;
	nova_vlist_refresh(v);
	return 1;
}

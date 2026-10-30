/* Procedural icons for glyphs the LVGL symbol font lacks (search, artist, album). */
#include "nova_icons.h"

static lv_obj_t *part(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
	lv_obj_t *o = lv_obj_create(parent);
	lv_obj_remove_style_all(o);
	lv_obj_set_pos(o, x, y);
	lv_obj_set_size(o, w, h);
	lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
	return o;
}

static void fill(lv_obj_t *o, lv_color_t c, lv_opa_t opa) {
	lv_obj_set_style_bg_color(o, c, 0);
	lv_obj_set_style_bg_opa(o, opa, 0);
}

lv_obj_t *nova_icon(lv_obj_t *parent, nova_icon_t kind, lv_coord_t s, lv_color_t color, lv_color_t hole) {
	lv_obj_t *box = lv_obj_create(parent), *o;
	lv_coord_t t = s / 9 < 2 ? 2 : s / 9;
	lv_obj_remove_style_all(box);
	lv_obj_set_size(box, s, s);
	lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
	switch (kind) {
	case NOVA_ICON_SEARCH: {
		static lv_point_t pts[2];   /* shared: all search icons in one screen use the same size */
		lv_coord_t d = s * 64 / 100;
		o = part(box, 0, 0, d, d);
		lv_obj_set_style_border_color(o, color, 0);
		lv_obj_set_style_border_width(o, t, 0);
		lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
		pts[0].x = d * 85 / 100; pts[0].y = d * 85 / 100;
		pts[1].x = s - t / 2 - 1; pts[1].y = s - t / 2 - 1;
		o = lv_line_create(box);
		lv_line_set_points(o, pts, 2);
		lv_obj_set_style_line_width(o, t + 1, 0);
		lv_obj_set_style_line_color(o, color, 0);
		lv_obj_set_style_line_rounded(o, true, 0);
		break;
	}
	case NOVA_ICON_ARTIST:
		fill(part(box, s * 29 / 100, s * 4 / 100, s * 42 / 100, s * 42 / 100), color, LV_OPA_COVER);
		fill(part(box, s * 10 / 100, s * 54 / 100, s * 80 / 100, s * 80 / 100), color, LV_OPA_COVER);
		break;
	case NOVA_ICON_ALBUM:
		fill(part(box, 0, 0, s, s), color, LV_OPA_COVER);
		o = part(box, s * 22 / 100, s * 22 / 100, s * 56 / 100, s * 56 / 100);
		lv_obj_set_style_border_color(o, hole, 0);
		lv_obj_set_style_border_width(o, 1, 0);
		lv_obj_set_style_border_opa(o, LV_OPA_50, 0);
		fill(part(box, s * 40 / 100, s * 40 / 100, s * 20 / 100, s * 20 / 100), hole, LV_OPA_COVER);
		break;
	}
	return box;
}

/* Favorite mark: two round lobes + a tapered base. No canvas/transform (safe on 8.0.2). */
lv_obj_t *nova_icon_heart(lv_obj_t *parent, lv_coord_t s, lv_color_t color, int filled) {
	lv_obj_t *box = lv_obj_create(parent), *o;
	lv_coord_t d = s * 58 / 100;
	lv_opa_t opa = filled ? LV_OPA_COVER : LV_OPA_40;
	lv_obj_remove_style_all(box);
	lv_obj_set_size(box, s, s);
	lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
	/* base: a square whose bottom corners are fully rounded -> a downward bulge */
	o = lv_obj_create(box);
	lv_obj_remove_style_all(o);
	lv_obj_set_size(o, s * 72 / 100, s * 72 / 100);
	lv_obj_align(o, LV_ALIGN_BOTTOM_MID, 0, 0);
	lv_obj_set_style_radius(o, s * 30 / 100, 0);
	lv_obj_set_style_bg_color(o, color, 0);
	lv_obj_set_style_bg_opa(o, opa, 0);
	/* two lobes on top */
	for (int i = 0; i < 2; i++) {
		o = lv_obj_create(box);
		lv_obj_remove_style_all(o);
		lv_obj_set_size(o, d, d);
		lv_obj_set_pos(o, i ? s - d : 0, 0);
		lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
		lv_obj_set_style_bg_color(o, color, 0);
		lv_obj_set_style_bg_opa(o, opa, 0);
	}
	return box;
}

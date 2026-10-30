/* Now Playing: generated cover, title/artist, progress and transport. */
#include "nova_ui.h"
#include "nova_icons.h"

#include <stdio.h>

static struct {
	lv_obj_t *cover, *title, *artist, *fill, *knob, *t_pos, *t_dur;
	lv_obj_t *shuf, *rep, *play, *vol, *heart;
	int liked;
	uint16_t shown;
	uint32_t vol_until;
} s;

#define BAR_X 8
#define BAR_W 112

static void refresh_heart(void) {
	const nova_palette_t *p = nova_theme();
	if (!s.heart) return;
	lv_obj_clean(s.heart);
	s.liked = nova_app.fav_get ? nova_app.fav_get() : 0;
	if (nova_player_track(nova_app.player) != NOVA_NO_TRACK)
		lv_obj_center(nova_icon_heart(s.heart, 13, s.liked ? p->accent : p->text_dim, 1));
}

static void fill_track(void) {
	const nova_palette_t *p = nova_theme();
	nova_lib_t *lib = nova_app.lib;
	uint16_t t = nova_player_track(nova_app.player);
	char a[96], b[64];
	lv_color_t c1, c2;
	s.shown = t;
	if (t == NOVA_NO_TRACK) {
		lv_label_set_text(s.title, "Nada tocando");
		lv_label_set_text(s.artist, "Escolha uma música");
		return;
	}
	nova_lib_title(lib, t, a, sizeof a);
	lv_label_set_text(s.title, a);
	nova_lib_artist(lib, t, a, sizeof a);
	nova_lib_album(lib, t, b, sizeof b);
	nova_ui_cover_colors(b[0] ? b : a, &c1, &c2);
	lv_obj_set_style_bg_color(s.cover, c1, 0);
	lv_obj_set_style_bg_grad_color(s.cover, c2, 0);
	lv_obj_set_style_shadow_color(s.cover, c1, 0);
	if (b[0] && a[0]) {
		char line[136];
		lv_snprintf(line, sizeof line, "%s · %s", a, b);
		lv_label_set_text(s.artist, line);
	} else {
		lv_label_set_text(s.artist, a[0] ? a : (b[0] ? b : "Desconhecido"));
	}
	refresh_heart();
	(void)p;
}

static void fill_state(void) {
	const nova_palette_t *p = nova_theme();
	nova_player_t *pl = nova_app.player;
	char b[16];
	lv_coord_t w = pl->dur_ms ? (lv_coord_t)((uint64_t)BAR_W * pl->pos_ms / pl->dur_ms) : 0;
	if (nova_player_track(pl) != s.shown) fill_track();
	lv_obj_set_width(s.fill, w);
	lv_obj_set_x(s.knob, BAR_X + w - 3);
	nova_ui_fmt_time(b, sizeof b, pl->pos_ms);
	lv_label_set_text(s.t_pos, b);
	b[0] = '-';
	nova_ui_fmt_time(b + 1, sizeof b - 1, pl->dur_ms > pl->pos_ms ? pl->dur_ms - pl->pos_ms : 0);
	lv_label_set_text(s.t_dur, b);
	lv_label_set_text(s.play, pl->playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
	lv_obj_set_style_text_color(s.shuf, pl->shuffle ? p->accent : p->text_dim, 0);
	lv_obj_set_style_text_color(s.rep, pl->repeat ? p->accent : p->text_dim, 0);
	lv_label_set_text(s.rep, pl->repeat == NOVA_REPEAT_ONE ? LV_SYMBOL_LOOP "1" : LV_SYMBOL_LOOP);
	if (s.vol_until && lv_tick_get() > s.vol_until) {
		lv_obj_add_flag(s.vol, LV_OBJ_FLAG_HIDDEN);
		s.vol_until = 0;
	}
}

static lv_obj_t *box(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h, lv_color_t c) {
	lv_obj_t *o = lv_obj_create(parent);
	lv_obj_remove_style_all(o);
	lv_obj_set_pos(o, x, y);
	lv_obj_set_size(o, w, h);
	lv_obj_set_style_bg_color(o, c, 0);
	lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
	lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
	return o;
}

static lv_obj_t *centered(lv_obj_t *root, const lv_font_t *f, lv_color_t c, lv_coord_t y, int scroll) {
	lv_obj_t *l = nova_ui_label(root, f, c, "");
	lv_obj_set_size(l, 118, lv_font_get_line_height(f));
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
	lv_label_set_long_mode(l, scroll ? LV_LABEL_LONG_SCROLL_CIRCULAR : LV_LABEL_LONG_DOT);
	lv_obj_set_pos(l, 5, y);
	return l;
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	const nova_palette_t *p = nova_theme();
	lv_obj_t *o, *track;
	nova_ui_status(root, "Tocando");

	s.heart = lv_obj_create(root);
	lv_obj_remove_style_all(s.heart);
	lv_obj_set_size(s.heart, 16, 16);
	lv_obj_set_pos(s.heart, NOVA_W - 22, 20);
	lv_obj_clear_flag(s.heart, LV_OBJ_FLAG_SCROLLABLE);

	s.cover = box(root, 34, 20, 60, 60, p->surface);
	lv_obj_set_style_radius(s.cover, 10, 0);
	lv_obj_set_style_bg_grad_dir(s.cover, LV_GRAD_DIR_VER, 0);
	lv_obj_set_style_shadow_width(s.cover, 14, 0);
	lv_obj_set_style_shadow_opa(s.cover, LV_OPA_50, 0);
	lv_obj_set_style_shadow_ofs_y(s.cover, 3, 0);
	o = nova_icon(s.cover, NOVA_ICON_ALBUM, 26, lv_color_white(), lv_color_black());
	lv_obj_set_style_opa(o, LV_OPA_60, 0);
	lv_obj_center(o);

	s.title = centered(root, &nova_font_14, p->text, 86, 1);
	s.artist = centered(root, &nova_font_10, p->text_dim, 104, 0);

	track = box(root, BAR_X, 122, BAR_W, 3, p->line);
	lv_obj_set_style_radius(track, 1, 0);
	s.fill = box(track, 0, 0, 0, 3, p->accent);
	lv_obj_set_style_bg_grad_color(s.fill, p->accent2, 0);
	lv_obj_set_style_bg_grad_dir(s.fill, LV_GRAD_DIR_HOR, 0);
	s.knob = box(root, BAR_X - 3, 120, 7, 7, lv_color_white());
	lv_obj_set_style_radius(s.knob, LV_RADIUS_CIRCLE, 0);
	s.t_pos = nova_ui_label(root, &nova_font_10, p->text_dim, "");
	lv_obj_set_pos(s.t_pos, BAR_X, 127);
	s.t_dur = nova_ui_label(root, &nova_font_10, p->text_dim, "");
	lv_obj_set_width(s.t_dur, 50);
	lv_obj_set_style_text_align(s.t_dur, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_pos(s.t_dur, BAR_X + BAR_W - 50, 127);

	s.shuf = nova_ui_label(root, &nova_font_12, p->text_dim, LV_SYMBOL_SHUFFLE);
	lv_obj_set_pos(s.shuf, 8, 143);
	o = nova_ui_label(root, &nova_font_12, p->text, LV_SYMBOL_PREV);
	lv_obj_set_pos(o, 32, 143);
	o = box(root, 52, 139, 24, 20, p->accent);
	lv_obj_set_style_radius(o, 10, 0);
	lv_obj_set_style_bg_grad_color(o, p->accent2, 0);
	lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_HOR, 0);
	s.play = nova_ui_label(o, &nova_font_12, lv_color_white(), "");
	lv_obj_center(s.play);
	o = nova_ui_label(root, &nova_font_12, p->text, LV_SYMBOL_NEXT);
	lv_obj_set_pos(o, 84, 143);
	s.rep = nova_ui_label(root, &nova_font_12, p->text_dim, LV_SYMBOL_LOOP);
	lv_obj_set_pos(s.rep, 102, 143);

	s.vol = box(root, 24, 50, 80, 20, p->surface);
	lv_obj_set_style_radius(s.vol, 10, 0);
	lv_obj_set_style_bg_opa(s.vol, LV_OPA_90, 0);
	nova_ui_label(s.vol, &nova_font_10, p->text, "");
	lv_obj_center(lv_obj_get_child(s.vol, 0));
	lv_obj_add_flag(s.vol, LV_OBJ_FLAG_HIDDEN);
	s.vol_until = 0;

	s.shown = NOVA_NO_TRACK - 1;
	fill_track();
	fill_state();
}

static void banner(const char *txt) {
	lv_label_set_text(lv_obj_get_child(s.vol, 0), txt);
	lv_obj_center(lv_obj_get_child(s.vol, 0));
	lv_obj_clear_flag(s.vol, LV_OBJ_FLAG_HIDDEN);
	s.vol_until = lv_tick_get() + 1200;
}

static void volume(int d) {
	char b[24];
	int v = nova_app.volume + d;
	nova_app.volume = v < 0 ? 0 : v > 100 ? 100 : v;
	if (nova_app.set_volume) nova_app.set_volume(nova_app.volume);
	lv_snprintf(b, sizeof b, LV_SYMBOL_VOLUME_MAX "  %d%%", nova_app.volume);
	banner(b);
}

/* e->state[0]: 0 = normal (short L/R = prev/next, hold L/R = vol -/+),
 *              1 = options/seek (short L/R = seek -/+10s, hold L = shuffle, hold R = repeat).
 * LV_KEY_HOME (hold raw 0x25, 0xA1) toggles favorite on entry to options mode and switches modes. */
static int key(nova_entry_t *e, uint32_t k) {
	nova_player_t *pl = nova_app.player;
	int opt = e->state[0] != 0;
	switch (k) {
	case LV_KEY_ENTER: case ' ':
		nova_player_toggle(pl);
		break;
	case LV_KEY_HOME:
		if (!opt) {
			if (nova_app.fav_toggle && nova_player_track(pl) != NOVA_NO_TRACK) {
				nova_app.fav_toggle();
				refresh_heart();
			}
			e->state[0] = 1;
			banner("Modo: Busca/Opções");
		} else {
			e->state[0] = 0;
			banner("Modo: Faixa/Vol");
		}
		fill_state();
		return 1;
	case 'f': case 'F':
		if (nova_app.fav_toggle && nova_player_track(pl) != NOVA_NO_TRACK) {
			nova_app.fav_toggle();
			refresh_heart();
		}
		return 1;
	case LV_KEY_LEFT:
		if (opt) nova_player_seek(pl, -10000);
		else nova_player_prev(pl);
		break;
	case LV_KEY_RIGHT:
		if (opt) nova_player_seek(pl, 10000);
		else nova_player_next(pl);
		break;
	case NOVA_KEY_HOLD_LEFT:
	case LV_KEY_PREV:
		if (opt) nova_player_set_shuffle(pl, !pl->shuffle);
		else volume(-5);
		break;
	case NOVA_KEY_HOLD_RIGHT:
	case LV_KEY_NEXT:
		if (opt) nova_player_cycle_repeat(pl);
		else volume(5);
		break;
	case LV_KEY_UP: volume(5); break;
	case LV_KEY_DOWN: volume(-5); break;
	case 's': case 'S': nova_player_set_shuffle(pl, !pl->shuffle); break;
	case 'r': case 'R': nova_player_cycle_repeat(pl); break;
	case ',': nova_player_seek(pl, -10000); break;
	case '.': nova_player_seek(pl, 10000); break;
	default: return 0;
	}
	fill_state();
	return 1;
}

static void tick(nova_entry_t *e) {
	fill_state();
}

const nova_screen_t nova_scr_now = { build, key, tick, NULL };

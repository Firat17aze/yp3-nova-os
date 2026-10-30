/* Home: one large tile at a time (carousel), page dots and a mini player. */
#include "nova_ui.h"
#include "nova_icons.h"
#include <stdio.h>

enum { IT_NOW, IT_SONGS, IT_ARTISTS, IT_ALBUMS, IT_FAVORITES, IT_SEARCH, IT_SHUFFLE, IT_SETTINGS, IT_COUNT };

static const char *const names[IT_COUNT] = {
	"Tocando agora", "Músicas", "Artistas", "Álbuns", "Favoritos", "Buscar", "Aleatório", "Ajustes",
};

static struct {
	int items[IT_COUNT], n;
	lv_obj_t *hero, *disc, *title, *sub, *dots[IT_COUNT], *mini_t, *mini_bar;
} h;

static int pos_of(nova_entry_t *e) {
	for (int i = 0; i < h.n; i++)
		if (h.items[i] == e->state[0]) return i;
	return -1;
}

static void anim_x(void *o, int32_t v) {
	lv_obj_set_style_translate_x(o, (lv_coord_t)v, 0);
}

static void anim_opa(void *o, int32_t v) {
	lv_obj_set_style_opa(o, (lv_opa_t)v, 0);
}

static void show(nova_entry_t *e, int dir) {
	const nova_palette_t *p = nova_theme();
	int it = e->state[0];
	char sub[80], n[16];
	lv_obj_clean(h.disc);
	if (it == IT_ARTISTS) lv_obj_center(nova_icon(h.disc, NOVA_ICON_ARTIST, 26, lv_color_white(), p->accent));
	else if (it == IT_ALBUMS) lv_obj_center(nova_icon(h.disc, NOVA_ICON_ALBUM, 28, lv_color_white(), p->accent));
	else if (it == IT_SEARCH) lv_obj_center(nova_icon(h.disc, NOVA_ICON_SEARCH, 26, lv_color_white(), p->accent));
	else {
		static const char *const sym[IT_COUNT] = { LV_SYMBOL_PLAY, LV_SYMBOL_AUDIO, 0, 0,
			LV_SYMBOL_LIST, 0, LV_SYMBOL_SHUFFLE, LV_SYMBOL_SETTINGS };
		lv_obj_t *l = nova_ui_label(h.disc, &nova_font_20, lv_color_white(), sym[it]);
		lv_obj_center(l);
	}
	lv_label_set_text(h.title, names[it]);
	switch (it) {
	case IT_NOW:
		nova_lib_title(nova_app.lib, nova_player_track(nova_app.player), sub, sizeof sub);
		break;
	case IT_SONGS: nova_ui_fmt_count(n, sizeof n, nova_app.lib->track_count); lv_snprintf(sub, sizeof sub, "%s faixas", n); break;
	case IT_ARTISTS: nova_ui_fmt_count(n, sizeof n, nova_app.lib->artist_count); lv_snprintf(sub, sizeof sub, "%s artistas", n); break;
	case IT_ALBUMS: nova_ui_fmt_count(n, sizeof n, nova_app.lib->album_count); lv_snprintf(sub, sizeof sub, "%s álbuns", n); break;
	case IT_FAVORITES: lv_snprintf(sub, sizeof sub, "Músicas curtidas"); break;
	case IT_SEARCH: lv_snprintf(sub, sizeof sub, "Músicas e artistas"); break;
	case IT_SHUFFLE: lv_snprintf(sub, sizeof sub, "Misturar a biblioteca"); break;
	default: lv_snprintf(sub, sizeof sub, "Tema %s", p->name); break;
	}
	lv_label_set_text(h.sub, sub);
	for (int i = 0; i < h.n; i++) {
		int on = h.items[i] == e->state[0];
		lv_obj_set_width(h.dots[i], on ? 10 : 4);
		lv_obj_set_style_bg_color(h.dots[i], on ? p->accent : p->line, 0);
	}
	if (dir) {
		lv_anim_t a;
		lv_anim_init(&a);
		lv_anim_set_var(&a, h.hero);
		lv_anim_set_time(&a, 180);
		lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
		lv_anim_set_values(&a, dir * 28, 0);
		lv_anim_set_exec_cb(&a, anim_x);
		lv_anim_start(&a);
		lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
		lv_anim_set_exec_cb(&a, anim_opa);
		lv_anim_start(&a);
	}
}

static void mini_update(void) {
	nova_player_t *pl = nova_app.player;
	if (!h.mini_bar) return;
	lv_obj_set_width(h.mini_bar, pl->dur_ms ? (lv_coord_t)(116ull * pl->pos_ms / pl->dur_ms) : 0);
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	const nova_palette_t *p = nova_theme();
	int has_track = nova_player_track(nova_app.player) != NOVA_NO_TRACK;
	lv_obj_t *dots;
	h.n = 0;
	for (int i = 0; i < IT_COUNT; i++)
		if (i != IT_NOW || has_track) h.items[h.n++] = i;
	/* state[0] holds the item id, so the selection survives "Tocando agora" appearing */
	if (!e->state[1]) e->state[0] = has_track ? IT_NOW : IT_SONGS, e->state[1] = 1;
	if (pos_of(e) < 0) e->state[0] = h.items[0];

	nova_ui_status(root, "NOVA");

	h.hero = lv_obj_create(root);
	lv_obj_remove_style_all(h.hero);
	lv_obj_set_size(h.hero, NOVA_W, 104);
	lv_obj_set_pos(h.hero, 0, 18);
	lv_obj_clear_flag(h.hero, LV_OBJ_FLAG_SCROLLABLE);

	/* glow as two translucent rings: LVGL 8.0.2 shadows on full circles leave a 1 px seam */
	for (int i = 0; i < 2; i++) {
		lv_obj_t *g = lv_obj_create(h.hero);
		lv_obj_remove_style_all(g);
		lv_obj_set_size(g, 62 + 12 - 6 * i, 62 + 12 - 6 * i);
		lv_obj_align(g, LV_ALIGN_TOP_MID, 0, 3 * i);   /* concentric with the disc */
		lv_obj_set_style_radius(g, LV_RADIUS_CIRCLE, 0);
		lv_obj_set_style_bg_color(g, p->accent, 0);
		lv_obj_set_style_bg_opa(g, i ? LV_OPA_20 : LV_OPA_10, 0);
	}

	h.disc = lv_obj_create(h.hero);
	lv_obj_remove_style_all(h.disc);
	lv_obj_set_size(h.disc, 62, 62);
	lv_obj_align(h.disc, LV_ALIGN_TOP_MID, 0, 6);
	lv_obj_set_style_radius(h.disc, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_opa(h.disc, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(h.disc, p->accent, 0);
	lv_obj_set_style_bg_grad_color(h.disc, p->accent2, 0);
	lv_obj_set_style_bg_grad_dir(h.disc, LV_GRAD_DIR_VER, 0);
	lv_obj_clear_flag(h.disc, LV_OBJ_FLAG_SCROLLABLE);

	h.title = nova_ui_label(h.hero, &nova_font_14, p->text, "");
	lv_obj_align(h.title, LV_ALIGN_TOP_MID, 0, 76);
	h.sub = nova_ui_label(h.hero, &nova_font_10, p->text_dim, "");
	lv_obj_set_size(h.sub, 116, lv_font_get_line_height(&nova_font_10));
	lv_obj_set_style_text_align(h.sub, LV_TEXT_ALIGN_CENTER, 0);
	lv_label_set_long_mode(h.sub, LV_LABEL_LONG_DOT);
	lv_obj_align(h.sub, LV_ALIGN_TOP_MID, 0, 93);

	{   /* chevrons hint that left/right browse */
		lv_obj_t *l = nova_ui_label(root, &nova_font_12, p->line, LV_SYMBOL_LEFT);
		lv_obj_set_pos(l, 8, 48);
		l = nova_ui_label(root, &nova_font_12, p->line, LV_SYMBOL_RIGHT);
		lv_obj_set_pos(l, NOVA_W - 16, 48);
	}

	dots = lv_obj_create(root);
	lv_obj_remove_style_all(dots);
	lv_obj_set_size(dots, NOVA_W, 4);
	lv_obj_set_pos(dots, 0, 126);
	lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_column(dots, 3, 0);
	for (int i = 0; i < h.n; i++) {
		h.dots[i] = lv_obj_create(dots);
		lv_obj_remove_style_all(h.dots[i]);
		lv_obj_set_size(h.dots[i], 4, 4);
		lv_obj_set_style_radius(h.dots[i], 2, 0);
		lv_obj_set_style_bg_opa(h.dots[i], LV_OPA_COVER, 0);
	}

	h.mini_t = h.mini_bar = NULL;
	if (has_track) {
		char t[96], line[112];
		lv_obj_t *card = lv_obj_create(root), *track;
		lv_obj_remove_style_all(card);
		lv_obj_set_size(card, 120, 20);
		lv_obj_set_pos(card, 4, 136);
		lv_obj_set_style_radius(card, 6, 0);
		lv_obj_set_style_bg_color(card, p->surface, 0);
		lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
		lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
		nova_lib_title(nova_app.lib, nova_player_track(nova_app.player), t, sizeof t);
		lv_snprintf(line, sizeof line, "%s  %s", nova_app.player->playing ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE, t);
		h.mini_t = nova_ui_label(card, &nova_font_10, p->text, line);
		lv_obj_set_width(h.mini_t, 110);
		lv_label_set_long_mode(h.mini_t, LV_LABEL_LONG_SCROLL_CIRCULAR);
		lv_obj_set_pos(h.mini_t, 5, 2);
		track = lv_obj_create(card);
		lv_obj_remove_style_all(track);
		lv_obj_set_style_bg_color(track, p->line, 0);
		lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
		lv_obj_set_size(track, 116, 2);
		lv_obj_set_pos(track, 2, 17);
		h.mini_bar = lv_obj_create(track);
		lv_obj_remove_style_all(h.mini_bar);
		lv_obj_set_style_bg_color(h.mini_bar, p->accent, 0);
		lv_obj_set_style_bg_opa(h.mini_bar, LV_OPA_COVER, 0);
		lv_obj_set_height(h.mini_bar, 2);
		mini_update();
	}
	show(e, 0);
}

static int key(nova_entry_t *e, uint32_t k) {
	switch (k) {
	case LV_KEY_LEFT: case LV_KEY_UP: case LV_KEY_PREV:
		e->state[0] = h.items[(pos_of(e) + h.n - 1) % h.n];
		show(e, -1);
		return 1;
	case LV_KEY_RIGHT: case LV_KEY_DOWN: case LV_KEY_NEXT:
		e->state[0] = h.items[(pos_of(e) + 1) % h.n];
		show(e, 1);
		return 1;
	case LV_KEY_ENTER:
		switch (e->state[0]) {
		case IT_NOW: nova_ui_push(&nova_scr_now, 0); break;
		case IT_SONGS: nova_ui_push(&nova_scr_tracks, NOVA_SRC_ALL); break;
		case IT_ARTISTS: nova_ui_push(&nova_scr_groups, NOVA_GROUP_ARTISTS); break;
		case IT_ALBUMS: nova_ui_push(&nova_scr_groups, NOVA_GROUP_ALBUMS); break;
		case IT_FAVORITES: nova_ui_push(&nova_scr_favorites, 0); break;
		case IT_SEARCH: nova_ui_push(&nova_scr_search, 0); break;
		case IT_SHUFFLE: nova_ui_play(nova_app.lib->by_title, nova_app.lib->track_count, 0, 1); break;
		case IT_SETTINGS: nova_ui_push(&nova_scr_settings, 0); break;
		}
		return 1;
	case ' ': case LV_KEY_HOME:
		if (nova_player_track(nova_app.player) != NOVA_NO_TRACK) {
			nova_player_toggle(nova_app.player);
			if (h.mini_t) nova_ui_rebuild();
		}
		return 1;
	}
	return 0;
}

static void tick(nova_entry_t *e) {
	mini_update();
}

const nova_screen_t nova_scr_home = { build, key, tick, NULL };

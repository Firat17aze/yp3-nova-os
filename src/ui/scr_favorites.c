/* Favorites: liked tracks from db_like.db (resolved to library ids by the backend). */
#include "nova_ui.h"
#include <stdio.h>

#define FAV_MAX 128
static nova_vlist_t list;
static uint16_t ids[FAV_MAX];
static int n;

static void row(nova_entry_t *e, int idx, char *l1, char *l2, size_t cap, const char **icon) {
	nova_lib_title(nova_app.lib, ids[idx], l1, cap);
	nova_lib_artist(nova_app.lib, ids[idx], l2, cap);
	if (!l2[0]) lv_snprintf(l2, cap, "Desconhecido");
	*icon = LV_SYMBOL_AUDIO;
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	lv_obj_t *c;
	nova_ui_status(root, "Favoritos");
	n = nova_app.fav_list ? nova_app.fav_list(ids, FAV_MAX) : 0;
	if (n <= 0) {
		c = nova_ui_label(root, &nova_font_12, nova_theme()->text_dim, "Nenhuma música curtida");
		lv_obj_set_width(c, NOVA_W - 16);
		lv_obj_set_style_text_align(c, LV_TEXT_ALIGN_CENTER, 0);
		lv_obj_align(c, LV_ALIGN_CENTER, 0, 0);
		return;
	}
	nova_vlist_create(&list, e, root, NOVA_STATUS_H + 1, NOVA_H - NOVA_STATUS_H - 1, 1, n, row);
}

static int key(nova_entry_t *e, uint32_t k) {
	if (!n) return 0;
	if (k == LV_KEY_ENTER) { nova_ui_play(ids, (uint16_t)n, (uint16_t)e->state[0], 0); return 1; }
	return nova_vlist_key(&list, k);
}

const nova_screen_t nova_scr_favorites = { build, key, NULL, NULL };

/* Track list for all songs, one artist or one album. Row 0 shuffles the list. */
#include "nova_ui.h"
#include <stdio.h>

static nova_vlist_t list;
static const uint16_t *ids;
static uint16_t n;

static void source(intptr_t arg, char *title, size_t cap) {
	nova_lib_t *lib = nova_app.lib;
	int g = (int)(arg & 0xFFFF);
	switch (arg & NOVA_SRC_KIND) {
	case NOVA_SRC_ARTIST:
		ids = lib->by_artist + lib->artists[g].first;
		n = lib->artists[g].count;
		nova_lib_artist(lib, lib->artists[g].sample, title, cap);
		if (!title[0]) lv_snprintf(title, cap, "Desconhecido");
		break;
	case NOVA_SRC_ALBUM:
		ids = lib->by_album + lib->albums[g].first;
		n = lib->albums[g].count;
		nova_lib_album(lib, lib->albums[g].sample, title, cap);
		if (!title[0]) lv_snprintf(title, cap, "Sem álbum");
		break;
	default:
		ids = lib->by_title;
		n = lib->track_count;
		lv_snprintf(title, cap, "Músicas");
	}
}

static void row(nova_entry_t *e, int idx, char *l1, char *l2, size_t cap, const char **icon) {
	if (idx == 0) {
		*icon = LV_SYMBOL_SHUFFLE;
		nova_ui_fmt_count(l1, cap, n);
		lv_snprintf(l2, cap, "%s faixas", l1);
		lv_snprintf(l1, cap, "Tocar aleatório");
		return;
	}
	uint16_t t = ids[idx - 1];
	nova_lib_title(nova_app.lib, t, l1, cap);
	if ((e->arg & NOVA_SRC_KIND) == NOVA_SRC_ARTIST) nova_lib_album(nova_app.lib, t, l2, cap);
	else nova_lib_artist(nova_app.lib, t, l2, cap);
	if (!l2[0]) lv_snprintf(l2, cap, "Desconhecido");
	if (t == nova_player_track(nova_app.player)) *icon = LV_SYMBOL_VOLUME_MAX;
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	char title[64];
	source(e->arg, title, sizeof title);
	nova_ui_status(root, title);
	nova_vlist_create(&list, e, root, NOVA_STATUS_H + 1, NOVA_H - NOVA_STATUS_H - 1, 1, n + 1, row);
}

static int key(nova_entry_t *e, uint32_t k) {
	if (k == LV_KEY_ENTER) {
		int c = e->state[0];
		nova_ui_play(ids, n, c ? (uint16_t)(c - 1) : 0, c == 0);
		return 1;
	}
	return nova_vlist_key(&list, k);
}

const nova_screen_t nova_scr_tracks = { build, key, NULL, NULL };

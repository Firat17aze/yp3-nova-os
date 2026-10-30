/* Artist / album browser. */
#include "nova_ui.h"
#include <stdio.h>

static nova_vlist_t list;

static void row(nova_entry_t *e, int idx, char *l1, char *l2, size_t cap, const char **icon) {
	nova_lib_t *lib = nova_app.lib;
	if (e->arg == NOVA_GROUP_ARTISTS) {
		const nova_group_t *g = &lib->artists[idx];
		nova_lib_artist(lib, g->sample, l1, cap);
		if (!l1[0]) lv_snprintf(l1, cap, "Desconhecido");
		lv_snprintf(l2, cap, "%u %s", g->count, g->count == 1 ? "faixa" : "faixas");
	} else {
		const nova_group_t *g = &lib->albums[idx];
		char artist[64];
		nova_lib_album(lib, g->sample, l1, cap);
		if (!l1[0]) lv_snprintf(l1, cap, "Sem álbum");
		nova_lib_artist(lib, g->sample, artist, sizeof artist);
		lv_snprintf(l2, cap, "%s · %u", artist[0] ? artist : "Vários", g->count);
	}
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	nova_lib_t *lib = nova_app.lib;
	int artists = e->arg == NOVA_GROUP_ARTISTS;
	nova_ui_status(root, artists ? "Artistas" : "Álbuns");
	nova_vlist_create(&list, e, root, NOVA_STATUS_H + 1, NOVA_H - NOVA_STATUS_H - 1, 1,
		artists ? lib->artist_count : lib->album_count, row);
}

static int key(nova_entry_t *e, uint32_t k) {
	if (k == LV_KEY_ENTER && list.count) {
		nova_ui_push(&nova_scr_tracks, (e->arg == NOVA_GROUP_ARTISTS ? NOVA_SRC_ARTIST : NOVA_SRC_ALBUM) | e->state[0]);
		return 1;
	}
	return nova_vlist_key(&list, k);
}

const nova_screen_t nova_scr_groups = { build, key, NULL, NULL };

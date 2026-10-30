/* Settings: theme, shuffle, repeat, volume, library info. Enter/Right change, Left goes back a value. */
#include "nova_ui.h"
#include <stdio.h>

enum { S_THEME, S_SHUFFLE, S_REPEAT, S_VOLUME, S_EQ, S_BLUETOOTH, S_CLOCK, S_LIBRARY, S_ABOUT, S_COUNT };
static const char *const eq_names[] = { "Normal", "Pop", "Rock", "Jazz", "Clássico", "Dance", "Country" };

static nova_vlist_t list;

static void row(nova_entry_t *e, int idx, char *l1, char *l2, size_t cap, const char **icon) {
	static const char *const rep[] = { "Desligado", "Todas", "Uma" };
	nova_player_t *pl = nova_app.player;
	char a[16], b[16];
	switch (idx) {
	case S_THEME: *icon = LV_SYMBOL_IMAGE; lv_snprintf(l1, cap, "Tema"); lv_snprintf(l2, cap, "%s", nova_theme()->name); break;
	case S_SHUFFLE: *icon = LV_SYMBOL_SHUFFLE; lv_snprintf(l1, cap, "Aleatório"); lv_snprintf(l2, cap, pl->shuffle ? "Ligado" : "Desligado"); break;
	case S_REPEAT: *icon = LV_SYMBOL_LOOP; lv_snprintf(l1, cap, "Repetir"); lv_snprintf(l2, cap, "%s", rep[pl->repeat]); break;
	case S_VOLUME: *icon = LV_SYMBOL_VOLUME_MAX; lv_snprintf(l1, cap, "Volume"); lv_snprintf(l2, cap, "%d%%", nova_app.volume); break;
	case S_EQ: *icon = LV_SYMBOL_AUDIO; lv_snprintf(l1, cap, "Equalizador");
		lv_snprintf(l2, cap, nova_app.eq_set ? eq_names[nova_app.eq_preset % 7] : "Indisponível"); break;
	case S_BLUETOOTH: *icon = LV_SYMBOL_BLUETOOTH; lv_snprintf(l1, cap, "Bluetooth");
		lv_snprintf(l2, cap, nova_app.bt ? (nova_app.bt->enabled(nova_app.bt->ctx) ? "Ligado" : "Desligado") : "Indisponível"); break;
	case S_CLOCK: { *icon = LV_SYMBOL_SETTINGS; int m = nova_app.clock_minutes ? nova_app.clock_minutes() : -1;
		lv_snprintf(l1, cap, "Relógio"); if (m < 0) lv_snprintf(l2, cap, "Indisponível"); else lv_snprintf(l2, cap, "%02d:%02d", m/60, m%60); break; }
	case S_LIBRARY:
		*icon = LV_SYMBOL_AUDIO;
		nova_ui_fmt_count(a, sizeof a, nova_app.lib->track_count);
		nova_ui_fmt_count(b, sizeof b, nova_app.lib->artist_count);
		lv_snprintf(l1, cap, "Biblioteca");
		lv_snprintf(l2, cap, "%s faixas · %s artistas", a, b);
		break;
	default: *icon = LV_SYMBOL_SETTINGS; lv_snprintf(l1, cap, "Sobre"); lv_snprintf(l2, cap, "NOVA OS 0.1 · LVGL %d.%d.%d",
		LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH); break;
	}
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	nova_ui_status(root, "Ajustes");
	nova_vlist_create(&list, e, root, NOVA_STATUS_H + 1, NOVA_H - NOVA_STATUS_H - 1, 1, S_COUNT, row);
}

static void change(nova_entry_t *e, int d) {
	nova_player_t *pl = nova_app.player;
	switch (e->state[0]) {
	case S_THEME:
		nova_theme_set((nova_theme_id_t)((nova_theme_id() + NOVA_THEME_COUNT + d) % NOVA_THEME_COUNT));
		nova_ui_rebuild();   /* every colour changes */
		return;
	case S_SHUFFLE: nova_player_set_shuffle(pl, !pl->shuffle); break;
	case S_REPEAT: pl->repeat = (uint8_t)((pl->repeat + 3 + d) % 3); break;
	case S_VOLUME: {
		int v = nova_app.volume + 5 * d;
		nova_app.volume = v < 0 ? 0 : v > 100 ? 100 : v;
		if (nova_app.set_volume) nova_app.set_volume(nova_app.volume);
		break;
	}
	case S_EQ:
		if (nova_app.eq_set) { nova_app.eq_preset = (nova_app.eq_preset + 7 + d) % 7; nova_app.eq_set(nova_app.eq_preset); }
		break;
	default: return;
	}
	nova_vlist_refresh(&list);
}

static int key(nova_entry_t *e, uint32_t k) {
	if ((k == LV_KEY_ENTER || k == LV_KEY_NEXT) && e->state[0] == S_BLUETOOTH) { nova_ui_push(&nova_scr_bt, 0); return 1; }
	if ((k == LV_KEY_ENTER || k == LV_KEY_NEXT) && e->state[0] == S_CLOCK && nova_app.clock_set) { nova_ui_push(&nova_scr_clock, 0); return 1; }
	if (k == LV_KEY_ENTER || k == LV_KEY_NEXT) { change(e, 1); return 1; }
	if (k == LV_KEY_HOME || k == LV_KEY_PREV) { change(e, -1); return 1; }
	return nova_vlist_key(&list, k);
}

const nova_screen_t nova_scr_settings = { build, key, NULL, NULL };

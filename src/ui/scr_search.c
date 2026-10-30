/* Search: typed query, artists first (up to 3) then tracks, accent/case-insensitive. */
#include "nova_ui.h"
#include "nova_icons.h"
#include "../app/nova_libsearch.h"
#include <stdio.h>
#include <string.h>

#define MAX_ARTISTS 3
#define MAX_TRACKS 60

static const char kbd[] = "abcdefghijklmnopqrstuvwxyz0123456789 <\r";
#define KBD_LEN ((int)(sizeof kbd - 1))

static struct {
	char q[32];
	int qlen, dirty, blink, mode, kpos;   /* mode: 0 = char picker, 1 = results list */
	nova_hit_t artists[MAX_ARTISTS], tracks[MAX_TRACKS];
	uint16_t track_ids[MAX_TRACKS];
	int na, nt;
	lv_obj_t *field, *hint;
	nova_vlist_t list;
} s;

static void row(nova_entry_t *e, int idx, char *l1, char *l2, size_t cap, const char **icon) {
	nova_lib_t *lib = nova_app.lib;
	if (idx < s.na) {
		const nova_group_t *g = &lib->artists[s.artists[idx].index];
		nova_lib_artist(lib, g->sample, l1, cap);
		lv_snprintf(l2, cap, "Artista · %u %s", g->count, g->count == 1 ? "faixa" : "faixas");
		*icon = LV_SYMBOL_LIST;
		return;
	}
	uint16_t t = s.tracks[idx - s.na].index;
	nova_lib_title(lib, t, l1, cap);
	nova_lib_artist(lib, t, l2, cap);
	if (!l2[0]) lv_snprintf(l2, cap, "Desconhecido");
	*icon = LV_SYMBOL_AUDIO;
}

static void field_update(void) {
	char b[48], ktok[8];
	char c = kbd[s.kpos % KBD_LEN];
	if (c == '<') lv_snprintf(ktok, sizeof ktok, "[<-]");
	else if (c == '\r') lv_snprintf(ktok, sizeof ktok, "[OK]");
	else if (c == ' ') lv_snprintf(ktok, sizeof ktok, "[_]");
	else lv_snprintf(ktok, sizeof ktok, "[%c]", c);
	if (s.mode == 0) lv_snprintf(b, sizeof b, "%s%s", s.q, ktok);
	else lv_snprintf(b, sizeof b, "%s%s", s.q, s.blink ? "|" : " ");
	lv_label_set_text(s.field, b);
	if (!s.qlen) lv_label_set_text(s.hint, "Esq/Dir letra · OK insere\nSegure OK: resultados");
	else if (!s.na && !s.nt && !s.dirty) lv_label_set_text(s.hint, "Nada encontrado");
	else lv_label_set_text(s.hint, "");
}

static void run(nova_entry_t *e) {
	s.dirty = 0;
	s.na = (int)nova_lib_search_artists(nova_app.lib, s.q, s.artists, MAX_ARTISTS);
	s.nt = (int)nova_lib_search_tracks(nova_app.lib, s.q, s.tracks, MAX_TRACKS);
	for (int i = 0; i < s.nt; i++) s.track_ids[i] = s.tracks[i].index;
	e->state[0] = e->state[1] = 0;
	nova_vlist_set_count(&s.list, s.na + s.nt);
	field_update();
}

static void backspace_one(nova_entry_t *e) {
	while (s.qlen && ((uint8_t)s.q[s.qlen - 1] & 0xC0) == 0x80) s.qlen--;
	if (s.qlen) s.qlen--;
	s.q[s.qlen] = 0;
	run(e);
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	const nova_palette_t *p = nova_theme();
	lv_obj_t *box;
	nova_ui_status(root, "Buscar");
	box = lv_obj_create(root);
	lv_obj_remove_style_all(box);
	lv_obj_set_pos(box, 4, 18);
	lv_obj_set_size(box, NOVA_W - 8, 22);
	lv_obj_set_style_radius(box, 11, 0);
	lv_obj_set_style_bg_color(box, p->surface, 0);
	lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
	lv_obj_set_style_border_color(box, p->accent, 0);
	lv_obj_set_style_border_width(box, 1, 0);
	lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_align(nova_icon(box, NOVA_ICON_SEARCH, 11, p->accent, p->surface), LV_ALIGN_LEFT_MID, 8, 0);
	s.field = nova_ui_label(box, &nova_font_12, p->text, "");
	lv_obj_set_width(s.field, NOVA_W - 8 - 32);
	lv_label_set_long_mode(s.field, LV_LABEL_LONG_CLIP);
	lv_obj_align(s.field, LV_ALIGN_LEFT_MID, 25, 0);
	s.hint = nova_ui_label(root, &nova_font_10, p->text_dim, "");
	lv_obj_set_width(s.hint, NOVA_W - 16);
	lv_obj_set_style_text_align(s.hint, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_align(s.hint, LV_ALIGN_TOP_MID, 0, 80);
	if (!e->state[2]) {   /* fresh search; state[2] marks "query restored" across push/pop */
		s.q[0] = 0;
		s.qlen = s.na = s.nt = 0;
		s.mode = 0;
		s.kpos = 0;
		e->state[2] = 1;
	}
	nova_vlist_create(&s.list, e, root, 44, NOVA_H - 44, 1, s.na + s.nt, row);
	field_update();
}

static int open_selected(nova_entry_t *e) {
	int c = e->state[0];
	if (c < s.na) {
		nova_ui_push(&nova_scr_tracks, NOVA_SRC_ARTIST | s.artists[c].index);
		return 1;
	}
	if (s.nt) {
		nova_ui_play(s.track_ids, (uint16_t)s.nt, (uint16_t)(c - s.na), 0);
		return 1;
	}
	return 1;
}

static int key(nova_entry_t *e, uint32_t k) {
	if (k == LV_KEY_BACKSPACE) {
		if (!s.qlen) return 0;   /* empty: back out */
		backspace_one(e);
		return 1;
	}
	if (k == LV_KEY_HOME) {
		s.mode = !s.mode;
		field_update();
		return 1;
	}
	if (k >= 0x20 && k < 0x800 && k != 0x7F) {   /* direct typing (simulator): encode as UTF-8 */
		if (s.qlen + 2 >= (int)sizeof s.q) return 1;
		if (k < 0x80) s.q[s.qlen++] = (char)k;
		else s.q[s.qlen++] = (char)(0xC0 | k >> 6), s.q[s.qlen++] = (char)(0x80 | (k & 0x3F));
		s.q[s.qlen] = 0;
		run(e);
		return 1;
	}
	if (s.mode == 0) {
		if (k == LV_KEY_LEFT) {
			s.kpos = (s.kpos + KBD_LEN - 1) % KBD_LEN;
			field_update();
			return 1;
		}
		if (k == LV_KEY_RIGHT) {
			s.kpos = (s.kpos + 1) % KBD_LEN;
			field_update();
			return 1;
		}
		if (k == LV_KEY_PREV) {
			s.kpos = (s.kpos + KBD_LEN - 6) % KBD_LEN;
			field_update();
			return 1;
		}
		if (k == LV_KEY_NEXT) {
			s.kpos = (s.kpos + 6) % KBD_LEN;
			field_update();
			return 1;
		}
		if (k == LV_KEY_ENTER) {
			char c = kbd[s.kpos % KBD_LEN];
			if (c == '<') {
				if (s.qlen) backspace_one(e);
			} else if (c == '\r') {
				s.mode = 1;
				field_update();
			} else if (s.qlen + 1 < (int)sizeof s.q) {
				s.q[s.qlen++] = c;
				s.q[s.qlen] = 0;
				run(e);
			}
			return 1;
		}
	}
	if (k == LV_KEY_ENTER) return open_selected(e);
	return nova_vlist_key(&s.list, k);
}

static void tick(nova_entry_t *e) {
	static int phase;
	if (s.dirty) run(e);
	if (++phase % 5 == 0) {
		s.blink = !s.blink;
		field_update();
	}
}

const nova_screen_t nova_scr_search = { build, key, tick, NULL };

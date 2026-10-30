/* nova_theme — palettes for the three NOVA OS themes (RGB565-safe colours). */
#ifndef NOVA_THEME_H
#define NOVA_THEME_H

#include "lvgl.h"

typedef enum { NOVA_THEME_OBSIDIAN, NOVA_THEME_AURORA, NOVA_THEME_SIGNAL, NOVA_THEME_COUNT } nova_theme_id_t;

typedef struct {
	const char *name;
	lv_color_t bg;        /* screen background */
	lv_color_t surface;   /* cards, selected row base */
	lv_color_t line;      /* dividers */
	lv_color_t text;
	lv_color_t text_dim;
	lv_color_t accent;    /* focus, progress */
	lv_color_t accent2;   /* gradient end */
} nova_palette_t;

const nova_palette_t *nova_theme(void);
nova_theme_id_t nova_theme_id(void);
void nova_theme_set(nova_theme_id_t id);
const nova_palette_t *nova_theme_get(nova_theme_id_t id);

#endif

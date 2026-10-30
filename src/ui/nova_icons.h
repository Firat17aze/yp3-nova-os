#ifndef NOVA_ICONS_H
#define NOVA_ICONS_H

#include "lvgl.h"

typedef enum { NOVA_ICON_SEARCH, NOVA_ICON_ARTIST, NOVA_ICON_ALBUM } nova_icon_t;

/* s x s icon; `hole` is the colour punched through (album centre). */
lv_obj_t *nova_icon(lv_obj_t *parent, nova_icon_t kind, lv_coord_t s, lv_color_t color, lv_color_t hole);
lv_obj_t *nova_icon_heart(lv_obj_t *parent, lv_coord_t s, lv_color_t color, int filled);

#endif

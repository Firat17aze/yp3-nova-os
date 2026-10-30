#include "nova_fonts.h"

extern const lv_font_t nova_font_10_base, nova_font_12_base, nova_font_14_base, nova_font_20_base;

typedef struct {
	const lv_font_t *base, *icons;
} chain_t;

static bool chain_dsc(const lv_font_t *f, lv_font_glyph_dsc_t *out, uint32_t letter, uint32_t next) {
	const chain_t *c = f->dsc;
	return c->base->get_glyph_dsc(c->base, out, letter, next) ||
		c->icons->get_glyph_dsc(c->icons, out, letter, next);
}

static const uint8_t *chain_bitmap(const lv_font_t *f, uint32_t letter) {
	const chain_t *c = f->dsc;
	const uint8_t *b = c->base->get_glyph_bitmap(c->base, letter);
	return b ? b : c->icons->get_glyph_bitmap(c->icons, letter);
}

/* line height / base line as printed by mkfont_gdi for each size */
#define CHAIN(px, lh, bl) \
	static const chain_t chain_##px = { &nova_font_##px##_base, &lv_font_montserrat_##px }; \
	const lv_font_t nova_font_##px = { .get_glyph_dsc = chain_dsc, .get_glyph_bitmap = chain_bitmap, \
		.line_height = lh, .base_line = bl, .subpx = LV_FONT_SUBPX_NONE, \
		.underline_position = -1, .underline_thickness = 1, .dsc = &chain_##px }

CHAIN(10, 14, 3);
CHAIN(12, 16, 3);
CHAIN(14, 20, 4);
CHAIN(20, 27, 5);

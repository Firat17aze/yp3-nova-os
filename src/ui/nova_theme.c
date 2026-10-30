#include "nova_theme.h"

/* Colours picked to survive RGB565 quantisation without visible banding in
 * the 2-stop gradients (each channel step is a multiple of the 565 step). */
static nova_palette_t palettes[NOVA_THEME_COUNT];
static nova_theme_id_t current = NOVA_THEME_OBSIDIAN;
static int ready;

static void init(void) {
	/* Obsidian: near-black, violet → cyan accent */
	palettes[NOVA_THEME_OBSIDIAN] = (nova_palette_t){
		"Obsidian",
		LV_COLOR_MAKE(0x08, 0x08, 0x10), LV_COLOR_MAKE(0x18, 0x18, 0x28),
		LV_COLOR_MAKE(0x28, 0x28, 0x3C), LV_COLOR_MAKE(0xF0, 0xF0, 0xF8),
		LV_COLOR_MAKE(0x88, 0x8C, 0xA8), LV_COLOR_MAKE(0x8C, 0x5C, 0xFF),
		LV_COLOR_MAKE(0x20, 0xD0, 0xF0),
	};
	/* Aurora: deep teal night, green → magenta accent */
	palettes[NOVA_THEME_AURORA] = (nova_palette_t){
		"Aurora",
		LV_COLOR_MAKE(0x00, 0x14, 0x18), LV_COLOR_MAKE(0x08, 0x28, 0x30),
		LV_COLOR_MAKE(0x10, 0x3C, 0x44), LV_COLOR_MAKE(0xE8, 0xFC, 0xF8),
		LV_COLOR_MAKE(0x70, 0xA8, 0xA0), LV_COLOR_MAKE(0x30, 0xE8, 0x98),
		LV_COLOR_MAKE(0xD8, 0x50, 0xE8),
	};
	/* Signal: light paper, high contrast, orange → red accent */
	palettes[NOVA_THEME_SIGNAL] = (nova_palette_t){
		"Signal",
		LV_COLOR_MAKE(0xF4, 0xF0, 0xE8), LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
		LV_COLOR_MAKE(0xD8, 0xD0, 0xC4), LV_COLOR_MAKE(0x18, 0x14, 0x10),
		LV_COLOR_MAKE(0x70, 0x68, 0x60), LV_COLOR_MAKE(0xFF, 0x60, 0x10),
		LV_COLOR_MAKE(0xE8, 0x18, 0x40),
	};
	ready = 1;
}

const nova_palette_t *nova_theme_get(nova_theme_id_t id) {
	if (!ready) init();
	return &palettes[id < NOVA_THEME_COUNT ? id : 0];
}

const nova_palette_t *nova_theme(void) {
	return nova_theme_get(current);
}

nova_theme_id_t nova_theme_id(void) {
	return current;
}

void nova_theme_set(nova_theme_id_t id) {
	if (id < NOVA_THEME_COUNT) current = id;
}

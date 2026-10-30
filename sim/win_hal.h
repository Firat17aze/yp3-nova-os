/* win_hal — Win32/GDI display + keypad for LVGL, no SDL.
 *
 * The 128x160 framebuffer is shown with an integer nearest-neighbour scale.
 * Below it a fixed HUD shows the active screen, theme, audio mode and the
 * available commands (the HUD is outside the emulated panel).
 *
 * Keys (PC -> SL6801 physical model):
 *   Left / Right          short raw 0x42 / 0x43  -> previous / next item
 *   Left / Right (hold)   raw 0x42 / 0x43 long   -> page / volume
 *   Enter                 short raw 0x25 (0xA0)  -> confirm / play-pause
 *   Enter (hold)          raw 0x25 long (0xA1)   -> options / favourite
 *   Esc / Backspace       short raw 0x45 (0x81)  -> back (at root: exit demo)
 *   Up / Down, wheel      synthetic navigation
 *   printable characters  direct text entry (search)
 *   F1 help · F2 next theme · F12 PNG capture · Ctrl+Q quit
 *
 * A script (--script "down enter text:abc wait:300 shot:name quit") drives the
 * simulator for automated navigation tests. Extra tokens: holdleft,
 * holdright, holdenter.
 */
#ifndef WIN_HAL_H
#define WIN_HAL_H

#include <stdint.h>

#define SIM_HOR 128
#define SIM_VER 160
#define SIM_HUD_H 88

int  hal_init(int scale, const char *script);
/* Pumps Win32 messages and the script; returns 0 once the window closed. */
int  hal_poll(void);
void hal_save_shot(const char *name);
uint32_t hal_ms(void);

/* Updates the two dynamic HUD lines (UTF-8). Safe before hal_init(). */
void hal_set_status(const char *line1, const char *line2);
/* Asks the main loop to stop (used by ESC at the root screen and Ctrl+Q). */
void hal_quit(void);
/* Theme shortcut callback: called with +1 when F2 is pressed. */
void hal_set_theme_cb(void (*cb)(int dir));
/* Counters for the automated test log. */
void hal_key_stats(unsigned *short_presses, unsigned *long_presses);
/* Physical scale actually used (for logs). */
int hal_scale(void);

#endif

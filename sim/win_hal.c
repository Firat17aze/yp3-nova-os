#include "win_hal.h"
#include "png_write.h"
#include "lvgl.h"
#include "ui/nova_ui.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifndef VK_OEM_PLUS
#define VK_OEM_PLUS 0xBB
#endif

static HWND wnd;
static HFONT hud_font;
static int scale = 4, running = 1, screen_x;
static uint32_t fb[SIM_HOR * SIM_VER];          /* 0x00RRGGBB */
static BITMAPINFO bmi;
static char exe_dir[MAX_PATH];

/* ---- HUD ---- */
static char status1[512] = "Tela: Inicio  |  Tema: Obsidian  |  Audio: SIMULADO";
static char status2[512] = "";
static wchar_t wstatus1[512], wstatus2[512];
static int status_dirty = 1;
static const wchar_t *HINT1 = L"Setas: navegar  \u00B7  Enter: OK  \u00B7  Segure Enter: op\u00E7\u00F5es/favorito  \u00B7  Esc: voltar";
static const wchar_t *HINT2 = L"Segure \u2190/\u2192: p\u00E1gina/volume  \u00B7  F1: ajuda  \u00B7  F2: tema  \u00B7  F12: captura  \u00B7  Ctrl+Q: sair";

static void utf8_to_wide(const char *s, wchar_t *d, int cap) {
	if (cap <= 0) return;
	int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, d, cap);
	if (n <= 0) { d[0] = 0; }
}

void hal_set_status(const char *line1, const char *line2) {
	int changed = 0;
	if (line1 && strcmp(status1, line1)) { snprintf(status1, sizeof status1, "%s", line1); changed = 1; }
	if (line2 && strcmp(status2, line2)) { snprintf(status2, sizeof status2, "%s", line2); changed = 1; }
	if (!changed) return;
	utf8_to_wide(status1, wstatus1, 512);
	utf8_to_wide(status2, wstatus2, 512);
	status_dirty = 1;
	if (wnd) InvalidateRect(wnd, NULL, FALSE);
}

/* ---- key queue ---- */
#define KQ 128
static uint32_t kq[KQ];
static int kq_head, kq_tail, key_down;
static uint32_t last_key;
static unsigned short_count, long_count;

static void key_push(uint32_t k) {
	int n = (kq_head + 1) % KQ;
	if (n != kq_tail) kq[kq_head] = k, kq_head = n;
}

/* ---- physical key hold model (SL6801: short release vs 740 ms hold) ---- */
#define HOLD_MS 700
#define REPEAT_MS 260

typedef struct {
	int down, fired;
	uint32_t t0, last;
	uint32_t short_key, hold_key;
} held_key_t;

enum { HK_LEFT, HK_RIGHT, HK_ENTER, HK_COUNT };
static held_key_t held[HK_COUNT] = {
	{ 0, 0, 0, 0, LV_KEY_LEFT, NOVA_KEY_HOLD_LEFT },
	{ 0, 0, 0, 0, LV_KEY_RIGHT, NOVA_KEY_HOLD_RIGHT },
	{ 0, 0, 0, 0, LV_KEY_ENTER, LV_KEY_HOME },
};

static void pump_holds(void) {
	uint32_t now = hal_ms();
	for (int i = 0; i < HK_COUNT; i++) {
		held_key_t *h = &held[i];
		if (!h->down) continue;
		uint32_t el = now - h->t0;
		if (!h->fired && el >= HOLD_MS) {
			key_push(h->hold_key);
			h->fired = 1;
			h->last = now;
			long_count++;
		} else if (h->fired && now - h->last >= REPEAT_MS) {
			key_push(h->hold_key);
			h->last = now;
			long_count++;
		}
	}
}

/* ---- script ---- */
static char script[4096];
static const char *sp;
static uint32_t script_wait_until;

uint32_t hal_ms(void) {
	return (uint32_t)GetTickCount64();
}

void hal_quit(void) {
	running = 0;
}

int hal_scale(void) {
	return scale;
}

void hal_key_stats(unsigned *short_presses, unsigned *long_presses) {
	if (short_presses) *short_presses = short_count;
	if (long_presses) *long_presses = long_count;
}

static void (*theme_cb)(int);

void hal_set_theme_cb(void (*cb)(int dir)) {
	theme_cb = cb;
}

static void draw_hud(HDC dc, int width) {
	int top = SIM_VER * scale;
	RECT r = { 0, top, width, top + SIM_HUD_H };
	HBRUSH bg = CreateSolidBrush(RGB(10, 10, 18));
	HBRUSH accent = CreateSolidBrush(RGB(140, 92, 255));
	RECT line = { 0, top, width, top + 2 };
	FillRect(dc, &r, bg);
	FillRect(dc, &line, accent);
	DeleteObject(bg);
	DeleteObject(accent);
	SetBkMode(dc, TRANSPARENT);
	SelectObject(dc, hud_font);
	SetTextColor(dc, RGB(235, 235, 245));
	TextOutW(dc, 12, top + 7, wstatus1, (int)wcslen(wstatus1));
	SetTextColor(dc, RGB(150, 150, 180));
	TextOutW(dc, 12, top + 25, wstatus2, (int)wcslen(wstatus2));
	SetTextColor(dc, RGB(120, 120, 150));
	TextOutW(dc, 12, top + 47, HINT1, (int)wcslen(HINT1));
	TextOutW(dc, 12, top + 65, HINT2, (int)wcslen(HINT2));
}

static void show_help(void) {
	static const wchar_t *msg =
		L"NOVA OS \u2014 SIMULADOR WINDOWS (DEMONSTRA\u00C7\u00C3O)\n\n"
		L"TECLAS DO PC E EQUIVAL\u00CAO F\u00CDSICA (SL6801)\n"
		L"  \u2190 / \u2192 ................ clique curto esquerda/direita (raw 0x42 / 0x43)\n"
		L"  \u2190 / \u2192 (segurar) ...... press\u00E3o longa: p\u00E1gina, volume ou seek\n"
		L"  Enter ................... clique curto a\u00E7\u00E3o (raw 0x25, 0xA0)\n"
		L"  Enter (segurar) ......... press\u00E3o longa: op\u00E7\u00F5es / favorito (0xA1)\n"
		L"  Esc / Backspace ......... voltar (raw 0x45, 0x81)\n"
		L"  \u2191 / \u2193 ou roda do mouse . navega\u00E7\u00E3o sint\u00E9tica\n"
		L"  Letras e n\u00FAmeros ......... digitar na busca\n"
		L"  F1 ajuda  \u00B7  F2 pr\u00F3ximo tema  \u00B7  F12 captura PNG\n"
		L"  Ctrl+Q .................. sair\n\n"
		L"O bot\u00E3o F\u00CDSICO Voltar no n\u00EDvel raiz encerra a demonstra\u00E7\u00E3o.\n\n"
		L"AVISO: este programa reproduz a interface do NOVA OS em 128x160.\n"
		L"Reprodu\u00E7\u00E3o de \u00E1udio, Bluetooth, equalizador e rel\u00F3gio s\u00E3o SIMULADOS.\n"
		L"Nada \u00E9 gravado no MP3 e isto n\u00E3o comprova o funcionamento do firmware f\u00EDsico.";
	MessageBoxW(wnd, msg, L"NOVA OS \u2014 Ajuda do Simulador", MB_OK | MB_ICONINFORMATION);
}

static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(h, &ps);
		RECT all;
		GetClientRect(h, &all);
		FillRect(dc, &all, (HBRUSH)GetStockObject(BLACK_BRUSH));
		SetStretchBltMode(dc, COLORONCOLOR);
		StretchDIBits(dc, screen_x, 0, SIM_HOR * scale, SIM_VER * scale, 0, 0, SIM_HOR, SIM_VER,
			fb, &bmi, DIB_RGB_COLORS, SRCCOPY);
		draw_hud(dc, all.right);
		status_dirty = 0;
		EndPaint(h, &ps);
		return 0;
	}
	case WM_ERASEBKGND:
		return 1;
	case WM_KEYDOWN: {
		int repeat = (lp & 0x40000000) != 0;
		if (repeat) return 0;
		if ((GetKeyState(VK_CONTROL) & 0x8000) && (wp == 'Q' || wp == 'q')) { hal_quit(); return 0; }
		switch (wp) {
		case VK_LEFT:  held[HK_LEFT].down = 1;  held[HK_LEFT].fired = 0;  held[HK_LEFT].t0 = hal_ms(); break;
		case VK_RIGHT: held[HK_RIGHT].down = 1; held[HK_RIGHT].fired = 0; held[HK_RIGHT].t0 = hal_ms(); break;
		case VK_RETURN: held[HK_ENTER].down = 1; held[HK_ENTER].fired = 0; held[HK_ENTER].t0 = hal_ms(); break;
		case VK_UP: key_push(LV_KEY_UP); break;
		case VK_DOWN: key_push(LV_KEY_DOWN); break;
		case VK_ESCAPE: key_push(LV_KEY_ESC); break;
		case VK_BACK: key_push(LV_KEY_BACKSPACE); break;
		case VK_DELETE: key_push(LV_KEY_DEL); break;
		case VK_HOME: key_push(LV_KEY_HOME); break;
		case VK_END: key_push(LV_KEY_END); break;
		case VK_F1: show_help(); break;
		case VK_F2: if (theme_cb) theme_cb(1); break;
		case VK_F12: hal_save_shot(NULL); break;
		}
		return 0;
	}
	case WM_KEYUP:
		switch (wp) {
		case VK_LEFT: case VK_RIGHT: case VK_RETURN: {
			int i = wp == VK_LEFT ? HK_LEFT : wp == VK_RIGHT ? HK_RIGHT : HK_ENTER;
			held_key_t *hk = &held[i];
			if (hk->down && !hk->fired) { key_push(hk->short_key); short_count++; }
			hk->down = 0;
			break;
		}
		}
		return 0;
	case WM_KILLFOCUS:
		for (int i = 0; i < HK_COUNT; i++) held[i].down = 0;
		return 0;
	case WM_CHAR:
		if (wp >= 0x20 && wp != 0x7F) key_push((uint32_t)wp);   /* UTF-16 BMP == code point */
		return 0;
	case WM_MOUSEWHEEL:
		key_push(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? LV_KEY_UP : LV_KEY_DOWN);
		return 0;
	case WM_CLOSE:
		DestroyWindow(h);
		return 0;
	case WM_DESTROY:
		running = 0;
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(h, msg, wp, lp);
}

static void flush_cb(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *px) {
	for (int y = a->y1; y <= a->y2; y++)
		for (int x = a->x1; x <= a->x2; x++)
			fb[y * SIM_HOR + x] = lv_color_to32(*px++) & 0xFFFFFF;
	if (lv_disp_flush_is_last(drv)) InvalidateRect(wnd, NULL, FALSE);
	lv_disp_flush_ready(drv);
}

static void keypad_read(lv_indev_drv_t *drv, lv_indev_data_t *d) {
	if (key_down) {                 /* release the key pressed on the previous read */
		key_down = 0;
		d->state = LV_INDEV_STATE_RELEASED;
	} else if (kq_tail != kq_head) {
		last_key = kq[kq_tail];
		kq_tail = (kq_tail + 1) % KQ;
		key_down = 1;
		d->state = LV_INDEV_STATE_PRESSED;
	} else {
		d->state = LV_INDEV_STATE_RELEASED;
	}
	d->key = last_key;
}

static void safe_name(const char *in, char *out, size_t cap) {
	size_t n = 0;
	for (; *in && n + 1 < cap; in++) {
		unsigned char c = (unsigned char)*in;
		out[n++] = (c < 0x20 || strchr("<>:\"/\\|?*", c)) ? '_' : (char)c;
	}
	out[n] = 0;
}

void hal_save_shot(const char *name) {
	static int n;
	char path[1024], clean[128];
	CreateDirectoryA("screenshots", NULL);
	if (exe_dir[0]) snprintf(path, sizeof path, "%s\\screenshots", exe_dir);
	else snprintf(path, sizeof path, "screenshots");
	CreateDirectoryA(path, NULL);
	if (name) { safe_name(name, clean, sizeof clean); snprintf(path, sizeof path, "%s\\screenshots\\%s.png", exe_dir, clean); }
	else snprintf(path, sizeof path, "%s\\screenshots\\shot_%03d.png", exe_dir, n++);
	png_write_rgb32(path, fb, SIM_HOR, SIM_VER, 4);
}

int hal_init(int sc, const char *scr) {
	static lv_disp_draw_buf_t buf;
	static lv_color_t b1[SIM_HOR * 40], b2[SIM_HOR * 40];
	static lv_disp_drv_t disp;
	static lv_indev_drv_t kp;
	WNDCLASSW wc = { 0 };
	RECT r;
	int client_w, client_h;

	SetProcessDPIAware();
	GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
	*strrchr(exe_dir, '\\') = 0;

	scale = sc >= 2 ? sc : 4;
	if (scale > 6) scale = 6;
	{	/* keep the window inside the work area on small displays */
		RECT wa;
		SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
		int maxh = (wa.bottom - wa.top) - SIM_HUD_H - 60;
		while (scale > 2 && SIM_VER * scale > maxh) scale--;
	}
	client_w = SIM_HOR * scale;
	if (client_w < 600) client_w = 600;
	client_h = SIM_VER * scale + SIM_HUD_H;
	screen_x = (client_w - SIM_HOR * scale) / 2;

	if (scr) {
		snprintf(script, sizeof script, "%s", scr);
		sp = script;
	}
	bmi.bmiHeader.biSize = sizeof bmi.bmiHeader;
	bmi.bmiHeader.biWidth = SIM_HOR;
	bmi.bmiHeader.biHeight = -SIM_VER;   /* top-down */
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	for (int i = 0; i < SIM_HOR * SIM_VER; i++) fb[i] = 0;

	wc.lpfnWndProc = wnd_proc;
	wc.hInstance = GetModuleHandleW(NULL);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
	wc.lpszClassName = L"NovaSim";
	RegisterClassW(&wc);
	r = (RECT){ 0, 0, client_w, client_h };
	AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
	int w = r.right - r.left, h = r.bottom - r.top;
	int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
	int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
	if (y < 0) y = 0;
	wnd = CreateWindowW(L"NovaSim", L"NOVA OS \u2014 YP3 SL6801 \u00B7 Simulador Windows (DEMO)",
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
		x, y, w, h, NULL, NULL, wc.hInstance, NULL);
	if (!wnd) return -1;

	hud_font = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
	if (!hud_font) hud_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
	utf8_to_wide(status1, wstatus1, 512);
	utf8_to_wide(status2, wstatus2, 512);

	lv_disp_draw_buf_init(&buf, b1, b2, SIM_HOR * 40);
	lv_disp_drv_init(&disp);
	disp.hor_res = SIM_HOR;
	disp.ver_res = SIM_VER;
	disp.flush_cb = flush_cb;
	disp.draw_buf = &buf;
	lv_disp_drv_register(&disp);

	lv_indev_drv_init(&kp);
	kp.type = LV_INDEV_TYPE_KEYPAD;
	kp.read_cb = keypad_read;
	lv_indev_t *kp_dev = lv_indev_drv_register(&kp);
	lv_group_t *g = lv_group_create();
	lv_group_set_default(g);
	lv_indev_set_group(kp_dev, g);
	return 0;
}

/* Runs one script token when the key queue is idle. */
static void script_step(void) {
	char tok[256];
	int n = 0;
	if (!sp || !*sp || kq_head != kq_tail || key_down || hal_ms() < script_wait_until) return;
	while (*sp == ' ') sp++;
	while (*sp && *sp != ' ' && n < 255) tok[n++] = *sp++;
	tok[n] = 0;
	script_wait_until = hal_ms() + 80;
	if (!strcmp(tok, "up")) key_push(LV_KEY_UP), short_count++;
	else if (!strcmp(tok, "down")) key_push(LV_KEY_DOWN), short_count++;
	else if (!strcmp(tok, "left")) key_push(LV_KEY_LEFT), short_count++;
	else if (!strcmp(tok, "right")) key_push(LV_KEY_RIGHT), short_count++;
	else if (!strcmp(tok, "enter")) key_push(LV_KEY_ENTER), short_count++;
	else if (!strcmp(tok, "esc")) key_push(LV_KEY_ESC), short_count++;
	else if (!strcmp(tok, "bs")) key_push(LV_KEY_BACKSPACE), short_count++;
	else if (!strcmp(tok, "space")) key_push(' ');
	else if (!strcmp(tok, "holdleft")) key_push(NOVA_KEY_HOLD_LEFT), long_count++;
	else if (!strcmp(tok, "holdright")) key_push(NOVA_KEY_HOLD_RIGHT), long_count++;
	else if (!strcmp(tok, "holdenter")) key_push(LV_KEY_HOME), long_count++;
	else if (!strncmp(tok, "text:", 5)) {
		/* UTF-8 when well-formed, else an ANSI (Latin-1) byte from argv */
		for (uint8_t *c = (uint8_t *)tok + 5; *c; c++) {
			if ((c[0] & 0xE0) == 0xC0 && (c[1] & 0xC0) == 0x80) key_push((uint32_t)(c[0] & 0x1F) << 6 | (c[1] & 0x3F)), c++;
			else key_push(*c == '_' ? ' ' : *c);
		}
	}
	else if (!strncmp(tok, "wait:", 5)) script_wait_until = hal_ms() + atoi(tok + 5);
	else if (!strncmp(tok, "shot:", 5)) { lv_refr_now(NULL); hal_save_shot(tok + 5); }
	else if (!strcmp(tok, "quit")) hal_quit();
}

int hal_poll(void) {
	MSG m;
	while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
		TranslateMessage(&m);
		DispatchMessageW(&m);
	}
	pump_holds();
	script_step();
	if (status_dirty && wnd && !IsIconic(wnd)) InvalidateRect(wnd, NULL, FALSE);
	return running;
}
